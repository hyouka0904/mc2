// SPDX-License-Identifier: GPL-3.0-only
// The new LAN modes' settings (code/coop/coopconfig.h): data/coop/*.
#include "mc2test.h"
#include "coopconfig.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace coop;

static std::string ReadRepoFile(const char* rel)
{
	std::string path = std::string(MC2_SOURCE_DIR) + "/" + rel;
	std::string out;
	if (FILE* f = std::fopen(path.c_str(), "rb")) {
		char buf[4096];
		size_t n;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			out.append(buf, n);
		std::fclose(f);
	}
	return out;
}

TEST(mode_names_round_trip)
{
	for (int m = 0; m < MODE_COUNT; ++m)
		CHECK_EQ((int)ModeFromName(ModeName((GameMode)m)), m);
	CHECK_EQ((int)ModeFromName("nonsense"), (int)MODE_CLASSIC);
	CHECK_EQ((int)ModeFromName(nullptr), (int)MODE_CLASSIC);
}

TEST(fit_values_override_defaults)
{
	CoopConfig cfg;
	CoopConfigDefaults(cfg);
	const char text[] =
		"FITini\r\n"
		"[coop]\r\n"
		"l MinPlayers = 2\t\t// comment\r\n"
		"l BaseBudget = 2000000\r\n"
		"b UnlimitedAmmo = TRUE\r\n"
		"b Airdrops = FALSE\r\n"
		"f CallSupplyCooldown = 45.5\r\n"
		"l CallSupplyCost = 1500\r\n"
		"st ShopPool = \"steiner // not a comment\"\r\n"
		"st DefaultMap = \"coop01\"\r\n"
		"l Unknown = 7\r\n"
		"[classic]\r\n"
		"l MaxPlayers = 1\r\n"
		"[versus]\r\n"
		"l MaxPlayers = 99\r\n"
		"FITend\r\n";
	CHECK(ParseCoopModes(text, sizeof(text) - 1, cfg));
	const ModeConfig& c = cfg.modes[MODE_COOP];
	CHECK_EQ(c.minPlayers, 2);
	CHECK_EQ(c.maxPlayers, kMaxPlayers);
	CHECK_EQ(c.baseBudget, 2000000);
	CHECK(c.unlimitedAmmo);
	CHECK(!c.airdrops);
	CHECK(c.callSupplyCooldown > 45.4f && c.callSupplyCooldown < 45.6f);
	CHECK_EQ(c.callSupplyCost, 1500);
	CHECK_EQ(cfg.modes[MODE_VERSUS].callSupplyCost, 2000);
	CHECK(std::strcmp(c.shopPool, "steiner // not a comment") == 0);
	CHECK(std::strcmp(c.defaultMap, "coop01") == 0);
	CHECK(cfg.modes[MODE_VERSUS].defaultMap[0] == '\0');
	// the classic game is not configurable here
	CHECK_EQ(cfg.modes[MODE_CLASSIC].maxPlayers, kMaxPlayers);
	// room sizes stay within the original limit
	CHECK_EQ(cfg.modes[MODE_VERSUS].maxPlayers, kMaxPlayers);
}

TEST(non_fit_text_is_rejected)
{
	CoopConfig cfg;
	CoopConfigDefaults(cfg);
	const char text[] = "[coop]\nl BaseBudget = 5\n";
	CHECK(!ParseCoopModes(text, sizeof(text) - 1, cfg));
	CHECK(cfg.modes[MODE_COOP].baseBudget != 5);
}

TEST(budget_scales_with_players)
{
	CoopConfig cfg;
	CoopConfigDefaults(cfg);
	const char csv[] = "# comment\nplayers,percent\n1,100\n2, 50 # half\n9,10\nx,3\n";
	CHECK(ParseBudget(csv, sizeof(csv) - 1, cfg));
	cfg.modes[MODE_COOP].baseBudget = 1000;
	CHECK_EQ(PlayerBudget(cfg, MODE_COOP, 1), 1000);
	CHECK_EQ(PlayerBudget(cfg, MODE_COOP, 2), 500);
	CHECK_EQ(PlayerBudget(cfg, MODE_COOP, 0), 1000);	// clamped
	CHECK_EQ(PlayerBudget(cfg, MODE_COOP, 3), 450);		// default kept
	CHECK_EQ(PlayerBudget(cfg, MODE_COOP, 50), PlayerBudget(cfg, MODE_COOP, kMaxPlayers));
}

TEST(shipped_files_parse)
{
	CoopConfig cfg;
	CoopConfigDefaults(cfg);
	const std::string fit = ReadRepoFile("data/coop/coop_modes.fit");
	const std::string csv = ReadRepoFile("data/coop/budget.csv");
	CHECK(!fit.empty());
	CHECK(!csv.empty());
	CHECK(ParseCoopModes(fit.data(), fit.size(), cfg));
	CHECK(ParseBudget(csv.data(), csv.size(), cfg));
	CHECK_EQ(cfg.modes[MODE_COOP].minPlayers, 1);
	CHECK(!cfg.modes[MODE_COOP].unlimitedAmmo);
	CHECK_EQ(cfg.modes[MODE_VERSUS].maxPlayers, 2);
	CHECK_EQ(cfg.modes[MODE_VERSUS].minPlayers, 1);	// alone against the AI lance
	CHECK_EQ(cfg.budgetPercent[1], 100);
	CHECK_EQ(cfg.budgetPercent[4], 35);
}
