// SPDX-License-Identifier: GPL-3.0-only
#include "mk_fx.h"
#include "mk_project.h"
#include "mk_text.h"

#include "mk_model.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <zlib.h>

namespace fs = std::filesystem;

namespace mc2mk {

std::string manifestToIni(const mc2mod::ModManifest& m)
{
    std::ostringstream o;
    auto oneLine = [](std::string s) {
        std::replace(s.begin(), s.end(), '\n', ' ');
        std::replace(s.begin(), s.end(), '\r', ' ');
        return trim(s);
    };
    o << "; MechCommander 2 mod manifest (written by the mod studio)\n"
         "[mod]\n"
      << "id = " << m.id << "\n"
      << "name = " << oneLine(m.name) << "\n"
      << "version = " << m.version.toString() << "\n"
      << "author = " << oneLine(m.author) << "\n"
      << "description = " << oneLine(m.description) << "\n"
      << "; higher priority loads later and wins file conflicts\n"
      << "priority = " << m.priority << "\n"
      << "enabled = " << (m.enabled ? "true" : "false") << "\n\n"
      << "; mods that must be installed, with version requirements (*, 1.2, >=1.0, ^1.2, ~1.2)\n[dependencies]\n";
    for (const mc2mod::Dependency& d : m.dependencies)
        if (!d.optional)
            o << d.id << " = " << d.req.text() << "\n";
    o << "\n; mods that only affect the load order when installed\n[optional]\n";
    for (const mc2mod::Dependency& d : m.dependencies)
        if (d.optional)
            o << d.id << " = " << d.req.text() << "\n";
    o << "\n; mods (and versions) this mod cannot be used with\n[conflicts]\n";
    for (const mc2mod::Dependency& d : m.conflicts)
        o << d.id << " = " << d.req.text() << "\n";
    return o.str();
}

CheckResult checkManifest(const mc2mod::ModManifest& m, const std::string& mods_dir)
{
    CheckResult r;
    // round trip through the parser: what the game will read
    mc2mod::ModManifest parsed;
    std::vector<std::string> errors;
    mc2mod::ModManifest::parse(manifestToIni(m), m.dir, &parsed, &errors);
    r.errors = errors;
    if (!mc2mod::isValidModId(m.id))
        r.errors.push_back("id \"" + m.id + "\": use lowercase letters, digits, '_', '-' or '.'");
    if (trim(m.name).empty())
        r.warnings.push_back("the mod has no name; the id is shown instead");
    for (const mc2mod::Dependency& d : m.dependencies)
        if (d.id == m.id)
            r.errors.push_back("the mod cannot depend on itself");
    if (!r.errors.empty())
        return r;

    // dependencies against the installed mods
    mc2mod::ModRegistry reg;
    std::error_code ec;
    if (!mods_dir.empty() && fs::is_directory(mods_dir, ec))
        reg.scan(mods_dir);
    std::vector<std::string> ids;
    for (const mc2mod::ModManifest* other : reg.all())
        ids.push_back(other->id);
    mc2mod::ModRegistry with;
    for (const mc2mod::ModManifest* other : reg.all())
        if (other->id != m.id)
            with.add(*other);
    with.add(parsed);
    mc2mod::Selection sel;
    sel.ids.push_back(m.id);
    const mc2mod::LoadOrder order = mc2mod::resolveLoadOrder(with, sel);
    for (const std::string& e : order.errors)
        r.errors.push_back(e);
    // conflicts only matter when the other mod is enabled
    for (const mc2mod::Dependency& c : m.conflicts) {
        const mc2mod::ModManifest* other = with.find(c.id);
        if (other && other->enabled && c.req.matches(other->version))
            r.warnings.push_back("conflicts with the installed mod " + c.id + " " + other->version.toString() +
                                 " (enabled): the game refuses to load both");
    }
    for (const std::string& e : reg.errors())
        if (e.find(m.dir) == std::string::npos)
            r.warnings.push_back("other mod: " + e);
    return r;
}

CheckResult checkMod(const std::string& mod_dir, const std::string& mods_dir)
{
    CheckResult r;
    mc2mod::ModManifest m;
    std::vector<std::string> errors;
    if (!mc2mod::ModManifest::load(mod_dir, &m, &errors)) {
        r.errors = errors;
        return r;
    }
    r = checkManifest(m, mods_dir);
    for (const std::string& e : mc2mod::validateMod(mod_dir))
        if (std::find(r.errors.begin(), r.errors.end(), e) == r.errors.end())
            r.errors.push_back(e);
    for (const std::string& e : checkModText(mod_dir))
        r.errors.push_back(e);
    for (const std::string& w : checkModelFiles(joinPath(mod_dir, "content")))
        r.warnings.push_back(w);
    for (const std::string& e : checkFxFiles(joinPath(mod_dir, "content")))
        r.errors.push_back(e);
    std::error_code ec;
    if (fs::is_directory(joinPath(mod_dir, "content/shaders/compiled/dxil"), ec))
        r.warnings.push_back("content/shaders/compiled/dxil: remove it; with DXIL files Windows may pick D3D12, which "
                             "releases do not use");
    if (fs::is_directory(joinPath(mod_dir, "content/shaders/compiled"), ec) &&
        !fs::exists(joinPath(mod_dir, "content/shaders/compiled/shaders.txt"), ec))
        r.errors.push_back("content/shaders/compiled has no shaders.txt (build the shaders in the studio)");
    return r;
}

bool saveManifest(const mc2mod::ModManifest& m, const std::string& mods_dir, CheckResult* result)
{
    *result = checkManifest(m, mods_dir);
    if (!result->errors.empty())
        return false;
    std::string err;
    if (!writeText(joinPath(m.dir, "mod.ini"), manifestToIni(m), &err)) {
        result->errors.push_back(err);
        return false;
    }
    std::error_code ec;
    fs::create_directories(joinPath(m.dir, "content"), ec);
    return true;
}

std::vector<std::string> modFiles(const std::string& mod_dir)
{
    std::vector<std::string> out;
    const std::string content = joinPath(mod_dir, "content");
    std::error_code ec;
    if (!fs::is_directory(content, ec))
        return out;
    for (auto it = fs::recursive_directory_iterator(content, ec); it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        if (ec)
            break;
        if (it->is_regular_file(ec))
            out.push_back(mc2mod::normalizePath(fs::relative(it->path(), content, ec).generic_string()));
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string contentPath(const std::string& mod_dir, const std::string& game_path)
{
    return joinPath(joinPath(mod_dir, "content"), mc2mod::normalizePath(game_path));
}

bool addGameFile(const GameFiles& game, const std::string& mod_dir, const std::string& game_path, std::string* error)
{
    Bytes data;
    if (!game.read(game_path, &data, error))
        return false;
    return writeFile(contentPath(mod_dir, game_path), data, error);
}

// -------------------------------------------------------------------- zip

static void le16(Bytes& b, uint16_t v)
{
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}

static void le32(Bytes& b, uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        b.push_back(uint8_t(v >> (8 * i)));
}

static Bytes rawDeflate(const Bytes& in)
{
    z_stream s;
    memset(&s, 0, sizeof(s));
    deflateInit2(&s, 9, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
    Bytes out(deflateBound(&s, (uLong)in.size()) + 16);
    s.next_in = const_cast<Bytef*>(in.data());
    s.avail_in = (uInt)in.size();
    s.next_out = out.data();
    s.avail_out = (uInt)out.size();
    deflate(&s, Z_FINISH);
    out.resize(s.total_out);
    deflateEnd(&s);
    return out;
}

bool writeZip(const std::string& path, const std::vector<std::pair<std::string, Bytes> >& files, std::string* error)
{
    Bytes out, central;
    const uint16_t dos_time = 0, dos_date = (0 << 9) | (1 << 5) | 1; // 1980-01-01: reproducible
    for (const auto& f : files) {
        const Bytes packed = rawDeflate(f.second);
        const bool store = packed.size() >= f.second.size();
        const Bytes& body = store ? f.second : packed;
        const uint32_t crc = (uint32_t)crc32(0, f.second.data(), (uInt)f.second.size());
        const uint32_t offset = (uint32_t)out.size();
        for (Bytes* b : {&out, &central}) {
            const bool cd = b == &central;
            le32(*b, cd ? 0x02014b50 : 0x04034b50);
            if (cd)
                le16(*b, 20);         // made by
            le16(*b, 20);             // needed
            le16(*b, 0x0800);         // UTF-8 names
            le16(*b, store ? 0 : 8);  // method
            le16(*b, dos_time);
            le16(*b, dos_date);
            le32(*b, crc);
            le32(*b, (uint32_t)body.size());
            le32(*b, (uint32_t)f.second.size());
            le16(*b, (uint16_t)f.first.size());
            le16(*b, 0); // extra
            if (cd) {
                le16(*b, 0); // comment
                le16(*b, 0); // disk
                le16(*b, 0); // internal attributes
                le32(*b, 0); // external attributes
                le32(*b, offset);
            }
            b->insert(b->end(), f.first.begin(), f.first.end());
        }
        out.insert(out.end(), body.begin(), body.end());
    }
    const uint32_t cd_offset = (uint32_t)out.size();
    out.insert(out.end(), central.begin(), central.end());
    le32(out, 0x06054b50);
    le16(out, 0);
    le16(out, 0);
    le16(out, (uint16_t)files.size());
    le16(out, (uint16_t)files.size());
    le32(out, (uint32_t)central.size());
    le32(out, cd_offset);
    le16(out, 0);
    return writeFile(path, out, error);
}

bool readZip(const std::string& path, std::vector<std::pair<std::string, Bytes> >* files, std::string* error)
{
    Bytes z;
    if (!readFile(path, &z, error))
        return false;
    auto fail = [&](const char* why) {
        if (error)
            *error = path + ": " + why;
        return false;
    };
    if (z.size() < 22)
        return fail("not a zip file");
    size_t eocd = z.size() - 22;
    while (eocd > 0 && Reader(z.data() + eocd, 4).u32() != 0x06054b50)
        --eocd;
    Reader e(z.data() + eocd, 22);
    if (e.u32() != 0x06054b50)
        return fail("not a zip file");
    e.pos = 10;
    const uint32_t count = e.u32() & 0xFFFF;
    e.pos = 16;
    size_t p = e.u32();
    files->clear();
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 46 > z.size())
            return fail("damaged directory");
        Reader c(z.data() + p, 46);
        if (c.u32() != 0x02014b50)
            return fail("damaged directory");
        c.pos = 10;
        const uint32_t method = c.u32() & 0xFFFF;
        c.pos = 20;
        const uint32_t packed = c.u32(), size = c.u32();
        const uint32_t name_len = c.u32() & 0xFFFF;
        c.pos = 30;
        const uint32_t extra = c.u32() & 0xFFFF;
        c.pos = 32;
        const uint32_t comment = c.u32() & 0xFFFF;
        c.pos = 42;
        const uint32_t local = c.u32();
        if (p + 46 + name_len > z.size())
            return fail("damaged directory");
        std::string name((const char*)z.data() + p + 46, name_len);
        p += 46 + name_len + extra + comment;
        if (local + 30 > z.size())
            return fail("damaged entry");
        Reader l(z.data() + local, 30);
        l.pos = 26;
        const uint32_t lname = l.u32() & 0xFFFF;
        l.pos = 28;
        const uint32_t lextra = l.u32() & 0xFFFF;
        const size_t data = local + 30 + lname + lextra;
        if (data + packed > z.size())
            return fail("damaged entry");
        Bytes body;
        if (method == 0) {
            body.assign(z.begin() + data, z.begin() + data + packed);
        } else if (method == 8) {
            z_stream s;
            memset(&s, 0, sizeof(s));
            inflateInit2(&s, -15);
            body.resize(size);
            s.next_in = z.data() + data;
            s.avail_in = packed;
            s.next_out = body.data();
            s.avail_out = size;
            const int r = inflate(&s, Z_FINISH);
            inflateEnd(&s);
            if (r != Z_STREAM_END)
                return fail("damaged data");
        } else {
            return fail("unsupported compression");
        }
        if (!name.empty() && name.back() != '/')
            files->push_back(std::make_pair(name, body));
    }
    return true;
}

bool packageZip(const std::string& mod_dir, const std::string& zip_path, const std::string& eula_path,
                std::string* error)
{
    mc2mod::ModManifest m;
    std::vector<std::string> errors;
    if (!mc2mod::ModManifest::load(mod_dir, &m, &errors)) {
        if (error)
            *error = errors.empty() ? "cannot read mod.ini" : errors[0];
        return false;
    }
    std::vector<std::pair<std::string, Bytes> > files;
    std::error_code ec;
    std::vector<std::string> paths;
    for (auto it = fs::recursive_directory_iterator(mod_dir, ec); it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        if (ec)
            break;
        if (it->is_regular_file(ec))
            paths.push_back(fs::relative(it->path(), mod_dir, ec).generic_string());
    }
    std::sort(paths.begin(), paths.end());
    for (const std::string& rel : paths) {
        Bytes data;
        if (!readFile(joinPath(mod_dir, rel), &data, error))
            return false;
        files.push_back(std::make_pair(m.id + "/" + rel, data));
    }
    Bytes eula;
    if (!eula_path.empty() && readFile(eula_path, &eula))
        files.push_back(std::make_pair(m.id + "/EULA.txt", eula));
    if (!writeZip(zip_path, files, error))
        return false;
    std::vector<std::string> problems;
    if (!mc2mod::checkPackage(zip_path, nullptr, nullptr, &problems)) {
        if (error)
            *error = problems.empty() ? zip_path + ": the package does not pass the game's checks" : problems[0];
        return false;
    }
    return true;
}

// ----------------------------------------------------------- processes

std::string findGameExecutable(const std::string& game_dir)
{
    std::error_code ec;
    // next to the data (Windows, development), the .app bundle, the Linux
    // package (usr/share/mechcommander2 -> usr/bin)
    for (const char* name : {"mc2.exe", "mc2", "../MacOS/mc2", "../../bin/mc2"}) {
        const std::string p = joinPath(game_dir, name);
        if (fs::is_regular_file(p, ec))
            return fs::weakly_canonical(p, ec).string();
    }
    return std::string();
}

std::vector<std::string> launchCommand(const std::string& game_dir, const std::string& mods_dir,
                                       const std::string& mod_id, const std::string& pack_path, std::string* error)
{
    std::vector<std::string> cmd;
    const std::string exe = findGameExecutable(game_dir);
    if (exe.empty()) {
        if (error)
            *error = "the game (mc2) was not found in " + game_dir;
        return cmd;
    }
    std::ostringstream pack;
    pack << "; written by the mod studio for a test run\n[modpack]\nid = modstudio_test\nname = Mod studio test run\n"
            "version = 1.0.0\n\n[mods]\n"
         << mod_id << " = *\n";
    if (!writeText(pack_path, pack.str(), error))
        return cmd;
    cmd = {exe, "-mods", mods_dir, "-modpack", pack_path};
    return cmd;
}

bool startProcess(const std::vector<std::string>& argv, const std::string& work_dir, std::string* error)
{
    std::vector<const char*> args;
    for (const std::string& a : argv)
        args.push_back(a.c_str());
    args.push_back(nullptr);
    SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*)args.data());
    if (!work_dir.empty())
        SDL_SetStringProperty(p, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, work_dir.c_str());
    SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process* proc = SDL_CreateProcessWithProperties(p);
    SDL_DestroyProperties(p);
    if (!proc) {
        if (error)
            *error = std::string("cannot start ") + argv[0] + ": " + SDL_GetError();
        return false;
    }
    SDL_DestroyProcess(proc); // keeps running
    return true;
}

bool runProcess(const std::vector<std::string>& argv, std::string* output, int timeout_ms)
{
    (void)timeout_ms;
    std::vector<const char*> args;
    for (const std::string& a : argv)
        args.push_back(a.c_str());
    args.push_back(nullptr);
    SDL_Process* proc = SDL_CreateProcess(args.data(), true);
    if (!proc)
        return false;
    size_t size = 0;
    int code = -1;
    char* data = (char*)SDL_ReadProcess(proc, &size, &code);
    if (data) {
        output->assign(data, size);
        SDL_free(data);
    }
    SDL_DestroyProcess(proc);
    return data && code == 0;
}

std::string findGameDataDir(const std::string& start)
{
    std::error_code ec;
    for (const char* sub : {"", "../share/mechcommander2", "../Resources", ".."}) {
        const std::string d = joinPath(start, sub);
        if (!fs::is_directory(d, ec))
            continue;
        for (const auto& de : fs::directory_iterator(d, ec))
            if (endsWith(de.path().string(), ".fst"))
                return fs::weakly_canonical(d, ec).string();
    }
    return std::string();
}

std::string findEula(const std::string& game_dir)
{
    std::error_code ec;
    for (const char* name : {"licenses/EULA.txt", "EULA.txt"})
        if (fs::is_regular_file(joinPath(game_dir, name), ec))
            return joinPath(game_dir, name);
    return std::string();
}

std::string gameVersion(const std::string& game_dir)
{
    const std::string exe = findGameExecutable(game_dir);
    std::string out;
    if (exe.empty() || !runProcess({exe, "-version"}, &out))
        return std::string();
    const std::string prefix = "MechCommander 2 ";
    const size_t i = out.find(prefix);
    if (i == std::string::npos)
        return std::string();
    return trim(split(out.substr(i + prefix.size()), '\n')[0]);
}

} // namespace mc2mk
