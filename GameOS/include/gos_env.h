// SPDX-License-Identifier: GPL-3.0-only
// Every MC2_* environment variable the game reads, in one list.
//
// Code reads them only through gos_Env(GosEnv::NAME); tests/check_env.py
// (ctest env_vars) fails on a getenv("MC2_...") anywhere else and on a
// variable a script or document uses that is not listed here. Most are test
// or debugging hooks: players never need them, and none changes the rules of
// a game except where noted.
//
// X(NAME, purpose)
#pragma once

#include <cstdlib>

#define GOS_ENV_LIST(X) \
	/* players and packagers */ \
	X(LANGUAGE,               "language pack code to use instead of the saved choice") \
	X(USER_DIR,               "settings and saves folder instead of SDL_GetPrefPath") \
	X(UPDATE_URL,             "release feed for the update check (update tests)") \
	X(NO_UPDATE_CHECK,        "1: never ask GitHub for a newer release") \
	X(NO_LOG_FILE,            "set: no log file in the user folder") \
	X(REPORT_DIR,             "folder for bug report bundles instead of the desktop") \
	/* tests: dialogs, movies, text */ \
	X(NO_DIALOGS,             "set: dialogs and asserts go to stderr instead of a window") \
	X(NO_MOVIES,              "1: skip the movies") \
	X(L10N_MARK,              "1: mark text that is not translated (language tests)") \
	X(TEST_SHOW_TEXT,         "print the first drawn text that contains this") \
	X(TEST_MOD_FILES,         "1: print each mod file the first time it is opened") \
	X(TEST_NO_RELAUNCH,       "set: do not start the game again after an update or restart") \
	X(TEST_LAN_ADDRESS,       "the LAN address the room shows (screenshots)") \
	X(DEBUG_KEYS,             "1: the original's debug and cheat keys; 0: off (players)") \
	X(MEM_REPORT,             "set: print memory use at the main menu") \
	X(PROFILE_SIM,            "interval of the simulation timing report (0: off)") \
	X(GPU_DEBUG,              "set: Vulkan validation layers for the SDL3 GPU backend") \
	/* tests: LAN */ \
	X(GAME_MODE,              "new mode (coop, ...) for rooms on original maps: changes the rules (tests only)") \
	X(NET_TEST_PORT,          "UDP port instead of 27015 (0: any free port)") \
	X(NET_TEST_MAP,           "map the room loads in every mode") \
	X(NET_TEST_VERSION,       "game version to announce (version mismatch test)") \
	X(NET_TEST_PROTOCOL,      "wire stamp to announce (protocol mismatch test)") \
	X(NET_TEST_CHARGE,        "set: fixed spawn zones and a charge after 10 s") \
	X(NET_TEST_ROSTER_START,  "first net roster index (unit limit test)") \
	X(NET_LOG,                "LAN log level") \
	X(NET_SIM_LAG_MS,         "test aid: hold every LAN message this many milliseconds") \
	X(NET_SIM_LOSS,           "test aid: drop this percentage of received LAN datagrams") \
	X(NET_TRAFFIC,            "seconds between bandwidth reports") \
	X(NET_LATENCY_LOG,        "set: print each order's round trip on the client") \
	X(NET_STATEFILE,          "file the game writes its unit states to every second") \
	X(NET_DEBUG_COMBAT,       "set: print every hit, damage and destruction in LAN games") \
	X(TRACK_UNITS,            "seconds between [track] unit position lines") \
	/* tests: co-op */ \
	X(COOP_TEST_OBJECTIVES,   "seconds between automatic objective completions") \
	X(COOP_TEST_BURN,         "set: drain the units' ammo 20 s into a new-mode mission (ammo tests)") \
	X(COOP_TEST_CALL_SUPPLY,  "seconds: each player calls in a supply drop at its first unit (the host pays the RP, halves ammo)") \
	X(COOP_TEST_SUPPLY,       "seconds after which the supply depot counts as captured") \
	X(RUN_SEED,               "roguelike runs: the seed of a new run (hex) instead of a random one") \
	X(RUN_PICK,               "roguelike runs: the host picks this curse pair (0-2) by itself (bot tests)") \
	X(RUN_TEST_HIT,           "roguelike runs, host: hit effects (mods.csv syntax, e.g. splash=0.3:60;mark=0.1:5) for each player 'Mech's first weapon class (bot tests)") \
	X(RUN_MOD,                "roguelike runs: 1 = the local player unlocks the first mod offer and fits it on the first 'Mech, 2 = rerolls the shop first (bot tests)") \
	X(RESULTS_TEST_PLAYERS,   "new-mode results screen: copy the cards up to this many players (layout tests)")

enum class GosEnv {
#define GOS_ENV_ENUM(name, purpose) name,
	GOS_ENV_LIST(GOS_ENV_ENUM)
#undef GOS_ENV_ENUM
	Count
};

// "MC2_LANGUAGE" for GosEnv::LANGUAGE.
inline const char* gos_EnvName(GosEnv e)
{
	static const char* const names[] = {
#define GOS_ENV_NAME(name, purpose) "MC2_" #name,
		GOS_ENV_LIST(GOS_ENV_NAME)
#undef GOS_ENV_NAME
	};
	return names[(int)e];
}

// The variable's value, or null when it is not set.
inline const char* gos_Env(GosEnv e)
{
	return std::getenv(gos_EnvName(e));
}

// Set to something other than "" and "0".
inline bool gos_EnvOn(GosEnv e)
{
	const char* v = gos_Env(e);
	return v && v[0] && !(v[0] == '0' && !v[1]);
}
