// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_FXCHECK_H
#define MC2_FXCHECK_H

// Checks the effect files a mod brings (data/effects/<name>.fx and
// weapon_<row>.fit) before the game reads them. No engine dependencies.

#include <map>
#include <stddef.h>
#include <stdint.h>
#include <string>

// True when gosFX can load the file: known kinds and versions, no list
// longer than the data, effects starting only effects of the file, never
// themselves, and nothing after the last one. gosFX itself checks nothing.
// `why` gets the reason otherwise.
bool fxLibraryOk(const uint8_t* data, size_t size, std::string* why);

// weapon_<row>.fit: "[Effects]" and "[Look]" with lines "type Name = value".
// Adds to `out` as "effects/flight" -> "PPC_Trail", "look/middlergb" ->
// "0xff0000" (keys in lower case), so files of several mods add up. False
// (nothing added) with the reason when a line cannot be read or names an
// unknown setting.
typedef std::map<std::string, std::string> FxWeaponSettings;
bool fxReadWeaponSettings(const std::string& text, FxWeaponSettings* out, std::string* why);

// "data/effects/weapon_12.fit" -> 12, anything else -> -1
int fxWeaponRow(const std::string& game_path);

#endif
