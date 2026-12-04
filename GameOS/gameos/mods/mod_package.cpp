// SPDX-License-Identifier: GPL-3.0-only
// Mod packages (*.mc2mod zip files) and the player's mod choices (mods.cfg).
// See mod_system.h.

#include "mod_system.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <zlib.h>

namespace fs = std::filesystem;

namespace mc2mod {

namespace {

std::string lowerCopy(std::string s)
{
    for (char& c : s)
        c = (char)std::tolower((unsigned char)c);
    return s;
}

uint32_t le16(const uint8_t* p)
{
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8);
}

uint32_t le32(const uint8_t* p)
{
    return le16(p) | (le16(p + 2) << 16);
}

bool readAt(std::ifstream& f, uint64_t offset, size_t n, std::vector<uint8_t>* out)
{
    out->resize(n);
    f.clear();
    f.seekg((std::streamoff)offset);
    if (!f)
        return false;
    f.read((char*)out->data(), (std::streamsize)n);
    return (size_t)f.gcount() == n;
}

// Why a stored name is unsafe to unpack, or "" when it is fine.
std::string unsafeName(const std::string& name)
{
    if (name.empty() || name.size() > 512)
        return "bad name length";
    if (name.find('\\') != std::string::npos)
        return "backslash in name";
    if (name.find(':') != std::string::npos)
        return "':' in name (drive letter or stream)";
    if (name[0] == '/')
        return "absolute path";
    for (unsigned char c : name)
        if (c < 0x20 || c == 0x7f)
            return "control character in name";
    std::string part;
    std::istringstream in(name);
    size_t parts = 0;
    while (std::getline(in, part, '/')) {
        ++parts;
        if (part.empty() && !in.eof())
            return "empty folder name";
        if (part == "..")
            return "'..' leaves the mod folder";
        if (part == ".")
            return "'.' in path";
    }
    return parts ? "" : "bad name";
}

bool ignoredName(const std::string& name)
{
    // added by archive programs, never part of a mod
    const std::string l = lowerCopy(name);
    return l.compare(0, 9, "__macosx/") == 0 || l == ".ds_store" ||
           (l.size() > 10 && l.compare(l.size() - 10, 10, "/.ds_store") == 0) || l == "thumbs.db" ||
           (l.size() > 10 && l.compare(l.size() - 10, 10, "/thumbs.db") == 0);
}

uint32_t fnv1a(const std::string& s)
{
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

std::string stampOf(const std::string& path)
{
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    const auto time = fs::last_write_time(path, ec).time_since_epoch().count();
    std::ostringstream o;
    o << "mc2mod package 1\n" << size << "\n" << (long long)time << "\n";
    return o.str();
}

} // namespace

// --------------------------------------------------------------------- zip

bool ZipReader::open(const std::string& path, std::string* error)
{
    path_ = path;
    entries_.clear();
    auto fail = [&](const std::string& why) {
        if (error)
            *error = why;
        return false;
    };
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f)
        return fail("cannot open the file");
    f.seekg(0, std::ios::end);
    const uint64_t file_size = (uint64_t)f.tellg();
    if (file_size < 22)
        return fail("not a zip file");

    // end of central directory: last 22 bytes plus up to 64 KiB of comment
    const size_t tail = (size_t)std::min<uint64_t>(file_size, 22 + 65535);
    std::vector<uint8_t> t;
    if (!readAt(f, file_size - tail, tail, &t))
        return fail("cannot read the file");
    size_t eocd = std::string::npos;
    for (size_t i = tail - 22 + 1; i-- > 0;)
        if (le32(&t[i]) == 0x06054b50) {
            eocd = i;
            break;
        }
    if (eocd == std::string::npos)
        return fail("not a zip file");
    const uint8_t* e = &t[eocd];
    const uint32_t count = le16(e + 10), cd_size = le32(e + 12), cd_offset = le32(e + 16);
    if (le16(e + 4) != 0 || le16(e + 6) != 0)
        return fail("split zip files are not supported");
    if (count == 0xFFFF || cd_offset == 0xFFFFFFFFu)
        return fail("zip64 files are not supported");
    if ((uint64_t)cd_offset + cd_size > file_size)
        return fail("damaged zip directory");

    std::vector<uint8_t> cd;
    if (!readAt(f, cd_offset, cd_size, &cd))
        return fail("damaged zip directory");
    size_t p = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 46 > cd.size() || le32(&cd[p]) != 0x02014b50)
            return fail("damaged zip directory");
        const uint8_t* c = &cd[p];
        ZipEntry z;
        const uint32_t flags = le16(c + 8);
        z.method = le16(c + 10);
        z.crc = le32(c + 16);
        z.packed = le32(c + 20);
        z.size = le32(c + 24);
        const uint32_t name_len = le16(c + 28), extra = le16(c + 30), comment = le16(c + 32);
        const uint32_t local = le32(c + 42);
        if (p + 46 + name_len > cd.size())
            return fail("damaged zip directory");
        z.name.assign((const char*)c + 46, name_len);
        p += 46 + name_len + extra + comment;
        if (flags & 1)
            return fail("encrypted zip files are not supported (" + z.name + ")");
        if (z.packed == 0xFFFFFFFFu || z.size == 0xFFFFFFFFu || local == 0xFFFFFFFFu)
            return fail("zip64 files are not supported");
        std::vector<uint8_t> lh;
        if ((uint64_t)local + 30 > file_size || !readAt(f, local, 30, &lh) || le32(lh.data()) != 0x04034b50)
            return fail("damaged zip entry " + z.name);
        z.data_offset = (uint64_t)local + 30 + le16(&lh[26]) + le16(&lh[28]);
        if (z.data_offset + z.packed > file_size)
            return fail("damaged zip entry " + z.name);
        entries_.push_back(z);
    }
    return true;
}

bool ZipReader::read(const ZipEntry& z, std::vector<uint8_t>* out, std::string* error) const
{
    auto fail = [&](const std::string& why) {
        if (error)
            *error = z.name + ": " + why;
        return false;
    };
    std::ifstream f(path_.c_str(), std::ios::binary);
    std::vector<uint8_t> packed;
    if (!f || !readAt(f, z.data_offset, z.packed, &packed))
        return fail("cannot read");
    if (z.method == 0) {
        if (z.packed != z.size)
            return fail("damaged data");
        *out = std::move(packed);
    } else if (z.method == 8) {
        out->assign(z.size, 0);
        z_stream s;
        memset(&s, 0, sizeof(s));
        if (inflateInit2(&s, -15) != Z_OK)
            return fail("cannot inflate");
        s.next_in = packed.data();
        s.avail_in = (uInt)packed.size();
        s.next_out = out->data();
        s.avail_out = (uInt)out->size();
        // the buffer is exactly the stored size: data that inflates to more
        // (a zip bomb lying about its size) does not reach Z_STREAM_END
        const int r = inflate(&s, Z_FINISH);
        const bool full = s.avail_out == 0;
        inflateEnd(&s);
        if (r != Z_STREAM_END || !full)
            return fail("damaged data");
    } else {
        return fail("unsupported compression method " + std::to_string(z.method));
    }
    if ((uint32_t)crc32(0, out->data(), (uInt)out->size()) != z.crc)
        return fail("damaged data (CRC)");
    return true;
}

// ----------------------------------------------------------------- packages

bool isPackageFile(const std::string& path)
{
    const std::string l = lowerCopy(path);
    const size_t n = strlen(MC2MOD_PACKAGE_EXT);
    return l.size() > n && l.compare(l.size() - n, n, MC2MOD_PACKAGE_EXT) == 0;
}

namespace {

// Entries of the mod folder inside a checked package
struct CheckedPackage {
    ZipReader zip;
    ModManifest manifest;
    std::string prefix;
    std::vector<const ZipEntry*> files; // under prefix
};

bool checkPackageImpl(const std::string& path, CheckedPackage* out, std::vector<std::string>* errors,
                      const PackageLimits& limits)
{
    const size_t errors_before = errors->size();
    auto fail = [&](const std::string& why) {
        errors->push_back(path + ": " + why);
        return false;
    };
    std::string err;
    if (!out->zip.open(path, &err))
        return fail(err);
    const std::vector<ZipEntry>& all = out->zip.entries();
    if (all.size() > limits.max_files)
        return fail("too many files (" + std::to_string(all.size()) + ")");

    std::vector<const ZipEntry*> manifests;
    for (const ZipEntry& z : all) {
        if (ignoredName(z.name))
            continue;
        const std::string why = unsafeName(z.name);
        if (!why.empty())
            return fail("unsafe file name '" + z.name + "': " + why);
        const std::string l = lowerCopy(z.name);
        if (l == "mod.ini" || (l.size() > 8 && l.compare(l.size() - 8, 8, "/mod.ini") == 0 &&
                               std::count(l.begin(), l.end(), '/') == 1))
            manifests.push_back(&z);
    }
    if (manifests.empty())
        return fail("no mod.ini (at the top or in one folder)");
    if (manifests.size() > 1)
        return fail("more than one mod.ini; a package holds one mod");
    out->prefix = manifests[0]->name.substr(0, manifests[0]->name.size() - 7);

    uint64_t total = 0;
    std::set<std::string> seen;
    for (const ZipEntry& z : all) {
        if (ignoredName(z.name) || z.name.compare(0, out->prefix.size(), out->prefix) != 0)
            continue; // outside the mod folder: not unpacked
        if (z.name.back() == '/')
            continue; // folder entry
        total += z.size;
        if (total > limits.max_total_size)
            return fail("unpacks to more than " + std::to_string(limits.max_total_size >> 20) + " MB");
        if (!seen.insert(lowerCopy(z.name)).second)
            return fail("'" + z.name + "' appears twice or differs from another name only in case");
        out->files.push_back(&z);
    }

    std::vector<uint8_t> ini;
    if (!out->zip.read(*manifests[0], &ini, &err))
        return fail(err);
    std::vector<std::string> ini_errors;
    if (!ModManifest::parse(std::string(ini.begin(), ini.end()), "", &out->manifest, &ini_errors)) {
        for (const std::string& e : ini_errors)
            errors->push_back(path + ": " + e);
        return false;
    }
    return errors->size() == errors_before;
}

} // namespace

bool checkPackage(const std::string& path, ModManifest* manifest, std::string* prefix,
                  std::vector<std::string>* errors, const PackageLimits& limits)
{
    CheckedPackage pkg;
    if (!checkPackageImpl(path, &pkg, errors, limits))
        return false;
    if (manifest)
        *manifest = pkg.manifest;
    if (prefix)
        *prefix = pkg.prefix;
    return true;
}

bool unpackPackage(const std::string& path, const std::string& cache_dir, std::string* mod_dir,
                   std::vector<std::string>* errors, const PackageLimits& limits)
{
    std::error_code ec;
    const std::string abs = fs::absolute(path, ec).lexically_normal().generic_string();
    std::string stem = lowerCopy(fs::path(path).stem().string());
    for (char& c : stem)
        if (!std::isalnum((unsigned char)c) && c != '_' && c != '-' && c != '.')
            c = '_';
    char hash[16];
    snprintf(hash, sizeof(hash), "%08x", fnv1a(abs));
    const fs::path dest = fs::path(cache_dir) / (stem + "-" + hash);
    const std::string stamp = stampOf(path);

    {
        std::ifstream s((dest / ".mc2mod-stamp").string(), std::ios::binary);
        std::stringstream text;
        text << s.rdbuf();
        if (s && text.str() == stamp && fs::exists(dest / "mod.ini", ec)) {
            *mod_dir = dest.string();
            return true; // unpacked before
        }
    }

    CheckedPackage pkg;
    if (!checkPackageImpl(path, &pkg, errors, limits))
        return false;
    const fs::path tmp = fs::path(dest.string() + ".tmp");
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp, ec);
    if (ec) {
        errors->push_back(path + ": cannot create " + tmp.string() + ": " + ec.message());
        return false;
    }
    for (const ZipEntry* z : pkg.files) {
        std::vector<uint8_t> data;
        std::string err;
        if (!pkg.zip.read(*z, &data, &err)) {
            errors->push_back(path + ": " + err);
            fs::remove_all(tmp, ec);
            return false;
        }
        const fs::path out = tmp / fs::u8path(z->name.substr(pkg.prefix.size()));
        fs::create_directories(out.parent_path(), ec);
        std::ofstream f(out, std::ios::binary);
        f.write((const char*)data.data(), (std::streamsize)data.size());
        if (!f) {
            errors->push_back(path + ": cannot write " + out.string());
            fs::remove_all(tmp, ec);
            return false;
        }
    }
    {
        std::ofstream s(tmp / ".mc2mod-stamp", std::ios::binary);
        s << stamp;
    }
    fs::remove_all(dest, ec);
    fs::rename(tmp, dest, ec);
    if (ec) {
        errors->push_back(path + ": cannot move the unpacked files to " + dest.string() + ": " + ec.message());
        fs::remove_all(tmp, ec);
        return false;
    }
    *mod_dir = dest.string();
    return true;
}

// ------------------------------------------------------------------ choices

bool ModChoices::parse(const std::string& text, ModChoices* out, std::string* error)
{
    IniFile ini;
    if (!IniFile::parse(text, &ini, error))
        return false;
    ModChoices c;
    auto it = ini.sections.find("mods");
    if (it != ini.sections.end())
        for (const auto& kv : it->second) {
            const std::string v = lowerCopy(kv.second);
            const bool on = v == "on" || v == "true" || v == "yes" || v == "1";
            const bool off = v == "off" || v == "false" || v == "no" || v == "0";
            if (isValidModId(kv.first) && (on || off))
                c.on[kv.first] = on;
        }
    *out = c;
    return true;
}

bool ModChoices::load(const std::string& path, ModChoices* out, std::string* error)
{
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) {
        if (error)
            *error = "cannot read " + path;
        return false;
    }
    std::stringstream text;
    text << f.rdbuf();
    return parse(text.str(), out, error);
}

std::string ModChoices::toText() const
{
    std::ostringstream o;
    o << "; Mods chosen in Options > Mods (on / off). A mod not listed uses\n"
         "; 'enabled' of its mod.ini.\n[mods]\n";
    for (const auto& kv : on)
        o << kv.first << " = " << (kv.second ? "on" : "off") << "\n";
    return o.str();
}

bool ModChoices::save(const std::string& path, std::string* error) const
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp.c_str(), std::ios::binary);
        f << toText();
        if (!f) {
            if (error)
                *error = "cannot write " + tmp;
            return false;
        }
    }
    std::error_code ec;
    fs::rename(tmp, path, ec);
    if (ec) {
        if (error)
            *error = "cannot replace " + path + ": " + ec.message();
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

bool ModChoices::isOn(const ModManifest& m) const
{
    auto it = on.find(m.id);
    return it == on.end() ? m.enabled : it->second;
}

Selection selectChosen(const ModRegistry& reg, const ModChoices& choices)
{
    Selection s;
    for (const ModManifest* m : reg.all())
        if (choices.isOn(*m))
            s.ids.push_back(m->id);
    return s;
}

} // namespace mc2mod
