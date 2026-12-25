// SPDX-License-Identifier: GPL-3.0-only
// Roguelike runs (ROADMAP M6): rogue_assault and rogue_defense rooms play a
// run of generated levels (code/gen/mapgen.h, names gen1_x... / gen1_z...).
// Between levels every player keeps their own C-Bills: what was left after
// buying, the surviving 'Mechs sold back at their health (damage costs its
// repair) and the level's reward. A failed level ends the run; the last level
// won wins it. Every second level from the third on the host picks one of
// three pairs of a player curse and an enemy blessing; they stay to the end.
//
// Only the host keeps and changes the run (and saves it, so the same host
// can carry on another day); the clients see what the host sends. This
// file has no engine dependency (unit_run compiles it alone); the game's
// side is run_game.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace coop {

const int kRunPlayers = 8;
const int kRunMaxPicks = 8;		// curses (and blessings) a run can gather
const int kRunSlots = 12;		// 'Mechs of one player's drop (R5 installs)

// Player curses and enemy blessings (R6). The numbers are saved in run files
// and sent to clients: add at the end only.
enum RunCurse : uint8_t {
	CURSE_REPAIR = 0,		// repairs cost 50% more (less back for damaged 'Mechs)
	CURSE_INCOME,			// level rewards -15%
	CURSE_TONNAGE,			// drop tonnage -10
	CURSE_EXTRACTION,		// extraction time -20%
	CURSE_DAMAGED,			// player units take 10% more damage
	CURSE_ACCURACY,			// player hit chance -8%
	CURSE_HEAT,				// player weapons make 15% more heat
	CURSE_COUNT
};

enum RunBlessing : uint8_t {
	BLESS_ARMOR = 0,		// enemies take 13% less damage (armor +15%)
	BLESS_ACCURACY,			// enemy hit chance +8%
	BLESS_DAMAGE,			// enemy damage +10%
	BLESS_RANGE,			// enemy weapon range +15%
	BLESS_ELITE,			// the levels are made one difficulty step harder
	BLESS_COUNT
};

// Tunable numbers (data/coop/rogue.fit, block [Run]; R9 lists them).
struct RunRules {
	int		levels = 10;			// a run's length
	int		bossEvery = 5;			// every 5th level is made 2 steps harder
	int		rewardBase = 250000;	// a won level: base + perLevel * level
	int		rewardPerLevel = 50000;
	int		rewardOptional = 60000;	// each optional objective done
	int		rewardKill = 8000;		// each enemy unit the player destroyed
	int		allAlivePercent = 20;	// bonus when the player lost no 'Mech
	int		curseFirstLevel = 3;	// curse choices before levels 3, 5, 7, 9
	int		curseEvery = 2;
	int		rerollBase = 20000;		// R3: a player's first reroll of their shop this level
	int		rerollGrowth = 150;		// percent: each next reroll costs this much of the last
	int		rerollMax = 10;			// rerolls a player may buy per level
};

struct RunPlayer {
	char	name[32] = "";
	int		money = 0;
	int		kills = 0;				// over the run
	int		lost = 0;				// 'Mechs lost over the run
	// R5 mods (code/coop/runmods.h)
	uint32_t	unlocked = 0;		// bit per mod, for the whole run
	int		modSpent = 0;			// fees paid this level (out of `money`)
	uint8_t	installs[kRunSlots] = {};	// mod + 1 per drop slot this level; 0 none
	uint8_t	rerolls = 0;				// R3: shop rerolls bought this level
};

struct RunState {
	int			mode = 0;			// GameMode; 0: no run
	uint32_t	seed = 0;
	int			level = 1;			// the level to play next
	bool		over = false;		// the run ended (summary until the next start)
	bool		won = false;
	int			lastLevel = 0;		// the level the run ended on
	int			numPlayers = 0;
	RunPlayer	players[kRunPlayers];
	int			numCurses = 0;
	uint8_t		curses[kRunMaxPicks] = {};
	uint8_t		blessings[kRunMaxPicks] = {};	// pair i = curses[i] + blessings[i]
	bool		choosing = false;	// the host has three pairs to pick from
	uint8_t		offerCurse[3] = {}, offerBless[3] = {};
};

// R3: every player has their own shop each level ('Mechs and mods): its
// salt is the player's place in the run and their rerolls. Salt 0 (the
// first player, no reroll) is the level's own shop. Every machine makes a
// shop from the map's name and the salt (gen::ShopMechs, RunModOffers).
const int kRunMaxRerolls = 15;
int RunShopSalt(int playerIndex, int rerolls);
uint32_t RunShopSeed(uint32_t seed, int salt);	// the seed of the salted mod offers
// What a player's next reroll costs.
int RunRerollCost(const RunRules& rules, int rerolls);
int RunPlayerIndex(const RunState& run, const char* name);

// A new run of `mode` (fresh players, level 1).
void RunStart(RunState& run, int mode, uint32_t seed);

// The level's map: gen1_x<seed>_<difficulty> (assault) or gen1_z... (defense).
std::string RunMapName(const RunState& run, const RunRules& rules);
int RunDifficulty(const RunState& run, const RunRules& rules, int level);
uint32_t RunLevelSeed(uint32_t seed, int level);

// The player of that name, added with `startMoney` when `add` and unknown.
RunPlayer* RunFindPlayer(RunState& run, const char* name, bool add, int startMoney);

int RunCurseCount(const RunState& run, int curse);
int RunBlessingCount(const RunState& run, int blessing);

// What a level brought one player.
struct RunPlayerReport {
	const char*	name = "";
	int			left = 0;			// C-Bills not spent on the drop
	int			mechValue = 0;		// sum of the surviving 'Mechs' prices x health
	int			damageValue = 0;	// sum of the surviving 'Mechs' prices x (1 - health)
	int			kills = 0;
	int			mechsLost = 0;
};

struct RunReport {
	bool			success = false;
	int				optionalDone = 0;
	int				numPlayers = 0;
	RunPlayerReport	players[kRunPlayers];
};

// A won level's reward for one player (before the all-alive bonus is known:
// pass allAlive).
int RunReward(const RunState& run, const RunRules& rules, int level, int optionalDone, int kills, bool allAlive);

// Applies the level's end: the players' C-Bills, the next level (or the end
// of the run) and, when one is due, three curse pairs to choose from.
void RunLevelEnded(RunState& run, const RunRules& rules, const RunReport& report);

// The host picks offer 0..2: it joins the run's curses.
bool RunPick(RunState& run, int offer);

// Run files (text, FIT lines). False when the text is not one.
std::string RunSave(const RunState& run);
bool RunLoad(const char* text, size_t len, RunState& run);

// data/coop/rogue.fit [Run]; unknown keys are ignored.
bool ParseRunRules(const char* text, size_t len, RunRules& rules);

} // namespace coop
