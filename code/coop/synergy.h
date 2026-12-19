// SPDX-License-Identifier: GPL-3.0-only
// Synergy tags of roguelike runs (ROADMAP M6 R4). Every 'Mech chassis has
// one or two tags (data/coop/synergy.csv). When enough of one player's own
// deployed 'Mechs share a tag (2 / 3 / 4), that player's 'Mechs get the
// tag's bonus; other players' 'Mechs never count or profit.
//
// The bonuses are stat multipliers (code/coop/modifiers.h), so only the
// host computes them. No engine dependency: unit_synergy compiles it alone.
#pragma once

#include "modifiers.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace coop {

enum SynergyTag {
	TAG_ASSAULT = 0,	// damage dealt
	TAG_SNIPER,			// weapon range
	TAG_SCOUT,			// hit chance (the roadmap's sight bonus: no sight hook yet)
	TAG_HEAVY,			// damage taken
	TAG_MISSILE,		// ammo a shot uses
	TAG_ENERGY,			// weapon heat
	TAG_COMMAND,		// hit chance
	TAG_COUNT
};

const int kSynergySteps = 3;		// 2, 3 and 4 'Mechs

// Tag names as the csv writes them ("assault", ...); TAG_COUNT if unknown.
SynergyTag SynergyTagFromName(const std::string& name);
const char* SynergyTagName(SynergyTag tag);

// chassis name (lower case) -> tag bits
typedef std::map<std::string, unsigned> SynergyTable;
// Lines "Chassis,tag[,tag]"; '#' comments and unknown tags are skipped.
SynergyTable ParseSynergyCsv(const char* text, size_t len);
// The tags of a unit by its chassis name (case does not matter; the
// longest table name the unit's name starts with).
unsigned SynergyTagsOf(const SynergyTable& table, const char* chassis);

// How many 'Mechs of one player carry each tag -> that player's bonus.
int SynergyStep(int mechs);		// 0 none, 1..3
Modifiers SynergyBonus(const int counts[TAG_COUNT]);

} // namespace coop
