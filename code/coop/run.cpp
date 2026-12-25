// SPDX-License-Identifier: GPL-3.0-only
// Roguelike runs (ROADMAP M6), see run.h.
#include "run.h"

#include "fittext.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace coop {

namespace {

// A small, fixed hash (the same on every platform): offers and level seeds.
uint32_t Mix(uint32_t a, uint32_t b)
{
	uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2));
	h ^= h >> 16;
	h *= 0x85ebca6bu;
	h ^= h >> 13;
	h *= 0xc2b2ae35u;
	h ^= h >> 16;
	return h;
}

void Copy(char* out, size_t size, const char* text)
{
	snprintf(out, size, "%s", text ? text : "");
}

bool ChoiceDue(const RunState& run, const RunRules& rules)
{
	return run.level >= rules.curseFirstLevel && rules.curseEvery > 0 &&
		   (run.level - rules.curseFirstLevel) % rules.curseEvery == 0 && run.numCurses < kRunMaxPicks;
}

void MakeOffers(RunState& run)
{
	// three different pairs; a curse or blessing may come again (they stack)
	for (int i = 0; i < 3; i++) {
		const uint32_t h = Mix(run.seed ^ 0xc0ffeeu, (uint32_t)(run.level * 8 + i));
		run.offerCurse[i] = (uint8_t)(h % CURSE_COUNT);
		run.offerBless[i] = (uint8_t)((h / CURSE_COUNT) % BLESS_COUNT);
		for (int j = 0; j < i; j++)
			if (run.offerCurse[j] == run.offerCurse[i] && run.offerBless[j] == run.offerBless[i])
				run.offerBless[i] = (uint8_t)((run.offerBless[i] + 1) % BLESS_COUNT);
	}
	run.choosing = true;
}

} // namespace

void RunStart(RunState& run, int mode, uint32_t seed)
{
	run = RunState();
	run.mode = mode;
	run.seed = seed;
}

uint32_t RunLevelSeed(uint32_t seed, int level)
{
	return Mix(seed, (uint32_t)level);
}

int RunDifficulty(const RunState& run, const RunRules& rules, int level)
{
	int d = level;
	if (rules.bossEvery > 0 && level % rules.bossEvery == 0)
		d += 2;
	d += RunBlessingCount(run, BLESS_ELITE);
	return d < 1 ? 1 : d > 99 ? 99 : d;
}

std::string RunMapName(const RunState& run, const RunRules& rules)
{
	char buf[32];
	// code/coop/coopconfig.h: MODE_ROGUE_ASSAULT 2, MODE_ROGUE_DEFENSE 3
	snprintf(buf, sizeof(buf), "gen1_%c%08x_%02d", run.mode == 3 ? 'z' : 'x', RunLevelSeed(run.seed, run.level),
			 RunDifficulty(run, rules, run.level));
	return buf;
}

RunPlayer* RunFindPlayer(RunState& run, const char* name, bool add, int startMoney)
{
	if (!name || !name[0])
		return nullptr;
	for (int i = 0; i < run.numPlayers; i++)
		if (!strncmp(run.players[i].name, name, sizeof(run.players[i].name) - 1))
			return &run.players[i];
	if (!add || run.numPlayers >= kRunPlayers)
		return nullptr;
	RunPlayer& p = run.players[run.numPlayers++];
	p = RunPlayer();
	Copy(p.name, sizeof(p.name), name);
	p.money = startMoney;
	return &p;
}

int RunCurseCount(const RunState& run, int curse)
{
	int n = 0;
	for (int i = 0; i < run.numCurses; i++)
		n += run.curses[i] == curse;
	return n;
}

int RunBlessingCount(const RunState& run, int blessing)
{
	int n = 0;
	for (int i = 0; i < run.numCurses; i++)
		n += run.blessings[i] == blessing;
	return n;
}

int RunReward(const RunState& run, const RunRules& rules, int level, int optionalDone, int kills, bool allAlive)
{
	int64_t r = (int64_t)rules.rewardBase + (int64_t)rules.rewardPerLevel * level +
				(int64_t)rules.rewardOptional * optionalDone;
	if (allAlive)
		r += r * rules.allAlivePercent / 100;
	r += (int64_t)rules.rewardKill * kills;
	for (int i = 0; i < RunCurseCount(run, CURSE_INCOME); i++)
		r = r * 85 / 100;
	return (int)r;
}

void RunLevelEnded(RunState& run, const RunRules& rules, const RunReport& report)
{
	if (run.mode == 0 || run.over)
		return;
	const int repairCurses = RunCurseCount(run, CURSE_REPAIR);
	for (int i = 0; i < report.numPlayers; i++) {
		const RunPlayerReport& r = report.players[i];
		RunPlayer* p = RunFindPlayer(run, r.name, true, 0);
		if (!p)
			continue;
		// damaged 'Mechs come back at their health; a repair curse makes the
		// damage cost half as much again
		int64_t value = r.mechValue;
		for (int c = 0; c < repairCurses; c++)
			value -= (int64_t)r.damageValue / 2;
		if (value < 0)
			value = 0;
		int64_t money = (int64_t)r.left + value;
		if (report.success)
			money += RunReward(run, rules, run.level, report.optionalDone, r.kills, r.mechsLost == 0);
		p->money = (int)(money > 0x7fffffff ? 0x7fffffff : money);
		p->kills += r.kills;
		p->lost += r.mechsLost;
	}
	// R5: the 'Mechs were sold, their mods with them; the fees are in `left`.
	// R3: a new level, new shops
	for (int i = 0; i < run.numPlayers; i++) {
		run.players[i].modSpent = 0;
		run.players[i].rerolls = 0;
		memset(run.players[i].installs, 0, sizeof(run.players[i].installs));
	}
	run.choosing = false;
	if (!report.success || run.level >= rules.levels) {
		run.over = true;
		run.won = report.success;
		run.lastLevel = run.level;
		return;
	}
	run.level++;
	if (ChoiceDue(run, rules))
		MakeOffers(run);
}

bool RunPick(RunState& run, int offer)
{
	if (!run.choosing || offer < 0 || offer > 2 || run.numCurses >= kRunMaxPicks)
		return false;
	run.curses[run.numCurses] = run.offerCurse[offer];
	run.blessings[run.numCurses] = run.offerBless[offer];
	run.numCurses++;
	run.choosing = false;
	return true;
}

std::string RunSave(const RunState& run)
{
	std::string s = "FITini\n\n// A roguelike run (code/coop/run.h); the host carries it on from here.\n\n[Run]\n";
	char line[256];
	auto add = [&](const char* fmt, auto v) {
		snprintf(line, sizeof(line), fmt, v);
		s += line;
	};
	add("l Mode = %d\n", run.mode);
	add("ul Seed = %u\n", (unsigned)run.seed);
	add("l Level = %d\n", run.level);
	add("l Over = %d\n", run.over ? 1 : 0);
	add("l Won = %d\n", run.won ? 1 : 0);
	add("l LastLevel = %d\n", run.lastLevel);
	add("l Choosing = %d\n", run.choosing ? 1 : 0);
	for (int i = 0; i < 3; i++) {
		snprintf(line, sizeof(line), "l Offer%d = %d\n", i, run.offerCurse[i] * 256 + run.offerBless[i]);
		s += line;
	}
	add("l Picks = %d\n", run.numCurses);
	for (int i = 0; i < run.numCurses; i++) {
		snprintf(line, sizeof(line), "l Pick%d = %d\n", i, run.curses[i] * 256 + run.blessings[i]);
		s += line;
	}
	for (int i = 0; i < run.numPlayers; i++) {
		const RunPlayer& p = run.players[i];
		snprintf(line, sizeof(line), "\n[Player%d]\nst Name = \"%s\"\nl Money = %d\nl Kills = %d\nl Lost = %d\nul Unlocked = %u\nl ModSpent = %d\n", i,
				 p.name, p.money, p.kills, p.lost, (unsigned)p.unlocked, p.modSpent);
		s += line;
		if (p.rerolls) {
			snprintf(line, sizeof(line), "l Rerolls = %d\n", p.rerolls);
			s += line;
		}
		for (int k = 0; k < kRunSlots; k++)
			if (p.installs[k]) {
				snprintf(line, sizeof(line), "l Install%d = %d\n", k, p.installs[k]);
				s += line;
			}
	}
	s += "\nFITend\n";
	return s;
}

bool RunLoad(const char* text, size_t len, RunState& run)
{
	if (!text || len < 6 || strncmp(text, "FITini", 6) != 0)
		return false;
	RunState r;
	std::string block;
	RunPlayer* player = nullptr;
	ForEachLine(text, len, [&](const std::string& line) {
		const std::string b = BlockName(line);
		if (!b.empty()) {
			block = b;
			player = nullptr;
			if (block.compare(0, 6, "Player") == 0 && r.numPlayers < kRunPlayers)
				player = &r.players[r.numPlayers++];
			return;
		}
		std::string key, value;
		if (!KeyValue(line, key, value))
			return;
		const long v = strtol(value.c_str(), nullptr, 10);
		if (player) {
			if (key == "Name")
				Copy(player->name, sizeof(player->name), value.c_str());
			else if (key == "Money")
				player->money = (int)v;
			else if (key == "Kills")
				player->kills = (int)v;
			else if (key == "Lost")
				player->lost = (int)v;
			else if (key == "Unlocked")
				player->unlocked = (uint32_t)strtoul(value.c_str(), nullptr, 10);
			else if (key == "ModSpent")
				player->modSpent = (int)v;
			else if (key == "Rerolls")
				player->rerolls = (uint8_t)(v < 0 ? 0 : (v > kRunMaxRerolls ? kRunMaxRerolls : v));
			else if (key.compare(0, 7, "Install") == 0) {
				const int k = atoi(key.c_str() + 7);
				if (k >= 0 && k < kRunSlots && v >= 0 && v <= 255)
					player->installs[k] = (uint8_t)v;
			}
			return;
		}
		if (block != "Run")
			return;
		if (key == "Mode")
			r.mode = (int)v;
		else if (key == "Seed")
			r.seed = (uint32_t)strtoul(value.c_str(), nullptr, 10);
		else if (key == "Level")
			r.level = (int)v < 1 ? 1 : (int)v;
		else if (key == "Over")
			r.over = v != 0;
		else if (key == "Won")
			r.won = v != 0;
		else if (key == "LastLevel")
			r.lastLevel = (int)v;
		else if (key == "Choosing")
			r.choosing = v != 0;
		else if (key.size() == 6 && key.compare(0, 5, "Offer") == 0 && key[5] >= '0' && key[5] <= '2') {
			r.offerCurse[key[5] - '0'] = (uint8_t)((v / 256) % CURSE_COUNT);
			r.offerBless[key[5] - '0'] = (uint8_t)((v % 256) % BLESS_COUNT);
		}
		else if (key == "Picks")
			r.numCurses = v < 0 ? 0 : v > kRunMaxPicks ? kRunMaxPicks : (int)v;
		else if (key.compare(0, 4, "Pick") == 0 && key.size() > 4) {
			const int i = atoi(key.c_str() + 4);
			if (i >= 0 && i < kRunMaxPicks) {
				r.curses[i] = (uint8_t)((v / 256) % CURSE_COUNT);
				r.blessings[i] = (uint8_t)((v % 256) % BLESS_COUNT);
			}
		}
	});
	if (r.mode == 0)
		return false;
	run = r;
	return true;
}

bool ParseRunRules(const char* text, size_t len, RunRules& rules)
{
	if (!text || len < 6 || strncmp(text, "FITini", 6) != 0)
		return false;
	std::string block;
	ForEachLine(text, len, [&](const std::string& line) {
		const std::string b = BlockName(line);
		if (!b.empty()) {
			block = b;
			return;
		}
		std::string key, value;
		if (block != "Run" || !KeyValue(line, key, value))
			return;
		const int v = atoi(value.c_str());
		struct { const char* name; int* field; } fields[] = {
			{"Levels", &rules.levels}, {"BossEvery", &rules.bossEvery}, {"RewardBase", &rules.rewardBase},
			{"RewardPerLevel", &rules.rewardPerLevel}, {"RewardOptional", &rules.rewardOptional},
			{"RewardKill", &rules.rewardKill}, {"AllAlivePercent", &rules.allAlivePercent},
			{"CurseFirstLevel", &rules.curseFirstLevel}, {"CurseEvery", &rules.curseEvery},
			{"RerollBase", &rules.rerollBase}, {"RerollGrowth", &rules.rerollGrowth}, {"RerollMax", &rules.rerollMax},
		};
		for (auto& f : fields)
			if (key == f.name)
				*f.field = v;
	});
	if (rules.levels < 1)
		rules.levels = 1;
	if (rules.rerollMax > kRunMaxRerolls)
		rules.rerollMax = kRunMaxRerolls;
	return true;
}

int RunShopSalt(int playerIndex, int rerolls)
{
	if (playerIndex < 0)
		playerIndex = 0;
	return ((playerIndex & 7) << 4) | (rerolls & 15);
}

uint32_t RunShopSeed(uint32_t seed, int salt)
{
	return salt == 0 ? seed : Mix(seed ^ 0x5a17u, (uint32_t)salt);
}

int RunRerollCost(const RunRules& rules, int rerolls)
{
	int64_t cost = rules.rerollBase;
	for (int i = 0; i < rerolls && cost < 100000000; i++)
		cost = cost * rules.rerollGrowth / 100;
	return (int)cost;
}

int RunPlayerIndex(const RunState& run, const char* name)
{
	for (int i = 0; name && i < run.numPlayers; i++)
		if (strcmp(run.players[i].name, name) == 0)
			return i;
	return -1;
}

} // namespace coop
