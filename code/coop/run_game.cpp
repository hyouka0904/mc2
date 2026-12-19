// SPDX-License-Identifier: GPL-3.0-only
// See run_game.h.
#include "run_game.h"

#include "coopconfig.h"
#include "coopmission.h"
#include "modifiers.h"
#include "synergy.h"
#include "mclib.h"
#include "gameobj.h"
#include "mover.h"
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
	default: return IDS_MP_LM_TYPE0 + missionType;
	}
}

bool IsModeHeading(long id)
{
	return id == IDS_MP_LM_COOP || id == IDS_MP_LM_ROGUE_ASSAULT || id == IDS_MP_LM_ROGUE_DEFENSE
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
	return p->money;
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
static Modifiers g_synergy[MAX_MC_PLAYERS];

void RunMissionReset()
{
	g_cursed.clear();
	for (bool& d : g_synergyDone)
		d = false;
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
