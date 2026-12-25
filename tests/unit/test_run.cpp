// SPDX-License-Identifier: GPL-3.0-only
// Roguelike runs (code/coop/run.h): level maps, money between levels, the
// end of a run, curse choices and run files.
#include "mc2test.h"
#include "run.h"
#include "gen/mapgen.h"

#include <cstdio>
#include <cstring>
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

static RunReport Report(bool success, int left, int value, int damage, int kills, int lost)
{
	RunReport r;
	r.success = success;
	r.numPlayers = 1;
	r.players[0].name = "anna";
	r.players[0].left = left;
	r.players[0].mechValue = value;
	r.players[0].damageValue = damage;
	r.players[0].kills = kills;
	r.players[0].mechsLost = lost;
	return r;
}

TEST(level_maps)
{
	RunRules rules;
	RunState run;
	RunStart(run, 2, 0x1234u);
	const std::string a = RunMapName(run, rules);
	CHECK_EQ(a.size(), (size_t)17);
	CHECK_EQ(a[5], 'x');	// file names are lower case: no case-only letters
	gen::MapSpec spec;
	CHECK(gen::ParseMapName(a.c_str(), spec));
	CHECK(spec.rogue);
	CHECK_EQ(spec.mode, (int)gen::MAP_ASSAULT);
	CHECK_EQ(spec.difficulty, 1);
	CHECK_EQ(gen::MapName(spec), a);
	RunStart(run, 3, 0x1234u);
	CHECK(gen::ParseMapName(RunMapName(run, rules).c_str(), spec));
	CHECK_EQ(spec.mode, (int)gen::MAP_DEFENSE);
	// boss levels are two steps harder; another level, another seed
	CHECK_EQ(RunDifficulty(run, rules, 4), 4);
	CHECK_EQ(RunDifficulty(run, rules, 5), 7);
	CHECK_EQ(RunDifficulty(run, rules, 10), 12);
	CHECK(RunLevelSeed(1, 1) != RunLevelSeed(1, 2));
	CHECK_EQ(RunLevelSeed(7, 3), RunLevelSeed(7, 3));
}

TEST(money_between_levels)
{
	RunRules rules;
	RunState run;
	RunStart(run, 2, 1);
	CHECK(RunFindPlayer(run, "anna", true, 1000000) != nullptr);
	// won level 1: left + 'Mechs at their health + reward
	RunLevelEnded(run, rules, Report(true, 100000, 500000, 100000, 3, 0));
	const int reward = (250000 + 50000) * 120 / 100 + 3 * 8000;
	CHECK_EQ(RunReward(run, rules, 1, 0, 3, true), reward);
	CHECK_EQ(run.players[0].money, 100000 + 500000 + reward);
	CHECK_EQ(run.level, 2);
	CHECK(!run.over);
	CHECK_EQ(run.players[0].kills, 3);
	// a lost 'Mech: no all-alive bonus; the repair curse costs half the damage again
	run.curses[0] = CURSE_REPAIR;
	run.blessings[0] = BLESS_ARMOR;
	run.numCurses = 1;
	RunLevelEnded(run, rules, Report(true, 0, 400000, 200000, 0, 1));
	CHECK_EQ(run.players[0].money, 400000 - 100000 + (250000 + 2 * 50000));
	CHECK_EQ(run.players[0].lost, 1);
	// a failed level ends the run: no reward
	RunLevelEnded(run, rules, Report(false, 50000, 10000, 0, 2, 3));
	CHECK(run.over);
	CHECK(!run.won);
	CHECK_EQ(run.lastLevel, 3);
	CHECK_EQ(run.players[0].money, 60000);
	// nothing changes once over
	RunLevelEnded(run, rules, Report(true, 1, 1, 0, 0, 0));
	CHECK_EQ(run.players[0].money, 60000);
}

TEST(run_won_on_the_last_level)
{
	RunRules rules;
	rules.levels = 2;
	rules.curseFirstLevel = 99;
	RunState run;
	RunStart(run, 3, 5);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));
	CHECK(!run.over);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));
	CHECK(run.over);
	CHECK(run.won);
	CHECK_EQ(run.lastLevel, 2);
}

TEST(curse_choices)
{
	RunRules rules;
	RunState run;
	RunStart(run, 2, 99);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));	// -> level 2
	CHECK(!run.choosing);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));	// -> level 3: a choice
	CHECK(run.choosing);
	for (int i = 0; i < 3; i++) {
		CHECK(run.offerCurse[i] < CURSE_COUNT);
		CHECK(run.offerBless[i] < BLESS_COUNT);
		for (int j = 0; j < i; j++)
			CHECK(run.offerCurse[i] != run.offerCurse[j] || run.offerBless[i] != run.offerBless[j]);
	}
	const int curse = run.offerCurse[1], bless = run.offerBless[1];
	CHECK(!RunPick(run, 3));
	CHECK(RunPick(run, 1));
	CHECK(!RunPick(run, 0));	// only once
	CHECK_EQ(run.numCurses, 1);
	CHECK_EQ(RunCurseCount(run, curse), 1);
	CHECK_EQ(RunBlessingCount(run, bless), 1);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));	// -> 4: none
	CHECK(!run.choosing);
	RunLevelEnded(run, rules, Report(true, 0, 0, 0, 0, 0));	// -> 5
	CHECK(run.choosing);
	// the elite blessing makes the levels harder
	run.numCurses = 1;
	run.blessings[0] = BLESS_ELITE;
	CHECK_EQ(RunDifficulty(run, rules, 4), 5);
}

TEST(run_files)
{
	RunRules rules;
	RunState run, back;
	RunStart(run, 3, 0xdeadbeefu);
	RunFindPlayer(run, "anna", true, 900000);
	RunFindPlayer(run, "bo b", true, 800000);
	run.level = 6;
	run.numCurses = 2;
	run.curses[0] = CURSE_HEAT;
	run.blessings[0] = BLESS_RANGE;
	run.curses[1] = CURSE_DAMAGED;
	run.blessings[1] = BLESS_ELITE;
	run.choosing = true;
	run.offerCurse[2] = CURSE_TONNAGE;
	run.offerBless[2] = BLESS_DAMAGE;
	const std::string text = RunSave(run);
	CHECK(RunLoad(text.data(), text.size(), back));
	CHECK_EQ(RunSave(back), text);
	CHECK_EQ(back.seed, 0xdeadbeefu);
	CHECK_EQ(back.numPlayers, 2);
	CHECK_EQ(std::string(back.players[1].name), std::string("bo b"));
	CHECK_EQ(back.players[1].money, 800000);
	CHECK_EQ(RunMapName(back, rules), RunMapName(run, rules));
	CHECK(!RunLoad("not a run", 9, back));
}

TEST(rules_file)
{
	const std::string text = ReadSource("data/coop/rogue.fit");
	RunRules rules;
	CHECK(ParseRunRules(text.data(), text.size(), rules));
	const RunRules defaults;
	CHECK_EQ(rules.levels, defaults.levels);
	CHECK_EQ(rules.rewardBase, defaults.rewardBase);
	const char custom[] = "FITini\n[Run]\nl Levels = 4\nl RewardKill = 1\n[Other]\nl Levels = 9\nFITend\n";
	RunRules r;
	CHECK(ParseRunRules(custom, sizeof(custom) - 1, r));
	CHECK_EQ(r.levels, 4);
	CHECK_EQ(r.rewardKill, 1);
}

TEST(player_shops)
{
	// R3: each player has their own shop; a reroll makes a new one; the first
	// player's first shop is the level's own
	RunRules rules;
	CHECK_EQ(RunShopSalt(0, 0), 0);
	CHECK(RunShopSalt(1, 0) != RunShopSalt(0, 1));
	CHECK_EQ(RunShopSeed(0x1234u, 0), 0x1234u);
	CHECK(RunShopSeed(0x1234u, 1) != 0x1234u);
	CHECK_EQ(RunRerollCost(rules, 0), rules.rerollBase);
	CHECK_EQ(RunRerollCost(rules, 1), rules.rerollBase * rules.rerollGrowth / 100);
	CHECK(RunRerollCost(rules, 3) > RunRerollCost(rules, 2));
	gen::MapSpec spec;
	CHECK(gen::ParseMapName("gen1_x00000077_04", spec));
	CHECK(gen::ShopMechs(spec, 0) == gen::ShopMechs(spec));
	int differ = 0;
	for (int salt = 1; salt < 40; salt++)
		differ += gen::ShopMechs(spec, salt) != gen::ShopMechs(spec, 0);
	CHECK(differ > 30);
	CHECK_EQ(gen::ShopName("gen1_x00000077_04", 0), std::string("gen1_x00000077_04shop"));
	CHECK_EQ(gen::ShopName("gen1_x00000077_04", 0x1f), std::string("gen1_x00000077_04shop1f"));

	RunState run, back;
	RunStart(run, 2, 0xabcdu);
	RunFindPlayer(run, "anna", true, 900000);
	RunFindPlayer(run, "bob", true, 900000);
	CHECK_EQ(RunPlayerIndex(run, "bob"), 1);
	CHECK_EQ(RunPlayerIndex(run, "carl"), -1);
	run.players[1].rerolls = 3;
	const std::string text = RunSave(run);
	CHECK(RunLoad(text.data(), text.size(), back));
	CHECK_EQ(back.players[1].rerolls, 3);
	// a new level, new shops
	RunReport r = Report(true, 100, 0, 0, 0, 0);
	run.players[0].rerolls = 2;
	RunLevelEnded(run, rules, r);
	CHECK_EQ(run.players[0].rerolls, 0);
	CHECK_EQ(run.players[1].rerolls, 0);
}
