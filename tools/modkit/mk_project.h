// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_PROJECT_H
#define MC2_MK_PROJECT_H

// Mod projects (F1): a mod folder (mod.ini + content/) being edited, the
// game files it overrides, checks before saving, packaging and launching the
// game with it.

#include "mk_fst.h"
#include "mod_system.h"

namespace mc2mk {

// mod.ini text for a manifest (the reverse of ModManifest::parse).
std::string manifestToIni(const mc2mod::ModManifest& m);

// Problems found before saving: the manifest itself, the content folder,
// and every dependency / conflict against the other mods in `mods_dir`
// (missing, wrong version). Warnings do not block saving.
struct CheckResult {
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};
CheckResult checkMod(const std::string& mod_dir, const std::string& mods_dir);
// Same for a manifest that is not saved yet (`m.dir` must be set).
CheckResult checkManifest(const mc2mod::ModManifest& m, const std::string& mods_dir);

// Writes mod.ini after checkManifest found no errors.
bool saveManifest(const mc2mod::ModManifest& m, const std::string& mods_dir, CheckResult* result);

// Game paths of the files in the mod's content folder.
std::vector<std::string> modFiles(const std::string& mod_dir);
std::string contentPath(const std::string& mod_dir, const std::string& game_path);

// Copies a game file (loose or from an archive) into the mod.
bool addGameFile(const GameFiles& game, const std::string& mod_dir, const std::string& game_path, std::string* error);

// A mod package (.mc2mod, a zip: <id>/mod.ini, <id>/content/...). The
// game's EULA.txt is added as <id>/EULA.txt when `eula_path` exists: the
// original art may only be shared under its terms (non-commercial). The
// written file is checked as the game checks it (mc2mod::checkPackage).
bool packageZip(const std::string& mod_dir, const std::string& zip_path, const std::string& eula_path,
                std::string* error);

// Minimal zip writer (deflate) and reader, also used by the tests.
bool writeZip(const std::string& path, const std::vector<std::pair<std::string, Bytes> >& files, std::string* error);
bool readZip(const std::string& path, std::vector<std::pair<std::string, Bytes> >* files, std::string* error);

// The game executable in a game folder ("" when none).
std::string findGameExecutable(const std::string& game_dir);
// Command line that starts the game with only this mod (and the mods it
// needs): a modpack listing it is written to `pack_path`.
std::vector<std::string> launchCommand(const std::string& game_dir, const std::string& mods_dir,
                                       const std::string& mod_id, const std::string& pack_path, std::string* error);
// Starts a program without waiting (returns false if it could not start).
bool startProcess(const std::vector<std::string>& argv, const std::string& work_dir, std::string* error);
// Runs a program and returns its standard output (the game's -version).
bool runProcess(const std::vector<std::string>& argv, std::string* output, int timeout_ms = 15000);
// The game data folder (with the .fst archives) for a folder that holds the
// game or the studio: itself, ../share/mechcommander2 or ../Resources.
std::string findGameDataDir(const std::string& start);
// The game's EULA.txt (licenses/ in packages); "" when missing.
std::string findEula(const std::string& game_dir);
// The version a game executable reports ("" when it cannot be run).
std::string gameVersion(const std::string& game_dir);

} // namespace mc2mk

#endif
