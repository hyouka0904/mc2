// SPDX-License-Identifier: GPL-3.0-only
#include "mk_fst.h"

#include "mod_system.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace fs = std::filesystem;

namespace mc2mk {

static const uint32_t kFstVersion = 0xCADDECAF;
static const uint32_t kFstVersionLz = 0xFADDECAF;
static const size_t kNameSize = 250;
static const size_t kEntrySize = 16 + kNameSize;

bool FstArchive::open(const std::string& path, std::string* error)
{
    path_ = path;
    entries_.clear();
    // Only the table is needed; archives are large, so read the header part.
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        if (error)
            *error = "cannot open " + path;
        return false;
    }
    uint8_t head[8];
    bool ok = fread(head, 1, 8, f) == 8;
    Reader h(head, 8);
    const uint32_t version = h.u32(), count = h.u32();
    if (!ok || (version != kFstVersion && version != kFstVersionLz) || count > 1000000) {
        fclose(f);
        if (error)
            *error = path + ": not a fast file";
        return false;
    }
    Bytes table(count * kEntrySize);
    ok = fread(table.data(), 1, table.size(), f) == table.size();
    fclose(f);
    if (!ok) {
        if (error)
            *error = path + ": truncated table";
        return false;
    }
    Reader r(table);
    for (uint32_t i = 0; i < count; ++i) {
        Entry e;
        e.offset = r.u32();
        e.packed = r.u32();
        e.size = r.u32();
        e.hash = r.u32();
        char name[kNameSize + 1] = {};
        r.read(name, kNameSize);
        e.name = name;
        entries_.push_back(e);
    }
    return true;
}

bool FstArchive::read(size_t index, Bytes* out, std::string* error) const
{
    if (index >= entries_.size())
        return false;
    const Entry& e = entries_[index];
    FILE* f = fopen(path_.c_str(), "rb");
    if (!f)
        return false;
    Bytes packed(e.packed);
    const bool ok = fseek(f, (long)e.offset, SEEK_SET) == 0 &&
                    (e.packed == 0 || fread(packed.data(), 1, e.packed, f) == e.packed);
    fclose(f);
    if (!ok) {
        if (error)
            *error = path_ + ": cannot read " + e.name;
        return false;
    }
    if (e.size == 0) {
        out->clear();
        return true;
    }
    if (!inflateZlib(packed.data(), packed.size(), out, e.size)) {
        if (error)
            *error = path_ + ": " + e.name + " is damaged";
        return false;
    }
    return true;
}

// The game's hash (mclib/ffile.cpp elfHash) over the lowercase name.
static uint32_t elfHash(const std::string& name)
{
    uint32_t h = 0;
    for (unsigned char c : name) {
        h = (h << 4) + c;
        const uint32_t g = h & 0xF0000000u;
        if (g)
            h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

bool FstArchive::write(const std::string& path, const std::vector<std::pair<std::string, Bytes> >& files,
                       std::string* error)
{
    Writer head, body;
    head.u32(kFstVersionLz);
    head.u32((uint32_t)files.size());
    uint32_t offset = (uint32_t)(8 + files.size() * kEntrySize);
    for (const auto& file : files) {
        const Bytes packed = deflateZlib(file.second.data(), file.second.size());
        head.u32(offset);
        head.u32((uint32_t)packed.size());
        head.u32((uint32_t)file.second.size());
        std::string name = lower(file.first);
        head.u32(elfHash(name));
        char buf[kNameSize] = {};
        strncpy(buf, name.c_str(), kNameSize - 1);
        head.put(buf, kNameSize);
        body.put(packed.data(), packed.size());
        offset += (uint32_t)packed.size();
    }
    head.put(body.data.data(), body.data.size());
    return writeFile(path, head.data, error);
}

// ------------------------------------------------------------- game files

static const char* const kLooseRoots[] = {"data", "assets", "shaders", "localization"};

bool GameFiles::scan(const std::string& game_dir, std::string* error)
{
    dir_ = game_dir;
    files_.clear();
    archives_.clear();
    std::error_code ec;
    if (!fs::is_directory(game_dir, ec)) {
        if (error)
            *error = game_dir + " is not a folder";
        return false;
    }
    std::vector<std::string> fsts;
    for (const auto& de : fs::directory_iterator(game_dir, ec))
        if (de.is_regular_file(ec) && endsWith(de.path().string(), ".fst"))
            fsts.push_back(de.path().string());
    std::sort(fsts.begin(), fsts.end());
    for (const std::string& p : fsts) {
        std::unique_ptr<FstArchive> a(new FstArchive);
        if (!a->open(p))
            continue;
        const int ai = (int)archives_.size();
        for (size_t i = 0; i < a->entries().size(); ++i) {
            File f;
            f.path = mc2mod::normalizePath(a->entries()[i].name);
            f.archive = ai;
            f.entry = i;
            f.size = a->entries()[i].size;
            files_[f.path] = f;
        }
        archives_.push_back(std::move(a));
    }
    for (const char* root : kLooseRoots) {
        const fs::path base = fs::path(game_dir) / root;
        if (!fs::is_directory(base, ec))
            continue;
        for (auto it = fs::recursive_directory_iterator(base, ec); it != fs::recursive_directory_iterator();
             it.increment(ec)) {
            if (ec)
                break;
            if (!it->is_regular_file(ec))
                continue;
            const std::string rel = fs::relative(it->path(), game_dir, ec).generic_string();
            File f;
            f.path = mc2mod::normalizePath(rel);
            f.loose = it->path().string();
            f.size = it->file_size(ec);
            auto old = files_.find(f.path);
            f.in_archive_too = old != files_.end() && old->second.archive >= 0;
            if (f.in_archive_too) {
                f.archive = old->second.archive;
                f.entry = old->second.entry;
            }
            files_[f.path] = f;
        }
    }
    return true;
}

const GameFiles::File* GameFiles::find(const std::string& game_path) const
{
    auto it = files_.find(mc2mod::normalizePath(game_path));
    return it == files_.end() ? nullptr : &it->second;
}

bool GameFiles::read(const std::string& game_path, Bytes* out, std::string* error) const
{
    const File* f = find(game_path);
    if (!f) {
        if (error)
            *error = game_path + " is not a game file";
        return false;
    }
    if (!f->loose.empty())
        return readFile(f->loose, out, error);
    return archives_[f->archive]->read(f->entry, out, error);
}

AssetKind assetKind(const std::string& game_path)
{
    const std::string e = extension(game_path);
    if (e == ".tga" || e == ".txm" || e == ".jpg" || e == ".png")
        return game_path.find("assets/graphics/") != std::string::npos && e == ".bmp" ? AssetKind::Font
                                                                                   : AssetKind::Texture;
    if (e == ".bmp")
        return game_path.find("fonts") != std::string::npos || game_path.find("assets/graphics/") != std::string::npos
                   ? AssetKind::Font
                   : AssetKind::Texture;
    if (e == ".glyph" || e == ".ttf" || e == ".otf")
        return AssetKind::Font;
    if (e == ".tgl" || e == ".ase")
        return AssetKind::Model;
    if (e == ".agl")
        return AssetKind::Animation;
    if (e == ".abl" || e == ".abi" || e == ".abx")
        return AssetKind::Script;
    if (e == ".wav" || e == ".snd" || (e == ".pak" && game_path.find("sound") != std::string::npos))
        return AssetKind::Sound;
    if (e == ".vert" || e == ".frag" || e == ".glsl" || e == ".spv" || e == ".metal" ||
        game_path.compare(0, 8, "shaders/") == 0)
        return AssetKind::Shader;
    if (e == ".fit" && game_path.find("missions/") != std::string::npos)
        return AssetKind::Mission;
    if (e == ".fit" || e == ".csv" || e == ".ini" || e == ".txt" || e == ".tsv" || e == ".lst" || e == ".h" ||
        e == ".rsp")
        return AssetKind::Text;
    if (e == ".mpg" || e == ".bik" || e == ".avi")
        return AssetKind::Movie;
    return AssetKind::Other;
}

const char* assetKindName(AssetKind k)
{
    switch (k) {
    case AssetKind::Texture: return "texture";
    case AssetKind::Model: return "model";
    case AssetKind::Animation: return "animation";
    case AssetKind::Text: return "text";
    case AssetKind::Script: return "script";
    case AssetKind::Sound: return "sound";
    case AssetKind::Font: return "font";
    case AssetKind::Shader: return "shader";
    case AssetKind::Mission: return "mission";
    case AssetKind::Movie: return "movie";
    default: return "other";
    }
}

} // namespace mc2mk
