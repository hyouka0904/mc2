// SPDX-License-Identifier: GPL-3.0-only
// Roguelike mods (code/coop/runmods.h, ROADMAP M6 R5).
#include "mc2test.h"
#include "runmods.h"

#include <cstdio>
#include <string>

using namespace coop;

static std::string ReadSource(const char* rel)
{
	std::string path = std::string(MC2_SOURCE_DIR) + "/" + rel, text;
	if (FILE* f = std::fopen(path.c_str(), "rb")) {
		char buf[4096];
		size_t n;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			text.append(buf, n);
		std::fclose(f);
	}
	return text;
}

static RunModTable Table()
{
	const std::string text = ReadSource("data/coop/mods.csv");
	return ParseRunModsCsv(text.data(), text.size());
}

TEST(table_file)
{
	const RunModTable t = Table();
	CHECK(t.size() >= 11);
	CHECK(t.size() <= (size_t)kMaxRunMods);
	int tiers[MOD_TIER_COUNT] = {};
	for (const RunMod& m : t) {
		tiers[m.tier]++;
		bool gain = false, loss = false;
		for (int s = 0; s < STAT_COUNT; s++) {
			const float v = m.effect.value[s];
			// below 1 is better for damage taken, heat and ammo
			const bool lowGood = s == STAT_DAMAGE_TAKEN || s == STAT_HEAT || s == STAT_AMMO;
			if (v != 1.0f)
				((v < 1.0f) == lowGood ? gain : loss) = true;
		}
		// R5 hit effects: a jam is a drawback, the rest gains
		const HitEffects& h = m.hit;
		gain = gain || h.splash > 0.0f || h.mark > 0.0f || h.burn > 0.0f || h.ion > 0.0f;
		loss = loss || h.selfJam > 0.0f;
		CHECK(gain);
		// green only gains; yellow and red have a drawback
		CHECK_EQ(loss, m.tier != MOD_GREEN);
		CHECK(m.unlockCost > 0 && m.installCost > 0);
	}
	CHECK(tiers[MOD_GREEN] >= 3 && tiers[MOD_YELLOW] >= 3 && tiers[MOD_RED] >= 3);
	CHECK_EQ(t[0].id, std::string("focus"));
}

TEST(weapon_mods)
{
	const RunModTable t = Table();
	int perClass[WEAPON_CLASS_COUNT] = {};
	for (const RunMod& m : t)
		if (m.weaponClass >= 0)
			perClass[m.weaponClass]++;
	for (int c = 0; c < WEAPON_CLASS_COUNT; c++)
		CHECK(perClass[c] >= 2);
	const char csv[] = "a,yellow,1,1,class=autocannon;splash=0.3:60;ammo=1.3\n"
					   "b,red,1,1,class=ppc;ion=2;selfjam=0.1:0.5;heat=2\n"
					   "c,yellow,1,1,splash=0.3:60;ammo=1.3\n"		// effects need a class
					   "d,green,1,1,class=rocket;damage_dealt=1.1\n"	// unknown class
					   "e,yellow,1,1,class=srm;burn=3\n";			// burn needs seconds
	const RunModTable p = ParseRunModsCsv(csv, sizeof(csv) - 1);
	CHECK_EQ(p.size(), (size_t)2);
	CHECK_EQ(p[0].weaponClass, (int)WEAPON_AUTOCANNON);
	CHECK_NEAR(p[0].hit.splash, 0.3f, 1e-6f);
	CHECK_NEAR(p[0].hit.splashRadius, 60.0f, 1e-6f);
	CHECK_NEAR(p[0].effect.value[STAT_AMMO], 1.3f, 1e-6f);
	CHECK_EQ(p[1].weaponClass, (int)WEAPON_PPC);
	CHECK_NEAR(p[1].hit.ion, 2.0f, 1e-6f);
	CHECK_NEAR(p[1].hit.selfJamSeconds, 0.5f, 1e-6f);
	// the name strings: the first 11 and the rest are two ranges
	CHECK_EQ(RunModNameString(0), 60351);
	CHECK_EQ(RunModNameString(10), 60361);
	CHECK_EQ(RunModNameString(11), 60396);
	CHECK_EQ(RunModNameString((int)t.size() - 1), 60396 + (int)t.size() - 12);
	CHECK(RunModNameString((int)t.size() - 1) <= 60411);	// IDS_RUNMOD_26, the last one
}

TEST(parsing)
{
	const char csv[] = "# c\nA, Green ,10,5, accuracy=1.1\nB,purple,1,1,range=1.1\nC,red,1,1,bogus=2\n"
					   "D,yellow,3,2,range=1.2; heat=1.3\nE,red,1,1\n";
	const RunModTable t = ParseRunModsCsv(csv, sizeof(csv) - 1);
	CHECK_EQ(t.size(), (size_t)2);
	CHECK_EQ(t[0].id, std::string("a"));
	CHECK_EQ(t[0].tier, (int)MOD_GREEN);
	CHECK_EQ(t[0].unlockCost, 10);
	CHECK(t[0].effect.value[STAT_ACCURACY] > 1.09f);
	CHECK(t[1].effect.value[STAT_HEAT] > 1.29f);
	CHECK(t[1].effect.value[STAT_DAMAGE_DEALT] == 1.0f);
}

TEST(offers)
{
	const RunModTable t = Table();
	for (int level = 1; level <= 10; level++) {
		int o[3], again[3];
		RunModOffers(t, 0x5eed0001u, level, o);
		RunModOffers(t, 0x5eed0001u, level, again);
		for (int i = 0; i < 3; i++) {
			CHECK(o[i] >= 0 && o[i] < (int)t.size());
			CHECK_EQ(o[i], again[i]);
			if (level < 3)
				CHECK(t[o[i]].tier != MOD_RED);
		}
		CHECK(o[0] != o[1] && o[0] != o[2] && o[1] != o[2]);
	}
	int none[3];
	RunModOffers(RunModTable(), 1, 1, none);
	CHECK_EQ(none[0], -1);
}

TEST(fees)
{
	const RunModTable t = Table();
	RunPlayer p;
	const int money = 100000;
	CHECK(!RunModInstall(p, t, 0, 0, money));		// not unlocked
	CHECK(RunModUnlock(p, t, 0, money));			// 20k
	CHECK(!RunModUnlock(p, t, 0, money));			// once
	CHECK_EQ(p.modSpent, 20000);
	CHECK(RunModInstall(p, t, 0, 0, money));		// 10k
	CHECK(!RunModInstall(p, t, 0, 0, money));		// already on
	CHECK(RunModInstall(p, t, 3, 0, money));		// another 'Mech, 10k
	CHECK_EQ(p.modSpent, 40000);
	CHECK_EQ((int)p.installs[0], 1);
	CHECK(RunModInstall(p, t, 0, -1, money));		// off: nothing back
	CHECK_EQ((int)p.installs[0], 0);
	CHECK_EQ(p.modSpent, 40000);
	CHECK(!RunModUnlock(p, t, 8, money));			// red: 100k, 60k left
	CHECK(!RunModInstall(p, t, kRunSlots, 0, money));
	CHECK_EQ(RunModAvailable(p, money), 60000);
}

TEST(level_end_and_save)
{
	const RunModTable t = Table();
	RunState run;
	RunStart(run, 2, 7);
	RunPlayer* p = RunFindPlayer(run, "a", true, 500000);
	CHECK(RunModUnlock(*p, t, 1, p->money));
	CHECK(RunModInstall(*p, t, 2, 1, p->money));
	const std::string saved = RunSave(run);
	RunState back;
	CHECK(RunLoad(saved.data(), saved.size(), back));
	CHECK_EQ(back.players[0].unlocked, 2u);
	CHECK_EQ(back.players[0].modSpent, 30000);
	CHECK_EQ((int)back.players[0].installs[2], 2);
	RunReport r;
	r.success = true;
	r.numPlayers = 1;
	r.players[0].name = "a";
	r.players[0].left = 1000;
	RunLevelEnded(run, RunRules(), r);
	CHECK_EQ(run.players[0].unlocked, 2u);		// unlocks stay
	CHECK_EQ(run.players[0].modSpent, 0);		// the fees are in what was left
	CHECK_EQ((int)run.players[0].installs[2], 0);	// the 'Mechs were sold
}
