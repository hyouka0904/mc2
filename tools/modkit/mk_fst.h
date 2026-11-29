// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_FST_H
#define MC2_MK_FST_H

// Read-only access to the game files: .fst archives ("fast files") and the
// loose files of a game directory, merged the way the game sees them (a loose
// file wins over the same path in an archive).
//
// .fst layout (little endian): u32 version (0xCADDECAF or 0xFADDECAF),
// u32 count, then count entries of {u32 offset, u32 packed size,
// u32 real size, u32 hash, char name[250]}; every entry is a zlib stream.

#include "mk_util.h"

#include <map>
#include <memory>

namespace mc2mk {

class FstArchive {
public:
    struct Entry {
        std::string name; // as stored ("data/tgl/atlas.tgl", may use '\')
        uint32_t offset = 0, packed = 0, size = 0, hash = 0;
    };

    bool open(const std::string& path, std::string* error = nullptr);
    const std::vector<Entry>& entries() const { return entries_; }
    bool read(size_t index, Bytes* out, std::string* error = nullptr) const;
    const std::string& path() const { return path_; }

    // Writes an archive (used by tests and to pack mod folders).
    static bool write(const std::string& path, const std::vector<std::pair<std::string, Bytes> >& files,
                      std::string* error = nullptr);

private:
    std::string path_;
    std::vector<Entry> entries_;
};

// The game paths of a game directory: lowercase, '/' separated.
class GameFiles {
public:
    struct File {
        std::string path;       // normalised game path
        std::string loose;      // real file, or empty
        int archive = -1;       // index into archives(), -1 for loose files
        size_t entry = 0;       // entry in that archive
        uint64_t size = 0;
        bool in_archive_too = false; // a loose file shadows an archive entry
    };

    // Indexes `game_dir`: every *.fst in it and the loose files under data/,
    // assets/, shaders/ and localization/.
    bool scan(const std::string& game_dir, std::string* error = nullptr);
    const std::string& dir() const { return dir_; }
    const std::map<std::string, File>& files() const { return files_; }
    const File* find(const std::string& game_path) const;
    bool read(const std::string& game_path, Bytes* out, std::string* error = nullptr) const;
    const std::vector<std::unique_ptr<FstArchive> >& archives() const { return archives_; }

private:
    std::string dir_;
    std::vector<std::unique_ptr<FstArchive> > archives_;
    std::map<std::string, File> files_;
};

// Category used by the studio's asset browser.
enum class AssetKind { Texture, Model, Animation, Text, Script, Sound, Font, Shader, Mission, Movie, Other };
AssetKind assetKind(const std::string& game_path);
const char* assetKindName(AssetKind k); // English, for the command line

} // namespace mc2mk

#endif
