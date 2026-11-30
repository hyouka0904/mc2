// SPDX-License-Identifier: GPL-3.0-only
// Reads data/coop/* through the game's file system: a mod's copy wins over
// a loose file, which wins over the .fst archives.
#include "coopconfig.h"

#include "file.h"
#include "paths.h"

#include <cstdio>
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
