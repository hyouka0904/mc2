// SPDX-License-Identifier: GPL-3.0-only
#ifndef GOS_MODS_H
#define GOS_MODS_H

// Mods inside the running game (see mods/mod_system.h for the model).
//
// GameOS main calls gos_ModsInit() before the game starts. With the command
// line options -mods <dir> and -modpack <modpack.ini> exactly those mods are
// used and any problem stops the game. Without them the game uses the mods
// folder next to the game (if any) and the player's mods folder
// <user dir>/mods (folders and *.mc2mod packages; created if missing), with
// the choices of <user dir>/mods.cfg (Options > Mods); a mod without a choice
// uses `enabled` of its mod.ini. Problems there are reported and the game
// starts without the mods that cannot be used. The file layer (mclib/file.cpp) then asks gos_ModResolvePath() for
// every file it opens; fonts, shaders, gos textures and streamed audio use
// gos_ModPathOr().

#include <map>
#include <stdint.h>
#include <string>
#include <vector>

// Returns false if mods were requested on the command line but cannot be
// used (missing dependency, conflict, bad manifest...). *report describes
// the result either way. Mods are inactive after a failure. `user_dir` may be
// NULL (no player mods folder).
bool gos_ModsInit(const char* mods_dir, const char* modpack_file, const char* user_dir,
                  std::string* report);
void gos_ModsShutdown();
bool gos_ModsActive();

// ------------------------------------------------- choosing mods (Options)

struct gos_ModInfo {
    std::string id;          // "" for a folder or package that cannot be read
    std::string name, version, author, description;
    // per language code (lowercase): mod.ini name.<code>, description.<code>
    std::map<std::string, std::string> names, descriptions;
    std::string source;      // folder or .mc2mod file
    bool on = false;         // chosen (or enabled by default)
    bool active = false;     // in use in this run
    std::string problem;     // why it cannot be used ("" = fine)
    std::vector<std::string> needs; // required mods (ids)
};

// Mods were chosen on the command line (-mods / -modpack): Options cannot
// change them.
bool gos_ModsFromCommandLine();
// Installed mods by name, then folders and packages that cannot be used.
const std::vector<gos_ModInfo>& gos_ModsInstalled();
// The player's mods folder ("" without a user folder).
std::string gos_ModsUserFolder();
// Problems the mods turned on in `on` (id -> on) would have: missing or
// wrong dependencies, conflicts. Empty = they can be used together.
std::vector<std::string> gos_ModsCheckChoice(const std::map<std::string, bool>& on);

// Only the mods' game part (mod_system.h, "client part, game part") must
// match in a LAN game: "id version" of the mods that change how the game
// plays ("" = none) and a hash of those files (0 = none). Mods that only
// change what a player sees or hears are left out.
std::string gos_ModsGameSummary();
uint32_t gos_ModsGameHash();

// Writes mods.cfg; used at the next start.
bool gos_ModsSaveChoice(const std::map<std::string, bool>& on, std::string* error);

// Files a program makes when they are first asked for (generated maps,
// code/gen/mapinstall.cpp). The provider gets the normalised game path
// (lowercase, '/') and returns the file to use, or NULL; it is asked before
// the mods. The returned pointer must stay valid.
typedef const char* (*gos_GeneratedFileProvider)(const char* normalized_game_path);
void gos_SetGeneratedFileProvider(gos_GeneratedFileProvider provider);

// Path of the mod file that replaces / adds `game_path`, or NULL when no
// active mod provides it. The pointer stays valid until gos_ModsShutdown().
const char* gos_ModResolvePath(const char* game_path);

// Every active mod's file for `game_path`, in load order (the last one is
// what gos_ModResolvePath returns). For files whose entries add up across
// mods, such as localization/<code>/strings.txt.
std::vector<std::string> gos_ModFilesFor(const char* game_path);
// Normalised game paths (lowercase, '/') of the mod files under `prefix`
// ("localization/").
std::vector<std::string> gos_ModPathsUnder(const char* prefix);

// The mod file for `game_path` if a mod provides one, else `game_path`.
// For loaders outside the file layer (fonts, shaders, gos textures).
// True for a relative path with a non-ASCII byte: game data is ASCII, so
// such a name came from translated text. gos_CheckGamePath() reports it
// once on stderr ("[l10n] non-ASCII game file path"); every lookup through
// gos_ModResolvePath() is checked.
bool gos_IsBadGamePath(const char* path);
void gos_CheckGamePath(const char* path);

inline const char* gos_ModPathOr(const char* game_path)
{
    const char* mod_path = gos_ModResolvePath(game_path);
    return mod_path ? mod_path : game_path;
}

#endif
