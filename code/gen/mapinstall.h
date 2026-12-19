// SPDX-License-Identifier: GPL-3.0-only
// The game's side of the map generator (code/gen/mapgen.h).
//
// A generated map has a name that says how to make it (gen1_<mode><seed>_<level>).
// When the game asks for data/missions/<that name>.fit (or .pak, .pass, or
// data/textures/<name>.burnin.tga) the file layer asks here first: the map
// is made once per run into <user folder>/generated/ and that file is used.
// Every machine of a LAN game makes the map itself; the room compares the
// map's GUID (a hash of its content) before a player may get ready, so a
// machine whose build makes a different map cannot start with it.
#pragma once

#include <string>

namespace gen {

struct GeneratedMap;

// Hooks the file layer (gos_SetGeneratedFileProvider). Call before the
// first data file is opened.
void InstallMapFileProvider();

// Writes the map's files under <root>/data/missions and <root>/data/textures.
bool WriteGeneratedMap(const GeneratedMap& map, const std::string& root, std::string* error);

// -genmap <seed> <difficulty> <assault|defense> <dir>: makes the map into
// <dir>, with a preview (<name>.preview.tga), and prints a summary.
// Returns the process exit code.
int RunGenMapCommand(const char* seed, const char* difficulty, const char* mode, const char* dir);

} // namespace gen
