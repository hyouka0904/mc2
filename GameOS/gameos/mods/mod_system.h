// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MOD_SYSTEM_H
#define MC2_MOD_SYSTEM_H

// MechCommander 2 mod system.
//
//   Mod      a directory with a mod.ini manifest and a content/ tree that
//            mirrors the game directory. Files in content/ add to or replace
//            game files: data tables (mechs, weapons, pilots: data/objects),
//            missions and maps (data/missions, data/terrain), ABL scripts
//            (game logic and AI), art, sounds, fonts...
//   Modpack  a modpack.ini that selects a set of mods with version
//            requirements and optional priority overrides; it may bring its
//            own mods in a mods/ directory next to the manifest.
//   Modding  creating and checking mods: the mc2mod command line tool
//            (tools/mc2mod) is built on this API.
//
// Load order: a mod always loads after the mods it depends on; otherwise by
// priority (ascending), then id. A later mod wins when several provide the
// same file. Paths are matched case-insensitively with '/' separators, as the
// game lowercases every file name it opens.
//
// This library has no dependency on the rest of the game, so it is shared by
// the game, the mc2mod tool and the tests.

#include <map>
#include <stdint.h>
#include <string>
#include <vector>

namespace mc2mod {

// ----------------------------------------------------------------- versions

struct Version {
    int major = 0, minor = 0, patch = 0;

    // "1", "1.2", "1.2.3" (missing parts are 0). Returns false on garbage.
    static bool parse(const std::string& text, Version* out);
    std::string toString() const;
    int compare(const Version& o) const; // <0, 0, >0
    bool operator==(const Version& o) const { return compare(o) == 0; }
    bool operator<(const Version& o) const { return compare(o) < 0; }
};

// A requirement such as "*", "1.2.3" (= exact), "=1.2", ">=1.0", ">1.0",
// "<=2", "<2", "^1.2" (>=1.2.0 <2.0.0), "~1.2" (>=1.2.0 <1.3.0) or several
// joined with commas, which must all hold: ">=1.0, <1.5".
class VersionReq {
public:
    static bool parse(const std::string& text, VersionReq* out);
    bool matches(const Version& v) const;
    const std::string& text() const { return text_; }

private:
    enum Op { Any, Eq, Ge, Gt, Le, Lt, Caret, Tilde };
    struct Term { Op op; Version v; };
    std::vector<Term> terms_;
    std::string text_ = "*";
};

// --------------------------------------------------------------------- INI

// Minimal INI reader: [section], key = value, ';' or '#' comments.
// Keys and section names are case-insensitive (stored lowercase); values
// keep their case with surrounding blanks removed.
struct IniFile {
    std::map<std::string, std::map<std::string, std::string> > sections;
    // Keys in file order per section (order matters for [mods] lists)
    std::map<std::string, std::vector<std::string> > key_order;

    static bool parse(const std::string& text, IniFile* out, std::string* error);
    static bool load(const std::string& path, IniFile* out, std::string* error);
    const std::string* get(const std::string& section, const std::string& key) const;
};

// ---------------------------------------------------------------- manifests

struct Dependency {
    std::string id;
    VersionReq req;
    bool optional = false; // only affects load order when present
};

struct ModManifest {
    std::string id;            // [a-z0-9_.-], unique
    std::string name;
    // "name.<language code> = ..." and "description.<code> = ..." in [mod]:
    // the texts shown in that language (codes lowercase: "zh-tw")
    std::map<std::string, std::string> names, descriptions;
    Version version;
    std::string author;
    std::string description;
    int priority = 0;
    bool enabled = true;       // default selection when no modpack is used
    std::vector<Dependency> dependencies;
    std::vector<Dependency> conflicts; // req says which versions conflict
    std::string dir;           // mod directory
    std::string content_dir;   // dir + "/content"
    std::string package;       // the .mc2mod file when dir is its unpacked copy

    // Parses mod.ini text; `dir` becomes the mod directory.
    static bool parse(const std::string& ini_text, const std::string& dir, ModManifest* out,
                      std::vector<std::string>* errors);
    static bool load(const std::string& dir, ModManifest* out, std::vector<std::string>* errors);
};

bool isValidModId(const std::string& id);

struct ModpackEntry {
    std::string id;
    VersionReq req;
    bool has_priority = false;
    int priority = 0;
};

struct ModpackManifest {
    std::string id;
    std::string name;
    Version version;
    std::string author;
    std::string description;
    std::vector<ModpackEntry> mods; // in file order
    std::string dir;                // directory of modpack.ini
    std::string local_mods_dir;     // dir + "/mods" (scanned if present)

    static bool parse(const std::string& ini_text, const std::string& dir, ModpackManifest* out,
                      std::vector<std::string>* errors);
    // `path` is the modpack.ini file (or a directory containing one)
    static bool load(const std::string& path, ModpackManifest* out, std::vector<std::string>* errors);
};

// ----------------------------------------------------------------- registry

class ModRegistry {
public:
    // Adds every subdirectory of `mods_dir` that has a mod.ini and every mod
    // package (*.mc2mod, see below) in it. A later scan replaces mods with the
    // same id (a modpack's own mods override the global ones). Within one
    // directory a folder wins over a package with the same id (authors test
    // their folder while the package is installed). Problems are appended to
    // errors() and problems(); valid mods still load.
    void scan(const std::string& mods_dir);
    // Where packages are unpacked (default: <temp>/mc2mod-packages).
    void setPackageCache(const std::string& dir) { package_cache_ = dir; }

    // A mod folder or package that could not be used, and why.
    struct Problem {
        std::string source; // folder or package path
        std::string reason;
    };
    const std::vector<Problem>& problems() const { return problems_; }
    // Informational lines (a folder hiding a package...).
    const std::vector<std::string>& notes() const { return notes_; }
    bool add(const ModManifest& m); // false on duplicate id within one scan

    const ModManifest* find(const std::string& id) const;
    std::vector<const ModManifest*> all() const; // sorted by id
    const std::vector<std::string>& errors() const { return errors_; }

private:
    void problem(const std::string& source, const std::string& reason);

    std::map<std::string, ModManifest> mods_;
    std::vector<std::string> errors_;
    std::vector<Problem> problems_;
    std::vector<std::string> notes_;
    std::string package_cache_;
};

struct Selection {
    std::vector<std::string> ids;
    std::map<std::string, VersionReq> required;   // from a modpack
    std::map<std::string, int> priority_override; // from a modpack
};

// Every enabled mod of the registry.
Selection selectEnabled(const ModRegistry& reg);

// The player's choices (mods.cfg in the user folder): which mods are on.
// A mod without a choice uses `enabled` of its mod.ini.
//   [mods]
//   blue_main_menu = on
//   red_main_menu = off
struct ModChoices {
    std::map<std::string, bool> on;

    static bool parse(const std::string& text, ModChoices* out, std::string* error);
    static bool load(const std::string& path, ModChoices* out, std::string* error);
    std::string toText() const;
    bool save(const std::string& path, std::string* error) const; // replaces atomically
    // The choice for a mod, or its default
    bool isOn(const ModManifest& m) const;
};
Selection selectChosen(const ModRegistry& reg, const ModChoices& choices);
// The mods a modpack lists (the registry must already contain them).
Selection selectModpack(const ModpackManifest& pack);

struct LoadOrder {
    std::vector<const ModManifest*> mods; // lowest precedence first
    std::vector<std::string> errors;      // empty = usable
    bool ok() const { return errors.empty(); }
};

// Checks requirements, dependencies (missing / wrong version / cycles) and
// conflicts, then orders the mods. Required dependencies that are present
// but not selected are pulled in automatically.
LoadOrder resolveLoadOrder(const ModRegistry& reg, const Selection& sel);

// ------------------------------------------------------------------ overlay

// Normalises a game path: lowercase, '/' separators, no "./" or leading '/'.
std::string normalizePath(const std::string& path);

// Virtual file system over the game directory: maps game paths to the file
// of the mod that wins for that path.
class Overlay {
public:
    struct Entry {
        std::string game_path;               // normalised game path (the key)
        std::string real_path;               // file to open
        std::string mod_id;                  // mod providing it
        std::vector<std::string> overridden; // earlier mods with the same file
        std::vector<std::string> layers;     // every mod's file, load order (last = real_path)
    };

    void build(const LoadOrder& order);
    // Real path of the mod file for a game path, or NULL if no mod has it.
    const Entry* find(const std::string& game_path) const;
    size_t size() const { return files_.size(); }
    const std::map<std::string, Entry>& files() const { return files_; }
    const std::vector<std::string>& modIds() const { return mod_ids_; }

private:
    std::map<std::string, Entry> files_; // normalised game path -> entry
    std::vector<std::string> mod_ids_;
};

// ------------------------------------------------- client part, game part
// In a LAN game only some mod files must be the same on every machine. The
// files of a mod fall into two parts, from the game path alone (authors set
// nothing):
//   Client  only changes what this player sees or hears: textures, UI art
//           and layouts, sounds and music, movies, fonts, shaders, models,
//           effects, cameras, localization/ texts. Each player may use their
//           own.
//   Game    changes how the game plays (the host decides, everyone must
//           match): data/objects (unit and weapon tables), missions, maps,
//           terrain, campaign, ABL scripts, data tables in data/art, model
//           settings, and every file the rules do not know (strict).
// A .fst archive is judged by its entries; a .pak by its own path (its
// packets have no names).
enum class ModPart { Client, Game };
struct PartInfo {
    ModPart part = ModPart::Game;
    std::string reason; // English, for tools and logs
};
PartInfo classifyGamePath(const std::string& game_path);
// classifyGamePath, and for a .fst file the archive's entries (`real_path`
// is the file to read; an unreadable archive counts as Game).
PartInfo classifyModFile(const std::string& game_path, const std::string& real_path);

struct ModFileInfo {
    std::string path;      // normalised game path
    std::string real_path; // file in the mod
    PartInfo info;
};
// Every content file of a mod with its part, by path.
std::vector<ModFileInfo> classifyMod(const ModManifest& m);

// The files the overlay serves whose part is Game, by path.
std::vector<const Overlay::Entry*> gamePartFiles(const Overlay& overlay);
// Hash of the game part of what the overlay serves: the path and bytes of
// every file it serves whose part is Game. 0 when there is none, so players
// without mods and players with only client files agree. Reads those files.
uint32_t gamePartHash(const Overlay& overlay);
// "id version" of the mods that serve game-part files, in load order ("" =
// none). LAN rooms announce it.
std::string gamePartSummary(const LoadOrder& order, const Overlay& overlay);
std::string gamePartSummary(const LoadOrder& order, const std::vector<const Overlay::Entry*>& game_files);

// Human readable summary: load order, files per mod, overridden files, errors.
std::string describe(const LoadOrder& order, const Overlay& overlay);

// ----------------------------------------------------------------- packages

// A mod package (*.mc2mod) is a zip of one mod: mod.ini and content/ either
// at the top or inside one folder (<id>/mod.ini, as `mc2mod package` writes).
// Players download it and drop it into the mods folder; the game unpacks it
// into a cache once (and again when the file changes), never into the mods
// folder itself.

struct ZipEntry {
    std::string name; // as stored ('/' separators)
    uint32_t method = 0, packed = 0, size = 0, crc = 0;
    uint64_t data_offset = 0;
};

// Reads the directory of a zip file. Entries are checked against the file
// size; reading an entry checks its size and CRC.
class ZipReader {
public:
    bool open(const std::string& path, std::string* error);
    const std::vector<ZipEntry>& entries() const { return entries_; }
    bool read(const ZipEntry& e, std::vector<uint8_t>* out, std::string* error) const;

private:
    std::string path_;
    std::vector<ZipEntry> entries_;
};

struct PackageLimits {
    uint64_t max_total_size = 2ull << 30; // unpacked bytes
    size_t max_files = 50000;
};

// Checks a package without unpacking it: a readable zip, safe names (no
// absolute paths, "..", drive letters or backslashes leaving the folder), no
// names that differ only in case, sizes within `limits`, exactly one mod.ini
// that parses. Fills `manifest` (dir = "") and the prefix of the mod folder
// inside the zip ("" or "<folder>/").
bool checkPackage(const std::string& path, ModManifest* manifest, std::string* prefix,
                  std::vector<std::string>* errors, const PackageLimits& limits = PackageLimits());

// Unpacks a checked package into <cache_dir>/<name>-<hash of path>/ unless
// that folder already holds this version of the file. Returns the mod
// folder (with mod.ini) in *mod_dir.
bool unpackPackage(const std::string& path, const std::string& cache_dir, std::string* mod_dir,
                   std::vector<std::string>* errors, const PackageLimits& limits = PackageLimits());

bool isPackageFile(const std::string& path); // *.mc2mod (any case)
#define MC2MOD_PACKAGE_EXT ".mc2mod"

// --------------------------------------------------------------- scaffolding

// Creates <mods_dir>/<id>/mod.ini, content/ (with data/ subfolders) and a
// README. Fails if the directory exists or the id is invalid.
bool createModSkeleton(const std::string& mods_dir, const std::string& id, const std::string& name,
                       std::string* error);
// Creates <mods_dir>/<id>/ as a copy of another mod (a folder or a .mc2mod
// package, unpacked into cache_dir), such as the sample "Mod Starter Kit":
// mod.ini gets the new id and name, version 0.1.0 and enabled = true.
bool createModFromTemplate(const std::string& mods_dir, const std::string& template_path,
                           const std::string& id, const std::string& name,
                           const std::string& cache_dir, std::string* error);
// Writes a modpack.ini listing `mods` (each "id" or "id=requirement").
bool createModpack(const std::string& path, const std::string& id, const std::string& name,
                   const std::vector<std::string>& mods, std::string* error);

// Checks a single mod: manifest, a non-empty content folder, and file names
// that differ only in case (the game matches names case-insensitively).
std::vector<std::string> validateMod(const std::string& mod_dir);

} // namespace mc2mod

#endif
