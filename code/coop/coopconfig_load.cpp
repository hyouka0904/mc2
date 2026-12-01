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

static bool ReadWhole(const char* path, std::vector<char>& out)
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
	if (ReadWhole("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "coop_modes.fit", text) &&
		!ParseCoopModes(text.data(), text.size(), g_config))
		fprintf(stderr, "[coop] data/coop/coop_modes.fit is not a FIT file: using built-in values\n");
	if (ReadWhole("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "budget.csv", text))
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

bool TutorialLoad(int mode, Tutorial& out)
{
	std::memset(&out, 0, sizeof(out));
	if (mode <= MODE_CLASSIC || mode >= MODE_COUNT)
		return false;
	char path[256];
	snprintf(path, sizeof(path), "data" PATH_SEPARATOR "tutorial" PATH_SEPARATOR "%s.fit",
			 ModeName((GameMode)mode));
	std::vector<char> text;
	if (!ReadWhole(path, text))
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
