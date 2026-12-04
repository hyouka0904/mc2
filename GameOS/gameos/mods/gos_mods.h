// SPDX-License-Identifier: GPL-3.0-only
#ifndef GOS_MODS_H
#define GOS_MODS_H

// Mods inside the running game (see mods/mod_system.h for the model).
//
// GameOS main calls gos_ModsInit() before the game starts, from the command
// line options -mods <dir> and -modpack <modpack.ini>; without options a
// ./mods directory next to the game is used when it exists (all enabled
// mods). The file layer (mclib/file.cpp) then asks gos_ModResolvePath() for
// every file it opens; fonts, shaders, gos textures and streamed audio use
// gos_ModPathOr().

#include <string>

// Returns false if mods were requested but cannot be used (missing
// dependency, conflict, bad manifest...). *report describes the result
// either way. Mods are inactive after a failure.
bool gos_ModsInit(const char* mods_dir, const char* modpack_file, std::string* report);
void gos_ModsShutdown();
bool gos_ModsActive();

// Path of the mod file that replaces / adds `game_path`, or NULL when no
// active mod provides it. The pointer stays valid until gos_ModsShutdown().
const char* gos_ModResolvePath(const char* game_path);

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
