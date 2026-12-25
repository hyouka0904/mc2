// SPDX-License-Identifier: GPL-3.0-only
#include "coop/coopgoals.h"
#include "coop/coopmission.h"
#include "coop/fog.h"

#include "mclib.h"
#include "mission.h"
#include "multplyr.h"
#include "objmgr.h"
#include "team.h"
#include "mover.h"
#include "warrior.h"
#include "controlgui.h"
#include "objective.h"
#include "bldng.h"
#include "ablenv.h"
#include "../res/resource.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

extern float scenarioTime;

namespace coop {

namespace {

const float kStep = 0.5f;				// game seconds between host updates
const float kThreatRange = 800.0f;		// the convoy stops while an enemy is this close
const float kConvoySpacing = 300.0f;	// between the vehicles' places at a point (> a fuel truck's blast)
const float kGatherRange = 400.0f;		// every vehicle this close to a point: next point
const float kReorder = 8.0f;			// seconds between repeated move orders
const float kEscortRange = 700.0f;		// the convoy waits until a player unit is this close
const float kShelterRange = 250.0f;		// under threat it drives to the nearest player unit
const int kMaxRoute = 16;

struct Escort {
	bool on = false;
	int needed = 0;
	float radius = 500.0f;
	std::vector<Stuff::Vector3D> route;
	int next = 0;				// route point the convoy heads for
	bool stopped = true;
	bool waiting = false;
	float lastOrder = -100.0f;
	int total = -1;				// vehicles at the start
	bool done = false, failed = false;
	// announcements, on every machine
	int lastAlive = -1;
	int lastQuarter = 5;
};

struct Wreck {
	MoverPtr mover;
	float progress;
	bool recovered;
};

struct Salvage {
	bool on = false;
	int needed = 0;
	float radius = 250.0f;
	float seconds = 6.0f;
	std::vector<Wreck> wrecks;
	bool looked = false;	// wrecks looked up (host, first update)
	int count = 0;
	bool done = false;
};

struct Recon {
	bool on = false;
	int permille = 0;
	float limit = 0.0f;
	bool done = false, failed = false;
	int lastTenth = 0;
	float lastWarning = -1.0f;
};

const int kMaxWaves = 16;
const int kMaxProtect = 8;

// M6 R8: waves. Wave w leaves when the host sets flag wave<w> (objective
// WaveObjective<w> completes everywhere); once its units are gone the host
// sets cleared<w> and counts the break down to the next.
struct Waves {
	bool on = false;
	int count = 0;
	float first = 45.0f, pause = 30.0f, limit = 240.0f;
	int sendObjective[kMaxWaves];
	int clearedObjective[kMaxWaves];
	// host
	int current = 0;			// the wave being fought or waited for
	bool fighting = false;
	float nextAt = -1.0f;		// break: when the current wave leaves
	float sentAt = 0.0f;
	bool done = false;
	// every machine: what was announced
	int seenSent = 0, seenCleared = 0;
	float breakEndsAt = -1.0f;
	bool warned = false;
};

struct Protect {
	bool on = false;
	int needed = 0;
	int buildings = 0;
	Stuff::Vector3D at[kMaxProtect];
	std::vector<BuildingPtr> found;
	bool looked = false;
	int lastAlive = -1;
	bool failed = false;
};

Escort escort;
Salvage salvage;
Recon recon;
Waves waves;
Protect protect;
float nextStep = 0.0f;

bool IsHost() { return !MPlayer || MPlayer->isServer(); }

bool Alive(MoverPtr m) { return m && m->getExists() && !m->isDestroyed() && !m->isDisabled(); }

void Say(unsigned long id, int a, int b)
{
	char format[256], text[256];
	cLoadString(id, format, 255);
	snprintf(text, sizeof(text), format, a, b);
	if (ControlGui::instance)
		ControlGui::instance->setChatText("", text, 0xf0000000, 0);
}

void SetFlag(const char* flag)
{
	// every team the players may be on reads its own flags
	for (long t = 0; t < MAX_TEAMS; t++)
		if (Team::teams[t] && (t != kEnemyTeam))
			Team::teams[t]->objectives.boolFlags.setElementValue(EString(flag), true);
	fprintf(stderr, "[coop] flag %s at %.0f s\n", flag, scenarioTime);
}

float Dist(const Stuff::Vector3D& a, const Stuff::Vector3D& b)
{
	const float dx = a.x - b.x, dy = a.y - b.y;
	return sqrtf(dx * dx + dy * dy);
}

template <typename F> void ForMovers(F f)
{
	if (!ObjectManager)
		return;
	const long n = ObjectManager->getNumMovers();
	for (long i = 0; i < n; i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (m)
			f(m);
	}
}

std::vector<MoverPtr> Convoy()
{
	std::vector<MoverPtr> out;
	ForMovers([&](MoverPtr m) {
		if (Alive(m) && (m->getCommanderId() == kAllyCommander))
			out.push_back(m);
	});
	return out;
}

bool EnemyNear(const std::vector<MoverPtr>& convoy)
{
	bool close = false;
	ForMovers([&](MoverPtr m) {
		if (close || !Alive(m) || (m->getTeamId() != kEnemyTeam))
			return;
		for (MoverPtr c : convoy)
			if (Dist(m->getPosition(), c->getPosition()) < kThreatRange) {
				close = true;
				return;
			}
	});
	return close;
}

bool PlayerUnit(MoverPtr m)
{
	const long cid = m->getCommanderId();
	return Alive(m) && (cid >= 0) && (cid < kAllyCommander);
}

// The player unit nearest to the convoy and its distance (1e30 if none).
float NearestPlayer(const std::vector<MoverPtr>& convoy, Stuff::Vector3D* where)
{
	float best = 1e30f;
	ForMovers([&](MoverPtr m) {
		if (!PlayerUnit(m))
			return;
		for (MoverPtr c : convoy) {
			const float d = Dist(m->getPosition(), c->getPosition());
			if (d < best) {
				best = d;
				*where = m->getPosition();
			}
		}
	});
	return best;
}

void OrderConvoy(const std::vector<MoverPtr>& convoy, Stuff::Vector3D to)
{
	for (size_t i = 0; i < convoy.size(); i++) {
		MechWarriorPtr pilot = convoy[i]->getPilot();
		if (!pilot)
			continue;
		// keep them apart, two abreast around the point: a destroyed fuel
		// truck's blast (ExplosionRadius 200, plus the vehicles' size) used to
		// finish off the whole huddled convoy in one second
		const int rows = (int)(convoy.size() + 1) / 2;
		Stuff::Vector3D at = to;
		at.x += ((float)(i % 2) - 0.5f) * kConvoySpacing;
		at.y += ((float)(i / 2) - 0.5f * (float)(rows - 1)) * kConvoySpacing;
		at.z = land ? land->getTerrainElevation(at) : 0.0f;
		pilot->orderMoveToPoint(false, true, ORDER_ORIGIN_COMMANDER, at, -1, TACORDER_PARAM_NONE);
	}
}

void StopConvoy(const std::vector<MoverPtr>& convoy)
{
	for (MoverPtr c : convoy)
		if (c->getPilot())
			c->getPilot()->orderStop(false, true);
}

// --- escort ---------------------------------------------------------------------------

void AnnounceConvoy(const std::vector<MoverPtr>& convoy)
{
	const int alive = (int)convoy.size();
	if ((escort.lastAlive >= 0) && (alive < escort.lastAlive) && !escort.done)
		Say(IDS_COOP_CONVOY_LOST, alive, escort.needed);
	escort.lastAlive = alive;
	if (convoy.empty() || escort.route.size() < 2 || escort.done)
		return;
	// distance left along the route from the lead vehicle, in quarters of the whole
	const Stuff::Vector3D& goal = escort.route.back();
	float best = 1e30f;
	for (MoverPtr c : convoy)
		best = std::min(best, Dist(c->getPosition(), goal));
	const float whole = Dist(escort.route.front(), goal);
	if (whole <= 1.0f)
		return;
	const int quarter = std::min(4, (int)(best * 4.0f / whole) + 1);	// 4 .. 1
	if (quarter < escort.lastQuarter) {
		escort.lastQuarter = quarter;
		Say(IDS_COOP_CONVOY_LEFT, (int)(best / 50.0f) * 50, 0);
	}
}

void DriveConvoy()
{
	std::vector<MoverPtr> convoy = Convoy();
	if (escort.total < 0)
		escort.total = (int)convoy.size();
	if (escort.done || escort.failed || escort.route.empty())
		return;
	const int alive = (int)convoy.size();
	if (alive < escort.needed) {
		escort.failed = true;
		fprintf(stderr, "[coop] convoy: lost, %d of %d left (needed %d)\n", alive, escort.total, escort.needed);
		return;
	}
	// arrived?
	const Stuff::Vector3D& goal = escort.route.back();
	int there = 0;
	for (MoverPtr c : convoy)
		there += Dist(c->getPosition(), goal) <= escort.radius;
	if ((there >= escort.needed) && (there == alive)) {
		escort.done = true;
		fprintf(stderr, "[coop] convoy: %d of %d arrived at %.0f s\n", there, escort.total, scenarioTime);
		SetFlag("convoy_done");
		if (there == escort.total)
			SetFlag("convoy_intact");
		StopConvoy(convoy);
		return;
	}
	Stuff::Vector3D player;
	const float guard = NearestPlayer(convoy, &player);
	if (EnemyNear(convoy)) {
		// under fire: drive to the escort if it is not at hand, else hold still
		const bool shelter = guard > kShelterRange && guard < 1e29f;
		if (!escort.stopped || (shelter && scenarioTime - escort.lastOrder >= kReorder)) {
			if (!escort.stopped)
				fprintf(stderr, "[coop] convoy: stopped, enemy close\n");
			escort.stopped = true;
			escort.lastOrder = scenarioTime;
			if (shelter)
				OrderConvoy(convoy, player);
			else
				StopConvoy(convoy);
		}
		return;
	}
	if (guard > kEscortRange) {
		// nobody to guard it: wait
		if (!escort.waiting) {
			escort.waiting = true;
			StopConvoy(convoy);
			fprintf(stderr, "[coop] convoy: waiting for the escort\n");
		}
		return;
	}
	if (escort.waiting) {
		escort.waiting = false;
		escort.stopped = true;	// give the order again now
	}
	// everyone at the point: on to the next
	const int last = (int)escort.route.size() - 1;
	bool gathered = true;
	for (MoverPtr c : convoy)
		gathered = gathered && (Dist(c->getPosition(), escort.route[escort.next]) <= kGatherRange);
	bool order = escort.stopped || (scenarioTime - escort.lastOrder >= kReorder);
	if (gathered && (escort.next < last)) {
		escort.next++;
		order = true;
		fprintf(stderr, "[coop] convoy: heading for point %d of %d, %d alive\n", escort.next, last, alive);
	}
	if (!order)
		return;
	escort.stopped = false;
	escort.lastOrder = scenarioTime;
	OrderConvoy(convoy, escort.route[escort.next]);
}

// --- salvage --------------------------------------------------------------------------

void FindWrecks()
{
	std::vector<MoverPtr> found;
	ForMovers([&](MoverPtr m) {
		if (m->getExists() && m->startDisabled && (m->getTeamId() == kEnemyTeam) && m->isMech())
			found.push_back(m);
	});
	// load order is the order of the map's parts
	std::sort(found.begin(), found.end(), [](MoverPtr a, MoverPtr b) { return a->getWatchID() < b->getWatchID(); });
	for (MoverPtr m : found)
		salvage.wrecks.push_back(Wreck{m, 0.0f, false});
	fprintf(stderr, "[coop] salvage: %d wrecks, %d needed\n", (int)salvage.wrecks.size(), salvage.needed);
}

void RecoverWrecks()
{
	for (size_t k = 0; k < salvage.wrecks.size(); k++) {
		Wreck& w = salvage.wrecks[k];
		if (w.recovered || !w.mover)
			continue;
		bool close = false;
		const Stuff::Vector3D at = w.mover->getPosition();
		ForMovers([&](MoverPtr m) {
			if (!close && PlayerUnit(m) && (Dist(m->getPosition(), at) <= salvage.radius))
				close = true;
		});
		if (!close)
			continue;
		w.progress += kStep;
		if (w.progress + 0.001f < salvage.seconds)
			continue;
		w.recovered = true;
		salvage.count++;
		char flag[32];
		snprintf(flag, sizeof(flag), "wreck%d", (int)k);
		SetFlag(flag);
		fprintf(stderr, "[coop] salvage: wreck %d recovered (%d of %d needed)\n", (int)k, salvage.count, salvage.needed);
		if (!salvage.done && (salvage.count >= salvage.needed)) {
			salvage.done = true;
			SetFlag("salvage_done");
		}
	}
}

// --- recon ----------------------------------------------------------------------------

void AnnounceRecon()
{
	const int p = FogExploredPermille(PlayersTeam());
	if (p < 0)
		return;
	const int tenth = p / 100;
	if (tenth > recon.lastTenth) {
		recon.lastTenth = tenth;
		Say(IDS_COOP_RECON_MAPPED, tenth * 10, (recon.permille + 5) / 10);
	}
	if (recon.done || (recon.limit <= 0.0f) || !mission)
		return;
	const float left = recon.limit - (float)mission->actualTime;
	static const float kWarnings[] = {300.0f, 120.0f, 60.0f, 30.0f};
	float step = -1.0f;
	for (float w : kWarnings)
		if (left > 0.0f && left <= w)
			step = w;
	if (step > 0.0f && (recon.lastWarning < 0.0f || recon.lastWarning > step)) {
		recon.lastWarning = step;
		Say(IDS_COOP_RECON_LEFT, (int)(left + 0.5f), 0);
	}
}

void CheckRecon()
{
	if (recon.done || recon.failed)
		return;
	const int p = FogExploredPermille(PlayersTeam());
	if (p >= recon.permille) {
		recon.done = true;
		fprintf(stderr, "[coop] recon: %d permille mapped at %.0f s\n", p, scenarioTime);
		SetFlag("scout_done");
	}
	else if ((recon.limit > 0.0f) && mission && (mission->actualTime > recon.limit)) {
		recon.failed = true;
		fprintf(stderr, "[coop] recon: time is up at %d permille, %.0f s\n", p, scenarioTime);
	}
}

// --- waves (M6 R8) ---------------------------------------------------------------------

CObjective* HomeObjective(int index)
{
	if (index < 0 || !Team::home)
		return nullptr;
	int n = 0;
	for (CObjectives::EIterator it = Team::home->objectives.Begin(); !it.IsDone(); it++, n++)
		if (n == index)
			return *it;
	return nullptr;
}

bool ObjectiveDone(int index)
{
	CObjective* o = HomeObjective(index);
	return o && o->Status() == OS_SUCCESSFUL;
}

// The CoopWave units sent by objective `trigger` that still fight.
int WaveAlive(int trigger)
{
	int alive = 0;
	ForMovers([&](MoverPtr m) {
		if (!Alive(m) || (m->getTeamId() != kEnemyTeam) || !m->getPilot())
			return;
		ABLModulePtr brain = m->getPilot()->getBrain();
		if (!brain || !brain->getFileName() || !strstr(brain->getFileName(), "coopwave"))
			return;
		char name[] = "trigger";
		alive += brain->getStaticInteger(name) == trigger;
	});
	return alive;
}

void SendWave()
{
	char flag[16];
	snprintf(flag, sizeof(flag), "wave%d", waves.current);
	SetFlag(flag);
	waves.fighting = true;
	waves.sentAt = scenarioTime;
	fprintf(stderr, "[coop] waves: wave %d of %d sent, %d units\n", waves.current + 1, waves.count,
			WaveAlive(waves.sendObjective[waves.current]));
}

void RunWaves()
{
	if (waves.done)
		return;
	if (!waves.fighting) {
		if (waves.nextAt < 0.0f)
			waves.nextAt = waves.first;
		if (scenarioTime >= waves.nextAt)
			SendWave();
		return;
	}
	// give the brains a moment to see their trigger before counting
	if (scenarioTime - waves.sentAt < 2.0f)
		return;
	const int alive = WaveAlive(waves.sendObjective[waves.current]);
	const bool timeout = scenarioTime - waves.sentAt >= waves.limit;
	if (alive > 0 && !timeout)
		return;
	char flag[16];
	snprintf(flag, sizeof(flag), "cleared%d", waves.current);
	SetFlag(flag);
	fprintf(stderr, "[coop] waves: wave %d of %d %s at %.0f s\n", waves.current + 1, waves.count,
			alive > 0 ? "timed out" : "beaten", scenarioTime);
	waves.fighting = false;
	waves.current++;
	if (waves.current >= waves.count) {
		waves.done = true;
		SetFlag("waves_done");
		return;
	}
	waves.nextAt = scenarioTime + waves.pause;
}

// every machine: from the objectives the host completes
void AnnounceWaves()
{
	while (waves.seenSent < waves.count && ObjectiveDone(waves.sendObjective[waves.seenSent])) {
		waves.seenSent++;
		waves.breakEndsAt = -1.0f;
		Say(IDS_COOP_WAVE_COMING, waves.seenSent, waves.count);
	}
	while (waves.seenCleared < waves.seenSent && ObjectiveDone(waves.clearedObjective[waves.seenCleared])) {
		waves.seenCleared++;
		if (waves.seenCleared >= waves.count)
			Say(IDS_COOP_WAVES_DONE, 0, 0);
		else {
			Say(IDS_COOP_WAVE_BEATEN, waves.seenCleared, (int)(waves.pause + 0.5f));
			waves.breakEndsAt = scenarioTime + waves.pause;
			waves.warned = false;
		}
	}
	if (waves.breakEndsAt > 0.0f && !waves.warned && waves.breakEndsAt - scenarioTime <= 10.0f) {
		waves.warned = true;
		Say(IDS_COOP_WAVE_SOON, (int)(waves.breakEndsAt - scenarioTime + 0.5f), 0);
	}
}

// --- protected targets (M6 R8) ---------------------------------------------------------

void FindProtected()
{
	if (!ObjectManager)
		return;
	for (int i = 0; i < protect.buildings; i++) {
		BuildingPtr best = nullptr;
		float bestDist = 60.0f;
		for (long b = 0; b < ObjectManager->getNumBuildings(); b++) {
			BuildingPtr bp = ObjectManager->getBuilding(b);
			if (!bp)
				continue;
			const float d = Dist(bp->getPosition(), protect.at[i]);
			if (d < bestDist) {
				bestDist = d;
				best = bp;
			}
		}
		if (best)
			protect.found.push_back(best);
	}
	fprintf(stderr, "[coop] protect: %d of %d buildings found, %d targets must stand\n",
			(int)protect.found.size(), protect.buildings, protect.needed);
}

int ProtectedAlive()
{
	int alive = 0;
	for (BuildingPtr b : protect.found)
		alive += b && !b->isDestroyed();
	alive += (int)Convoy().size();
	return alive;
}

void WatchProtected()
{
	if (!protect.looked) {
		protect.looked = true;
		FindProtected();
	}
	const int alive = ProtectedAlive();
	if (protect.lastAlive >= 0 && alive < protect.lastAlive)
		Say(IDS_COOP_PROTECT_LOST, alive, protect.needed);
	protect.lastAlive = alive;
	if (IsHost() && !protect.failed && alive < protect.needed && !waves.done) {
		protect.failed = true;
		fprintf(stderr, "[coop] protect: lost, %d left (needed %d)\n", alive, protect.needed);
		SetFlag("protect_lost");
	}
}

} // namespace

void GoalsReset()
{
	escort = Escort();
	salvage = Salvage();
	recon = Recon();
	waves = Waves();
	protect = Protect();
	nextStep = 0.0f;
}

void GoalsLoad(FitIniFile* f)
{
	GoalsReset();
	if (!f || f->seekBlock("CoopMission") != NO_ERR)
		return;
	long n = 0;
	if ((f->readIdLong("EscortNeeded", n) == NO_ERR) && (n > 0)) {
		escort.on = true;
		escort.needed = (int)n;
		f->readIdFloat("EscortRadius", escort.radius);
		long points = 0;
		f->readIdLong("EscortPoints", points);
		for (long i = 0; i < points && i < kMaxRoute; i++) {
			char kx[32], ky[32];
			snprintf(kx, sizeof(kx), "EscortX%ld", i);
			snprintf(ky, sizeof(ky), "EscortY%ld", i);
			Stuff::Vector3D p(0.0f, 0.0f, 0.0f);
			if ((f->readIdFloat(kx, p.x) != NO_ERR) || (f->readIdFloat(ky, p.y) != NO_ERR))
				break;
			escort.route.push_back(p);
		}
		fprintf(stderr, "[coop] escort: %d route points, %d must arrive\n", (int)escort.route.size(), escort.needed);
	}
	if (f->seekBlock("CoopMission") == NO_ERR && (f->readIdLong("SalvageNeeded", n) == NO_ERR) && (n > 0)) {
		salvage.on = true;
		salvage.needed = (int)n;
		f->readIdFloat("SalvageRadius", salvage.radius);
		f->readIdFloat("SalvageSeconds", salvage.seconds);
		// the movers do not exist yet: the wrecks are looked up on the first update
	}
	if (f->seekBlock("CoopMission") == NO_ERR && (f->readIdLong("ReconPermille", n) == NO_ERR) && (n > 0)) {
		recon.on = true;
		recon.permille = (int)n;
		f->readIdFloat("ReconTime", recon.limit);
		fprintf(stderr, "[coop] recon: map %d permille within %.0f s\n", recon.permille, recon.limit);
	}
	if (f->seekBlock("CoopMission") == NO_ERR && (f->readIdLong("WaveCount", n) == NO_ERR) && (n > 0)) {
		waves.count = (int)std::min<long>(n, kMaxWaves);
		f->readIdFloat("WaveFirst", waves.first);
		f->readIdFloat("WaveBreak", waves.pause);
		f->readIdFloat("WaveLimit", waves.limit);
		waves.on = true;
		for (int w = 0; w < waves.count; w++) {
			char k[32];
			long v = -1;
			snprintf(k, sizeof(k), "WaveObjective%d", w);
			waves.on = waves.on && f->readIdLong(k, v) == NO_ERR;
			waves.sendObjective[w] = (int)v;
			v = -1;
			snprintf(k, sizeof(k), "ClearedObjective%d", w);
			waves.on = waves.on && f->readIdLong(k, v) == NO_ERR;
			waves.clearedObjective[w] = (int)v;
		}
		fprintf(stderr, "[coop] waves: %d, first after %.0f s, %.0f s apart\n", waves.count, waves.first, waves.pause);
	}
	if (f->seekBlock("CoopMission") == NO_ERR && (f->readIdLong("ProtectNeeded", n) == NO_ERR) && (n > 0)) {
		protect.on = true;
		protect.needed = (int)n;
		long b = 0;
		f->readIdLong("ProtectBuildings", b);
		protect.buildings = (int)std::min<long>(std::max<long>(b, 0), kMaxProtect);
		for (int i = 0; i < protect.buildings; i++) {
			char kx[32], ky[32];
			snprintf(kx, sizeof(kx), "ProtectX%d", i);
			snprintf(ky, sizeof(ky), "ProtectY%d", i);
			protect.at[i] = Stuff::Vector3D(0.0f, 0.0f, 0.0f);
			f->readIdFloat(kx, protect.at[i].x);
			f->readIdFloat(ky, protect.at[i].y);
		}
	}
}

void UpdateGoals()
{
	if (!escort.on && !salvage.on && !recon.on && !waves.on && !protect.on)
		return;
	if (escort.on)
		AnnounceConvoy(Convoy());
	if (recon.on)
		AnnounceRecon();
	if (waves.on)
		AnnounceWaves();
	if (!IsHost() || (scenarioTime < nextStep))
		return;
	nextStep = scenarioTime + kStep;
	if (escort.on)
		DriveConvoy();
	if (salvage.on && !salvage.looked) {
		salvage.looked = true;
		FindWrecks();
	}
	if (salvage.on)
		RecoverWrecks();
	if (recon.on)
		CheckRecon();
	if (waves.on)
		RunWaves();
	if (protect.on)
		WatchProtected();
}

bool GoalsFailed()
{
	return escort.failed || recon.failed || protect.failed;
}

int GoalsWave()
{
	return waves.on ? waves.seenSent : -1;
}

int GoalsProtected()
{
	return protect.on ? protect.lastAlive : -1;
}

int GoalsSalvaged() { return salvage.count; }
int GoalsConvoyAlive() { return escort.lastAlive; }

} // namespace coop
