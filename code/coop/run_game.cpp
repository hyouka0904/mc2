// SPDX-License-Identifier: GPL-3.0-only
// See run_game.h.
#include "run_game.h"

#include "coopconfig.h"
#include "coopmission.h"
#include "modifiers.h"
#include "synergy.h"
#include "runmods.h"
#include "gamerules.h"
#include "gen/mapgen.h"
#include "mclib.h"
#include "gameobj.h"
#include "mover.h"
#include "mech.h"
#include "multplyr.h"
#include "objmgr.h"
#include "gameos.hpp"
#include "gos_env.h"
#include "paths.h"
#include "../../res/resource.h"

#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <vector>

namespace coop {

bool IsRogueMode(int mode)
{
	return mode == MODE_ROGUE_ASSAULT || mode == MODE_ROGUE_DEFENSE;
}

bool IsTeamMode(int mode)
{
	return mode == MODE_COOP || IsRogueMode(mode);
}

long ModeHeading(int mode, long missionType)
{
	switch (mode) {
	case MODE_COOP: return IDS_MP_LM_COOP;
	case MODE_ROGUE_ASSAULT: return IDS_MP_LM_ROGUE_ASSAULT;
	case MODE_ROGUE_DEFENSE: return IDS_MP_LM_ROGUE_DEFENSE;
	case MODE_VERSUS: return IDS_MP_LM_VERSUS;
	default: return IDS_MP_LM_TYPE0 + missionType;
	}
}

bool IsModeHeading(long id)
{
	return id == IDS_MP_LM_COOP || id == IDS_MP_LM_ROGUE_ASSAULT || id == IDS_MP_LM_ROGUE_DEFENSE || id == IDS_MP_LM_VERSUS
		|| (id >= IDS_MP_LM_TYPE0 && id <= IDS_MP_LM_TYPE0 + 9);
}

const RunRules& Rules()
{
	static RunRules rules;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		std::vector<char> text;
		if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "rogue.fit", text) &&
			!ParseRunRules(text.data(), text.size(), rules))
			fprintf(stderr, "[run] data/coop/rogue.fit is not a FIT file: using built-in values\n");
	}
	return rules;
}

namespace {

RunState g_runs[MODE_COUNT];
bool g_loaded[MODE_COUNT] = {};
RunState g_view;
bool g_haveView = false;

std::filesystem::path RunFile(int mode)
{
	char dir[1024];
	if (!gos_GetUserDataDirectory(dir, sizeof(dir)))
		return {};
	return std::filesystem::u8path(dir) / (std::string(ModeName((GameMode)mode)) + ".run");
}

void Save(int mode)
{
	const std::filesystem::path path = RunFile(mode);
	if (path.empty())
		return;
	const std::filesystem::path temp = path.string() + ".new";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		out << RunSave(g_runs[mode]);
		if (!out)
			return;
	}
	std::error_code ec;
	std::filesystem::rename(temp, path, ec);
	if (ec)
		fprintf(stderr, "[run] cannot save %s\n", path.string().c_str());
}

uint32_t NewSeed()
{
	if (const char* env = gos_Env(GosEnv::RUN_SEED))
		if (env[0])
			return (uint32_t)strtoul(env, nullptr, 16);
	uint32_t seed = 0;
	while (!seed)
		seed = (uint32_t)SDL_rand_bits() ^ (uint32_t)SDL_GetTicksNS();
	return seed;
}

void Begin(int mode, RunState& run)
{
	const RunState last = run;
	RunStart(run, mode, NewSeed());
	// the summary of the run that ended stays until the next one ends
	if (last.over) {
		run.won = last.won;
		run.lastLevel = last.lastLevel;
	}
	printf("[run] %s: new run, seed %08x, %d levels\n", ModeName((GameMode)mode), run.seed, Rules().levels);
	fflush(stdout);
}

} // namespace

const RunModTable& RunMods()
{
	static RunModTable table;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		std::vector<char> text;
		if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "mods.csv", text))
			table = ParseRunModsCsv(text.data(), text.size());
	}
	return table;
}

const RunMod* RunModAt(int mod)
{
	return mod >= 0 && mod < (int)RunMods().size() ? &RunMods()[mod] : nullptr;
}

int RunModCount()
{
	return (int)RunMods().size();
}

// R5 / R3: a player's mod shop follows the run's seed, the level and the player's shop salt
void RunPlayerModOffers(const RunState& run, int playerIndex, int out[3])
{
	out[0] = out[1] = out[2] = -1;
	if (playerIndex < 0 || playerIndex >= run.numPlayers)
		return;
	const int salt = RunShopSalt(playerIndex, run.players[playerIndex].rerolls);
	RunModOffers(RunMods(), RunShopSeed(run.seed, salt), run.level, out);
}

std::string RunPlayerShop(const RunState& run, const char* mapName, const char* playerName)
{
	const int i = RunPlayerIndex(run, playerName);
	if (i < 0 || !mapName || !mapName[0])
		return "";
	return gen::ShopName(mapName, RunShopSalt(i, run.players[i].rerolls));
}

bool RunHostReroll(int mode, const char* name, int spare)
{
	if (!IsRogueMode(mode) || !name || !name[0])
		return false;
	RunState& run = HostRun(mode);
	RunPlayer* p = RunFindPlayer(run, name, false, 0);
	if (!p || run.over)
		return false;
	const int cost = RunRerollCost(Rules(), p->rerolls);
	int available = RunModAvailable(*p, p->money);
	if (spare >= 0 && spare < available)
		available = spare;
	if (p->rerolls >= Rules().rerollMax || p->rerolls >= kRunMaxRerolls || cost > available) {
		printf("[run] %s's reroll refused (%d rerolls, costs %d, %d C-Bills to spend)\n", p->name, p->rerolls, cost,
			   available);
		fflush(stdout);
		return false;
	}
	p->modSpent += cost;
	p->rerolls++;
	printf("[run] %s rerolls the shop for %d C-Bills (reroll %d, %s)\n", p->name, cost, p->rerolls,
		   RunPlayerShop(run, RunRoomMap(mode), p->name).c_str());
	fflush(stdout);
	Save(mode);
	return true;
}

RunState& HostRun(int mode)
{
	if (mode < 0 || mode >= MODE_COUNT)
		mode = MODE_ROGUE_ASSAULT;
	RunState& run = g_runs[mode];
	if (g_loaded[mode])
		return run;
	g_loaded[mode] = true;
	std::ifstream in(RunFile(mode), std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	const std::string s = text.str();
	if (!s.empty() && RunLoad(s.data(), s.size(), run) && run.mode == mode && !run.over) {
		printf("[run] %s: carrying on, seed %08x, level %d of %d\n", ModeName((GameMode)mode), run.seed, run.level,
			   Rules().levels);
		fflush(stdout);
	}
	else {
		const bool ended = !s.empty() && run.mode == mode && run.over;
		if (!ended)
			run = RunState();
		Begin(mode, run);
		Save(mode);
	}
	return run;
}

const char* RunRoomMap(int mode)
{
	static std::string name;
	if (!IsRogueMode(mode))
		return "";
	name = RunMapName(HostRun(mode), Rules());
	return name.c_str();
}

int RunPlayerMoney(int mode, const char* name, int startMoney)
{
	if (!IsRogueMode(mode) || !name || !name[0])
		return startMoney;
	RunState& run = HostRun(mode);
	const int before = run.numPlayers;
	RunPlayer* p = RunFindPlayer(run, name, true, startMoney);
	if (!p)
		return startMoney;
	if (run.level == 1)
		p->money = startMoney;	// nothing earned yet: the room's budget (it shrinks as players join)
	static std::set<std::string> told;	// once per player, level and sum
	const std::string key = std::to_string(run.level) + "/" + p->name + "/" + std::to_string(p->money);
	if (told.insert(key).second) {
		printf("[run] %s %s %d C-Bills\n", p->name, run.numPlayers != before ? "joins the run with" : "brings", p->money);
		fflush(stdout);
	}
	return RunModAvailable(*p, p->money);	// R5: less the mod fees paid this level
}

// R5 ------------------------------------------------------------------------

// host only: the variant each install went on, to drop it when the slot
// holds another 'Mech later (name -> slot -> variant)
static std::map<std::string, std::string> g_installVariant[kRunSlots];

bool RunHostMod(int mode, const char* name, int action, int slot, int mod, const char* variant, int spare)
{
	if (!IsRogueMode(mode) || !name || !name[0])
		return false;
	RunState& run = HostRun(mode);
	RunPlayer* p = RunFindPlayer(run, name, false, 0);
	if (!p || run.over)
		return false;
	const RunModTable& mods = RunMods();
	// what the fee may take: the C-Bills not yet paid out, and not what the drop already spent
	int money = p->money;
	if (spare >= 0 && RunModAvailable(*p, money) > spare)
		money = p->modSpent + spare;
	bool done = false;
	if (action == 0) {
		bool offered = false;
		int offers[3];
		RunPlayerModOffers(run, (int)(p - run.players), offers);
		for (int i = 0; i < 3; i++)
			offered |= offers[i] == mod && mod >= 0;
		done = offered && RunModUnlock(*p, mods, mod, money);
		if (done)
			printf("[run] %s unlocks mod %s (%d C-Bills paid this level)\n", p->name, mods[mod].id.c_str(), p->modSpent);
	}
	else if (slot >= 0 && slot < kRunSlots && variant) {
		done = RunModInstall(*p, mods, slot, mod, money);
		if (done) {
			g_installVariant[slot][p->name] = variant;
			printf("[run] %s fits mod %s on %s (slot %d, %d C-Bills paid this level)\n", p->name,
				   mod >= 0 ? mods[mod].id.c_str() : "none", variant, slot, p->modSpent);
		}
	}
	if (!done)
		printf("[run] %s's mod request refused (action %d, slot %d, mod %d, %d C-Bills to spend)\n", p->name, action,
			   slot, mod, RunModAvailable(*p, money));
	fflush(stdout);
	if (done)
		Save(mode);
	return done;
}

void RunHostCheckInstalls(int mode, const char* name, const char* const* variants, int count)
{
	if (!IsRogueMode(mode) || !name)
		return;
	RunState& run = HostRun(mode);
	RunPlayer* p = RunFindPlayer(run, name, false, 0);
	if (!p)
		return;
	for (int s = 0; s < kRunSlots; s++) {
		if (!p->installs[s])
			continue;
		auto it = g_installVariant[s].find(p->name);
		// after a restart the host does not know: the 'Mech there keeps it
		if (it == g_installVariant[s].end()) {
			if (s < count)
				g_installVariant[s][p->name] = variants[s];
			else
				p->installs[s] = 0;
			continue;
		}
		if (s >= count || it->second != variants[s]) {
			printf("[run] %s's mod on slot %d is gone with its 'Mech\n", p->name, s);
			fflush(stdout);
			p->installs[s] = 0;
		}
	}
}

// The mod a new unit of this player gets: the install whose variant it is
// (each install goes on one unit).
static int TakeInstall(const char* player, const char* variant, std::set<int>& used)
{
	if (!MPlayer || !player || !variant)
		return -1;
	const RunState& run = HostRun(MPlayer->missionSettings.gameMode);
	const RunPlayer* p = nullptr;
	for (int i = 0; i < run.numPlayers; i++)
		if (strcmp(run.players[i].name, player) == 0)
			p = &run.players[i];
	if (!p)
		return -1;
	for (int s = 0; s < kRunSlots; s++) {
		if (!p->installs[s] || used.count(s))
			continue;
		auto it = g_installVariant[s].find(p->name);
		if (it == g_installVariant[s].end() || it->second != variant)
			continue;
		used.insert(s);
		return p->installs[s] - 1;
	}
	return -1;
}

void RunHostLevelEnded(int mode, const RunReport& report)
{
	if (!IsRogueMode(mode))
		return;
	RunState& run = HostRun(mode);
	const int level = run.level;
	RunLevelEnded(run, Rules(), report);
	printf("[run] level %d %s", level, report.success ? "won" : "lost");
	for (int i = 0; i < run.numPlayers; i++)
		printf(", %s %d", run.players[i].name, run.players[i].money);
	printf("\n");
	if (run.over)
		printf("[run] run %s on level %d\n", run.won ? "won" : "over", run.lastLevel);
	else
		printf("[run] next: level %d, map %s%s\n", run.level, RunMapName(run, Rules()).c_str(),
			   run.choosing ? ", curse choice due" : "");
	fflush(stdout);
	if (run.over)
		Begin(mode, run);
	Save(mode);
}

bool RunHostPick(int mode, int offer)
{
	if (!IsRogueMode(mode))
		return false;
	RunState& run = HostRun(mode);
	if (!RunPick(run, offer))
		return false;
	printf("[run] picked curse %d, enemy blessing %d (%d curses)\n", run.curses[run.numCurses - 1],
		   run.blessings[run.numCurses - 1], run.numCurses);
	fflush(stdout);
	Save(mode);
	return true;
}

int RunDropTonnage(int mode, int tonnage)
{
	if (!IsRogueMode(mode))
		return tonnage;
	const int t = tonnage - 10 * RunCurseCount(HostRun(mode), CURSE_TONNAGE);
	return t < 30 ? 30 : t;
}

static std::set<uint32_t> g_cursed;	// the units that have their multipliers

static bool g_synergyDone[MAX_MC_PLAYERS];
static std::set<int> g_installUsed[MAX_MC_PLAYERS];
static Modifiers g_synergy[MAX_MC_PLAYERS];

void RunMissionReset()
{
	g_cursed.clear();
	for (bool& d : g_synergyDone)
		d = false;
	for (std::set<int>& u : g_installUsed)
		u.clear();
}

static const SynergyTable& Synergies()
{
	static SynergyTable table;
	static bool loaded = false;
	if (!loaded) {
		loaded = true;
		std::vector<char> text;
		if (ReadGameFile("data" PATH_SEPARATOR "coop" PATH_SEPARATOR "synergy.csv", text))
			table = ParseSynergyCsv(text.data(), text.size());
	}
	return table;
}

unsigned RunSynergyTags(const char* chassis)
{
	return chassis ? SynergyTagsOf(Synergies(), chassis) : 0;
}

// R4: one player's bonus from the tags of their own 'Mechs in the mission.
static const Modifiers& PlayerSynergy(long cid)
{
	if (g_synergyDone[cid])
		return g_synergy[cid];
	g_synergyDone[cid] = true;
	int counts[TAG_COUNT] = {};
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || !mover->getExists() || mover->getCommanderId() != cid || mover->getObjectClass() != BATTLEMECH)
			continue;
		const unsigned tags = SynergyTagsOf(Synergies(), mover->getName());
		for (int t = 0; t < TAG_COUNT; t++)
			counts[t] += (tags >> t) & 1;
	}
	g_synergy[cid] = SynergyBonus(counts);
	char text[256];
	int n = snprintf(text, sizeof(text), "[run] synergy of commander %ld:", cid);
	for (int t = 0; t < TAG_COUNT && n > 0 && n < (int)sizeof(text); t++)
		if (SynergyStep(counts[t]))
			n += snprintf(text + n, sizeof(text) - n, " %s %d", SynergyTagName((SynergyTag)t), counts[t]);
	printf("%s\n", text);
	fflush(stdout);
	return g_synergy[cid];
}

// Test aid (run_coop_bot_test.py): MC2_RUN_TEST_HIT gives every player
// 'Mech hit effects for the class of its first weapon, so the effects are
// seen whatever the shop sold.
static void TestHitEffects(MoverPtr mover, uint32_t id)
{
	const char* env = gos_Env(GosEnv::RUN_TEST_HIT);
	if (!env || mover->numWeapons <= 0)
		return;
	for (long w = mover->numOther; w < mover->numOther + mover->numWeapons; w++) {
		const int cls = WeaponClassOf(mover->inventory[w].masterID);
		if (cls < 0)
			continue;
		const std::string line = std::string("test,yellow,1,1,class=") + WeaponClassName(cls) + ";" + env;
		const RunModTable t = ParseRunModsCsv(line.c_str(), line.size());
		if (t.empty())
			return;
		SetClassMod(id, cls, t[0].effect, t[0].hit);
		printf("[run] test hit effects on %s weapons of unit %u\n", WeaponClassName(cls), id);
		fflush(stdout);
		return;
	}
}

void RunMissionUpdate()
{
	if (!MPlayer || !MPlayer->isServer() || !ObjectManager || !IsRogueMode(MPlayer->missionSettings.gameMode))
		return;
	const RunState* run = RunView(MPlayer->missionSettings.gameMode);
	if (!run)
		return;
	auto times = [](float f, int n) {
		float v = 1.0f;
		for (int i = 0; i < n; i++)
			v *= f;
		return v;
	};
	// the players' units
	const float accuracy = times(0.92f, RunCurseCount(*run, CURSE_ACCURACY));
	const float heat = times(1.15f, RunCurseCount(*run, CURSE_HEAT));
	const float taken = times(1.10f, RunCurseCount(*run, CURSE_DAMAGED));
	// the enemy force
	const float armor = times(0.87f, RunBlessingCount(*run, BLESS_ARMOR));
	const float aim = times(1.08f, RunBlessingCount(*run, BLESS_ACCURACY));
	const float damage = times(1.10f, RunBlessingCount(*run, BLESS_DAMAGE));
	const float range = times(1.15f, RunBlessingCount(*run, BLESS_RANGE));
	long players = 0, enemies = 0;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || !mover->getExists() || g_cursed.count(mover->getWatchID()))
			continue;
		const long cid = mover->getCommanderId();
		const uint32_t id = mover->getWatchID();
		if (cid >= 0 && cid < MAX_MC_PLAYERS && MPlayer->playerInfo[cid].commanderID > -1) {
			Modifiers m = PlayerSynergy(cid);
			m.value[STAT_ACCURACY] *= accuracy;
			m.value[STAT_HEAT] *= heat;
			m.value[STAT_DAMAGE_TAKEN] *= taken;
			// R5: the mod fitted to this 'Mech
			if (mover->getObjectClass() == BATTLEMECH) {
				char name[32];
				MPlayer->runPlayerName(cid, name, sizeof(name));
				const int mod = TakeInstall(name, ((BattleMech*)mover)->variantName, g_installUsed[cid]);
				if (mod >= 0 && mod < (int)RunMods().size()) {
					const RunMod& rm = RunMods()[mod];
					if (rm.weaponClass >= 0) {
						// a weapon mod: its class's weapons only; armour stays the 'Mech's
						Modifiers cls = rm.effect;
						m.value[STAT_DAMAGE_TAKEN] *= cls.value[STAT_DAMAGE_TAKEN];
						cls.value[STAT_DAMAGE_TAKEN] = 1.0f;
						SetClassMod(id, rm.weaponClass, cls, rm.hit);
					}
					else
						for (int s = 0; s < STAT_COUNT; s++)
							m.value[s] *= rm.effect.value[s];
					printf("[run] mod %s on %s of %s\n", RunMods()[mod].id.c_str(), ((BattleMech*)mover)->variantName, name);
					fflush(stdout);
				}
			}
			TestHitEffects(mover, id);
			SetModifiers(id, m);
			players++;
		}
		else if (cid == kEnemyCommander) {
			Modifiers m;
			m.value[STAT_DAMAGE_TAKEN] = armor;
			m.value[STAT_ACCURACY] = aim;
			m.value[STAT_DAMAGE_DEALT] = damage;
			m.value[STAT_RANGE] = range;
			SetModifiers(id, m);
			enemies++;
		}
		else
			continue;
		g_cursed.insert(id);
	}
	if (players || enemies) {
		printf("[run] curses on %ld player units, blessings on %ld enemy units\n", players, enemies);
		fflush(stdout);
	}
}

float RunExtractionScale()
{
	if (!MPlayer || !IsRogueMode(MPlayer->missionSettings.gameMode))
		return 1.0f;
	const RunState* run = RunView(MPlayer->missionSettings.gameMode);
	float f = 1.0f;
	for (int i = run ? RunCurseCount(*run, CURSE_EXTRACTION) : 0; i > 0; i--)
		f *= 0.8f;
	return f;
}

void RunSetView(const RunState& run)
{
	g_view = run;
	g_haveView = true;
}

void RunClearView()
{
	g_haveView = false;
}

const RunState* RunView(int mode)
{
	if (!g_haveView || g_view.mode != mode)
		return nullptr;
	return &g_view;
}

} // namespace coop
