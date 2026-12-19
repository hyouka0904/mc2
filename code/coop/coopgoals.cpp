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
#include "../res/resource.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

extern float scenarioTime;

namespace coop {

namespace {

const float kStep = 0.5f;				// game seconds between host updates
const float kThreatRange = 800.0f;		// the convoy stops while an enemy is this close
const float kGatherRange = 350.0f;		// every vehicle this close to a point: next point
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

Escort escort;
Salvage salvage;
Recon recon;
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
		// keep them apart a little so they do not fight over one cell
		Stuff::Vector3D at = to;
		at.x += (float)((int)(i % 3) - 1) * 90.0f;
		at.y += (float)((int)(i / 3) - 1) * 90.0f;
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

} // namespace

void GoalsReset()
{
	escort = Escort();
	salvage = Salvage();
	recon = Recon();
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
}

void UpdateGoals()
{
	if (!escort.on && !salvage.on && !recon.on)
		return;
	if (escort.on)
		AnnounceConvoy(Convoy());
	if (recon.on)
		AnnounceRecon();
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
}

bool GoalsFailed()
{
	return escort.failed || recon.failed;
}

int GoalsSalvaged() { return salvage.count; }
int GoalsConvoyAlive() { return escort.lastAlive; }

} // namespace coop
