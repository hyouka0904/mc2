// SPDX-License-Identifier: GPL-3.0-only
// Reads data/coop/* through the game's file system: a mod's copy wins over
// a loose file, which wins over the .fst archives.
#include "coopconfig.h"

#include "file.h"
#include "paths.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace coop {

static CoopConfig g_config;
static bool g_loaded = false;

bool ReadGameFile(const char* path, std::vector<char>& out)
{
	File f;
	if (f.open(path) != NO_ERR)
		return false;
	const unsigned long n = f.getLength();
	out.resize(n);
	const bool ok = n == 0 || f.read((MemoryPtr)out.data(), (long)n) == (long)n;
	f.close();
	return ok;
}

void CoopConfigLoad()
{
	CoopConfigDefaults(g_config);
	std::vector<char> text;
	if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "coop_modes.fit", text) &&
		!ParseCoopModes(text.data(), text.size(), g_config))
		fprintf(stderr, "[coop] data/coop/coop_modes.fit is not a FIT file: using built-in values\n");
	if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "budget.csv", text))
		ParseBudget(text.data(), text.size(), g_config);
	g_loaded = true;
}

const CoopConfig& Coop()
{
	if (!g_loaded)
		CoopConfigLoad();
	return g_config;
}

} // namespace coop

#include "tutorial.h"

namespace coop {

int TutorialKey(int mode, const char* map)
{
	// gen1_<e|s|r>...: code/gen/mapgen.h MapName
	static const char kKinds[] = "esr";
	if (mode == MODE_COOP && map && !strncmp(map, "gen1_", 5) && map[5])
		if (const char* k = strchr(kKinds, map[5]))
			return MODE_COUNT + (int)(k - kKinds);
	// M7: gen1_<v|w>... capture and annihilation; other maps say it in [Versus] Mode
	if (mode == MODE_VERSUS && map && !strncmp(map, "gen1_", 5) && (map[5] == 'v' || map[5] == 'w'))
		return MODE_COUNT + 3 + (map[5] == 'w');
	if (mode == MODE_VERSUS && map && map[0]) {
		const int kind = MapVersusKind(map);
		if (kind >= 0)
			return MODE_COUNT + 3 + kind;
	}
	return mode;
}

const char* TutorialName(int key)
{
	static const char* const kMissions[kMissionTutorials] = {"escort", "salvage", "scout", "pvp_capture", "pvp_annihilate"};
	if (key > MODE_CLASSIC && key < MODE_COUNT)
		return ModeName((GameMode)key);
	if (key >= MODE_COUNT && key < MODE_COUNT + kMissionTutorials)
		return kMissions[key - MODE_COUNT];
	return nullptr;
}

bool TutorialLoad(int key, Tutorial& out)
{
	std::memset(&out, 0, sizeof(out));
	const char* name = TutorialName(key);
	if (!name)
		return false;
	char path[256];
	snprintf(path, sizeof(path), "data" PATH_SEPARATOR "tutorial" PATH_SEPARATOR "%s.fit", name);
	std::vector<char> text;
	if (!ReadGameFile(path, text))
		return false;
	if (!ParseTutorial(text.data(), text.size(), out))
		fprintf(stderr, "[tutorial] %s is not a FIT file\n", path);
	return out.count > 0;
}

} // namespace coop

#include "inifile.h"
#include "cident.h"

namespace coop {

static bool MapSetting(const char* mapName, const char* key, char* out, int size)
{
	out[0] = '\0';
	if (!mapName || !mapName[0])
		return false;
	FullPathFileName path;
	path.init(missionPath, mapName, ".fit");
	FitIniFile file;
	if (file.open(path) != NO_ERR)
		return false;
	if (file.seekBlock("MissionSettings") != NO_ERR || file.readIdString(key, out, size - 1) != NO_ERR)
		out[0] = '\0';
	file.close();
	return out[0] != '\0';
}

int MapVersusKind(const char* mapName)
{
	FullPathFileName path;
	path.init(missionPath, mapName, ".fit");
	FitIniFile file;
	if (file.open(path) != NO_ERR)
		return -1;
	char mode[32] = "";
	if (file.seekBlock("Versus") != NO_ERR || file.readIdString("Mode", mode, sizeof(mode) - 1) != NO_ERR)
		mode[0] = '\0';
	file.close();
	if (!strcmp(mode, "capture"))
		return 0;
	if (!strcmp(mode, "annihilate"))
		return 1;
	return -1;
}

bool MapPurchaseFile(const char* mapName, char* out, int size)
{
	if (!MapSetting(mapName, "PurchaseFile", out, size))
		return false;
	// a shop file that is not there falls back to the faction's list
	FullPathFileName path;
	path.init(missionPath, out, ".fit");
	FitIniFile file;
	if (file.open(path) != NO_ERR) {
		fprintf(stderr, "[coop] map %s: shop %s missing, using the faction's\n", mapName, out);
		out[0] = '\0';
		return false;
	}
	file.close();
	return true;
}

GameMode MapGameMode(const char* mapName)
{
	if (!mapName || !mapName[0])
		return MODE_CLASSIC;
	char name[32];
	MapSetting(mapName, "GameMode", name, sizeof(name));
	return ModeFromName(name);
}

} // namespace coop
