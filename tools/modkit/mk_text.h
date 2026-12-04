// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_TEXT_H
#define MC2_MK_TEXT_H

// Game text in mods (F7, GameOS/gameos/mods/mod_strings.h) for the tools:
// the game's names and English texts, and the check of a mod's
// content/localization/<code>/strings.txt files.

#include "mod_strings.h"

#include <string>
#include <vector>

namespace mc2mk {

// The game's IDS_ names and English texts (res/string_table)
mc2mod::StringLookup gameStrings();

// Every bad entry of the mod's strings.txt files ("localization/<code>/
// strings.txt:<line>: reason"); the game skips them. `counts` gets
// "localization/<code>/strings.txt: N entries" per file.
std::vector<std::string> checkModText(const std::string& mod_dir, std::vector<std::string>* counts = nullptr);

// The languages a mod can change: "en", the packs of the game directory
// and those the mod adds (localization/<code>/language.ini), by code.
std::vector<std::string> textLanguages(const std::string& game_dir, const std::string& mod_dir);

} // namespace mc2mk

#endif
