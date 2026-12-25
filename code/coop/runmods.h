// SPDX-License-Identifier: GPL-3.0-only
// Mods of roguelike runs (ROADMAP M6 R5). Each level's shop offers three
// mods (data/coop/mods.csv); a player pays a mod's unlock fee once per run,
// then its install fee for each 'Mech it goes on. A 'Mech takes one mod.
// Mods are stat multipliers (code/coop/modifiers.h): green ones only gain,
// yellow ones trade, red ones gain much and cost much. Fees paid are not
// given back when a mod is taken off or replaced.
//
// Every 'Mech is sold back at the end of a level (R2), so the installs end
// with the level too; the unlocks stay to the end of the run.
//
// No engine dependency: unit_runmods compiles it alone.
#pragma once

#include "modifiers.h"
#include "run.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace coop {

enum RunModTier { MOD_GREEN = 0, MOD_YELLOW, MOD_RED, MOD_TIER_COUNT };

struct RunMod {
	std::string	id;			// the csv's name ("focus", ...); IDS_RUNMOD_0 + index names it
	int			tier = MOD_GREEN;
	int			unlockCost = 0;
	int			installCost = 0;
	Modifiers	effect;
	int			weaponClass = WEAPON_OTHER;	// a weapon mod: the stats are for that class's weapons only
	HitEffects	hit;					// what that class's hits do besides damage
};

typedef std::vector<RunMod> RunModTable;

const int kMaxRunMods = 32;
// The string naming mod `index`: IDS_RUNMOD_0.. for the first 11, IDS_RUNMOD_11.. after
// (the ids are not contiguous). 0 for none.
int RunModNameString(int index);			// RunPlayer::unlocked has a bit each

// Lines "id,tier,unlock,install,stat=multiplier[;stat=multiplier]";
// tier green|yellow|red, stats damage_dealt damage_taken accuracy range
// heat ammo. '#' comments and bad lines are skipped. A weapon mod adds
// class=<laser|ppc|flamer|autocannon|gauss|machinegun|lrm|srm> and may add
// hit effects: splash=<share>:<radius>, mark=<extra damage taken>:<seconds>,
// burn=<damage per second>:<seconds>, ion=<seconds>, selfjam=<chance>:<seconds>.
// A weapon mod's stats are for that class's weapons only (damage_taken stays
// the whole 'Mech's).
RunModTable ParseRunModsCsv(const char* text, size_t len);
const char* RunModStatName(Stat s);

// The level's three offers (different mods; more yellow and red later on).
void RunModOffers(const RunModTable& table, uint32_t seed, int level, int out[3]);

// What the player has to spend now: their money less what they paid this level.
int RunModAvailable(const RunPlayer& p, int money);

// Pays for and records an unlock or an install; false when it cannot be.
// slot: the 'Mech's place in the player's drop; mod -1 takes it off (free).
bool RunModUnlock(RunPlayer& p, const RunModTable& table, int mod, int money);
bool RunModInstall(RunPlayer& p, const RunModTable& table, int slot, int mod, int money);

} // namespace coop
