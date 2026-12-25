// SPDX-License-Identifier: GPL-3.0-only
// Co-op missions (ROADMAP M3): what a co-op map asks for beyond the original
// objectives. See coopmission.h.
#include "coop/coopmission.h"
#include "coop/coopgoals.h"
#include "coop/run_game.h"
#include "gos_env.h"
#include "coop/coophooks.h"
#include "coop/resupply_game.h"

#include "mclib.h"
#include "bldng.h"
#include "controlgui.h"
#include "mission.h"
#include "multplyr.h"
#include "objective.h"
#include "objmgr.h"
#include "team.h"
#include "turret.h"
#include "../res/resource.h"

#include <cstdio>
#include <cstdlib>

namespace coop {

// seeds a bot clears alone and in pairs (scripts/run_e2e.py gen-bot-*)
const char* const kGeneratedCoopMaps[5] = {"gen1_e00000002_03", "gen1_s00000002_03", "gen1_r00000002_03",
										  "gen1_v00000001_03", "gen1_w00000001_03"};	// M7 versus

namespace {

struct Script {
	bool	active = false;
	long	extractObjective = -1;
	float	extractTime = 0.0f;
	long	resupplyObjective = -1;
	bool	resupplied = false;
	bool	hasDrop = false;		// ResupplyDropX/Y: where its crate lands
	float	dropX = 0.0f, dropY = 0.0f;
	float	lastWarning = -1.0f;
} g;

CObjective* ObjectiveAt(long index)
{
	if (index < 0 || !Team::home)
		return nullptr;
	long n = 0;
	for (CObjectives::EIterator it = Team::home->objectives.Begin(); !it.IsDone(); it++, n++)
		if (n == index)
			return *it;
	return nullptr;
}

bool g_enemyTeam = false;
float g_damage[8];
CoopResult g_result;

// Test aid (run_net_test.py --scenario mission): MC2_COOP_TEST_OBJECTIVES=<s>
// makes the host complete the next active primary objective every <s>
// seconds of mission time, so a test walks the phases without fighting;
// the first time also the resupply objective.
void TestObjectives()
{
	static double next = 0.0;
	const char* every = gos_Env(GosEnv::COOP_TEST_OBJECTIVES);
	if (!every || !Team::home)
		return;
	if (scenarioTime < 1.0f)
		next = 0.0;
	if (next == 0.0)
		next = atof(every);
	if (scenarioTime < next)
		return;
	next = scenarioTime + atof(every);
	// the resupply objective (optional) along with the first step: its crate
	CObjective* resupply = ObjectiveAt(g.resupplyObjective);
	if (resupply && resupply->IsActive() && resupply->Status() == OS_UNDETERMINED) {
		resupply->ForceSuccess();
		fprintf(stderr, "[coop] test: resupply objective %ld done\n", g.resupplyObjective);
	}
	long n = 0;
	for (CObjectives::EIterator it = Team::home->objectives.Begin(); !it.IsDone(); it++, n++) {
		CObjective* o = *it;
		if (o->Priority() != 1 || o->IsHiddenTrigger() || !o->IsActive() || o->Status() != OS_UNDETERMINED)
			continue;
		o->ForceSuccess();
		fprintf(stderr, "[coop] test: objective %ld done\n", n);
		return;
	}
}

} // namespace

void SetEnemyTeamActive(bool active)
{
	g_enemyTeam = active;
}

static long g_playersTeam = 0;
void SetPlayersTeam(long team) { g_playersTeam = (team >= 0 && team < kEnemyTeam) ? team : 0; }
long PlayersTeam() { return g_playersTeam; }

bool EnemyTeamActive()
{
	return g_enemyTeam;
}

void CoopMissionLoad(FitIniFile* missionFile)
{
	g = Script();
	g_result = CoopResult();
	for (float& d : g_damage)
		d = 0.0f;
	if (!missionFile || missionFile->seekBlock("CoopMission") != NO_ERR)
		return;
	g.active = true;
	missionFile->readIdLong("ExtractionObjective", g.extractObjective);
	missionFile->readIdFloat("ExtractionTime", g.extractTime);
	missionFile->readIdLong("ResupplyObjective", g.resupplyObjective);
	g.hasDrop = missionFile->readIdFloat("ResupplyDropX", g.dropX) == NO_ERR
		&& missionFile->readIdFloat("ResupplyDropY", g.dropY) == NO_ERR;
}

void CoopMissionReset()
{
	g = Script();
	g_result = CoopResult();
}

float CoopExtractionLeft()
{
	CObjective* o = g.active ? ObjectiveAt(g.extractObjective) : nullptr;
	if (!o || !o->IsActive() || g.extractTime <= 0.0f || o->Status() == OS_SUCCESSFUL)
		return -1.0f;
	const float left = g.extractTime * RunExtractionScale() - (float)(mission->actualTime - o->ActivationTime());
	return left > 0.0f ? left : 0.0f;
}

bool CoopMissionFailed()
{
	return (g.active && CoopExtractionLeft() == 0.0f) || GoalsFailed();
}

void UpdateCoopMission()
{
	if (!g.active)
		return;
	// every machine: tell the players how long the extraction has left
	const float left = CoopExtractionLeft();
	static const float kWarnings[] = {300.0f, 240.0f, 180.0f, 120.0f, 60.0f, 30.0f, 10.0f};
	// the smallest step the time left is under: an extraction shorter than
	// the first steps is announced once, not once per step it starts below
	float step = -1.0f;
	for (float w : kWarnings)
		if (left > 0.0f && left <= w)
			step = w;
	if (step > 0.0f && (g.lastWarning < 0.0f || g.lastWarning > step)) {
		g.lastWarning = step;
		char format[256], text[256];
		cLoadString(IDS_COOP_EXTRACT_LEFT, format, 255);
		snprintf(text, sizeof(text), format, (int)(left + 0.5f));
		if (ControlGui::instance)
			ControlGui::instance->setChatText("", text, 0xf0000000, 0);
		fprintf(stderr, "[coop] extraction: %d seconds left\n", (int)(left + 0.5f));
	}
	// the host: the reward of the resupply objective
	if (MPlayer && !MPlayer->isServer())
		return;
	TestObjectives();
	CObjective* o = ObjectiveAt(g.resupplyObjective);
	if (!g.resupplied && o && o->IsActive() && o->Status() == OS_SUCCESSFUL) {
		g.resupplied = true;
		// a supply crate where the map says, or among the players' units
		float x = g.dropX, y = g.dropY;
		if (!g.hasDrop) {
			long n = 0;
			x = y = 0.0f;
			for (long i = 0; ObjectManager && i < ObjectManager->getNumMovers(); i++) {
				MoverPtr m = ObjectManager->getMover(i);
				const long cid = m ? m->getCommanderId() : -1;
				if (!m || !m->getExists() || m->isDestroyed() || cid < 0 || cid >= MAX_MC_PLAYERS
					|| !MPlayer || MPlayer->playerInfo[cid].commanderID < 0)
					continue;
				x += m->getPosition().x;
				y += m->getPosition().y;
				n++;
			}
			if (n) {
				x /= n;
				y /= n;
			}
		}
		fprintf(stderr, "[coop] objective %ld reward: supply crate at (%.0f, %.0f)\n", g.resupplyObjective, x, y);
		ResupplyAirdrop(x, y, (int)PlayersTeam());
	}
}

void MarkBuildingsImpassable()
{
	// The original maps carry the footprints of their own buildings; a
	// co-op map adds some. Like the random resource buildings of the
	// original game, they mark their cells when the map loads.
	long n = 0;
	for (long i = 0; i < ObjectManager->getNumBuildings(); i++) {
		BuildingPtr b = ObjectManager->getBuilding(i);
		if (!b || !b->getAppearance() || (b->getObjectClass() != BUILDING)
			|| (b->getObjectType()->getSubType() != BUILDING_SUBTYPE_NONE))
			continue;
		b->getAppearance()->markMoveMap(false, NULL);
		n++;
	}
	for (long i = 0; i < ObjectManager->getNumTurrets(); i++) {
		TurretPtr t = ObjectManager->getTurret(i);
		if (t && t->getAppearance()) {
			t->getAppearance()->markMoveMap(false, NULL);
			n++;
		}
	}
	fprintf(stderr, "[coop] %ld buildings and turrets block movement\n", n);
}

} // namespace coop

namespace coop {

void NoteDamageTaken(long commanderId, float damage)
{
	if (!g.active || !MPlayer || !MPlayer->isServer() || commanderId < 0 || commanderId >= 8
		|| commanderId == kEnemyCommander || damage <= 0.0f)
		return;
	g_damage[commanderId] += damage;
}

void BuildCoopResult(bool success, CoopResult& out)
{
	out = CoopResult();
	out.valid = true;
	out.success = success;
	for (int i = 0; i < 8; i++)
		out.damage[i] = (int)(g_damage[i] + 0.5f);
	if (!Team::home)
		return;
	for (CObjectives::EIterator it = Team::home->objectives.Begin(); !it.IsDone(); it++) {
		CObjective* o = *it;
		if (o->IsHiddenTrigger())
			continue;
		const bool done = o->IsActive() && o->Status() == OS_SUCCESSFUL;
		if (o->Priority() == 1) {
			out.primaryTotal++;
			out.primaryDone += done ? 1 : 0;
		}
		else {
			out.optionalTotal++;
			out.optionalDone += done ? 1 : 0;
		}
	}
}

void SetCoopResult(const CoopResult& result)
{
	g_result = result;
}

const CoopResult& LastCoopResult()
{
	return g_result;
}

char CoopRating(const CoopResult& r)
{
	if (!r.success || r.primaryDone < r.primaryTotal)
		return 'D';
	if (r.optionalTotal > 0 && r.optionalDone >= r.optionalTotal)
		return 'S';
	return r.optionalDone > 0 ? 'A' : 'B';
}

bool CoopMissionActive()
{
	return g.active;
}

} // namespace coop

namespace coop {

static int g_rivalSide = -1;
void SetRivalSide(int side) { g_rivalSide = side; }
int RivalSide() { return g_rivalSide; }

} // namespace coop
