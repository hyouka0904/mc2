// SPDX-License-Identifier: GPL-3.0-only
// Settings of the new LAN modes (ROADMAP M2 S1): data/coop/coop_modes.fit
// and data/coop/budget.csv, plain text so they can be tuned and modded
// without a rebuild. The original multiplayer game (MODE_CLASSIC) reads
// nothing from here and keeps its own rules.
//
// The parsers work on text in memory and have no engine dependency (the
// unit test compiles them alone); CoopConfigLoad() in coopconfig_load.cpp
// reads the files through the game's file system (mods, loose files, .fst).
#pragma once

#include <vector>

#include <cstddef>

namespace coop {

enum GameMode : unsigned char {
	MODE_CLASSIC = 0,		// the original multiplayer game: untouched by M2+
	MODE_COOP,				// M3 co-op assault
	MODE_ROGUE_ASSAULT,		// M6 roguelike assault
	MODE_ROGUE_DEFENSE,		// M6 roguelike defence
	MODE_VERSUS,			// M7 two-player versus
	MODE_COUNT
};

const int kMaxPlayers = 8;	// the original room limit

struct ModeConfig {
	char	id[24];				// block name in coop_modes.fit
	int		minPlayers;			// 1: the host may start alone
	int		maxPlayers;
	int		baseBudget;			// C-Bills for one player (100% in budget.csv)
	int		dropTonnage;		// per player
	bool	unlimitedAmmo;
	bool	supplyDepots;		// S3 supply ways
	bool	airdrops;
	bool	repairTruck;
	bool	callSupply;
	bool	salvageAmmo;
	float	callSupplyCooldown;	// seconds
	int		callSupplyCost;		// resource points a called-in drop costs
	char	shopPool[32];
	char	defaultMap[32];		// M3: the map a new room of this mode starts with ("" = none)
};

struct CoopConfig {
	ModeConfig	modes[MODE_COUNT];
	int			budgetPercent[kMaxPlayers + 1];	// index = players
};

// Built-in values, used for anything the files leave out.
void CoopConfigDefaults(CoopConfig& cfg);

// coop_modes.fit: one [block] per mode, FIT lines "<type> key = value".
// Unknown blocks and keys are ignored. Returns false (and leaves the
// defaults) when the text is not a FIT file.
bool ParseCoopModes(const char* text, size_t len, CoopConfig& cfg);

// budget.csv: "players,percent" lines; '#' starts a comment, a header line
// that is not a number is skipped. Players with no line keep the default.
bool ParseBudget(const char* text, size_t len, CoopConfig& cfg);

// One player's budget for `players` players (clamped to 1..kMaxPlayers).
int PlayerBudget(const CoopConfig& cfg, GameMode mode, int players);

// "coop" -> MODE_COOP; MODE_CLASSIC for "classic", null or unknown names.
GameMode ModeFromName(const char* name);
const char* ModeName(GameMode mode);

// M3: the mode a map is made for ([MissionSettings] GameMode in its .fit),
// MODE_CLASSIC for the original maps.
GameMode MapGameMode(const char* mapName);
// M3 C3: the shop a new-mode map brings ([MissionSettings] PurchaseFile,
// a file in data/missions without .fit). False when it has none.
bool MapPurchaseFile(const char* mapName, char* out, int size);
// M7: a versus map's [Versus] Mode: 0 capture, 1 annihilate, -1 none
int MapVersusKind(const char* mapName);

// The game's copy, loaded on first use (CoopConfigLoad reloads it).
const CoopConfig& Coop();
void CoopConfigLoad();

// A whole file through the game's file system (mods, loose files, .fst).
bool ReadGameFile(const char* path, std::vector<char>& out);

} // namespace coop
