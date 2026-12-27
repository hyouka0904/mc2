// SPDX-License-Identifier: GPL-3.0-only
#include "coop/fog.h"
#include "coop/foggrid.h"
#include "coop/coopmission.h"

#include "mclib.h"
#include "terrfog.h"
#include "mission.h"
#include "multplyr.h"
#include "multplyr_wire.h"
#include "objmgr.h"
#include "team.h"
#include "mover.h"
#include "contact.h"

#include <cstdio>
#include <cstring>
#include <vector>

extern float scenarioTime;

namespace coop {

namespace {

const int kTeams = 8;
const float kMarkEvery = 0.5f;      // game seconds between markings
const float kMinRadius = 640.0f;    // world units: 5 vertices, a unit without sensors
// added per world unit of sensor range, so each sensor sees clearly further:
// standard (1) 5 vertices, extended (400) 8, advanced (550) 10, cyclops (800) 12
const float kSensorScale = 1.2f;
const float kMaxRadius = 3200.0f;
const int kRefreshRows = 2;         // unchanged rows resent per team each round
const int kMaxMessagesPerRound = 8;
const unsigned char kShadeExplored = 110;

bool enabled = false;
int side = 0;
FogGrid explored[kTeams];
FogGrid visible;
bool teamActive[kTeams];
std::vector<unsigned char> shade;
float nextMark = 0.0f;
float nextLog = 0.0f;
int refreshRow[kTeams];
bool refreshed[kTeams];          // this round's refresh rows went out
int sendTeam = 0;                    // FogNextRows: where the round goes on
int messagesThisRound = 0;
int lastHomeCount = -1;

bool IsHost () {
	return !MPlayer || MPlayer->isServer();
}

long HomeTeam () {
	return Team::home ? Team::home->getId() : 0;
}

bool PlayerTeam (long t) {
	if ((t < 0) || (t >= kTeams))
		return false;
	if (!MPlayer)
		return t == HomeTeam();
	return t != kEnemyTeam;
}

bool ToVertex (float x, float y, int& vx, int& vy) {
	vx = (int)((x - Terrain::mapTopLeft3d.x) / Terrain::worldUnitsPerVertex + 0.5f);
	vy = (int)((Terrain::mapTopLeft3d.y - y) / Terrain::worldUnitsPerVertex + 0.5f);
	return (vx >= 0) && (vy >= 0) && (vx < side) && (vy < side);
}

float SightRadius (MoverPtr m) {
	float r = kMinRadius;
	SensorSystem* s = m->getSensorSystem();
	if (s) {
		const float range = s->getEffectiveRange();  // ECM jamming lowers it
		if (range > 0.0f)
			r += range * kSensorScale;
	}
	return (r > kMaxRadius) ? kMaxRadius : r;
}

// marks a unit's sight into a grid
void MarkUnit (FogGrid& grid, MoverPtr m) {
	int vx, vy;
	const Stuff::Vector3D p = m->getPosition();
	if (!ToVertex(p.x, p.y, vx, vy))
		return;
	grid.markDisc(vx, vy, (int)(SightRadius(m) / Terrain::worldUnitsPerVertex));
}

template <typename F> void ForLivePlayerUnits (F f) {
	if (!ObjectManager)
		return;
	const long n = ObjectManager->getNumMovers();
	for (long i = 0; i < n; i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (!m || !m->getExists() || m->isDestroyed() || m->isDisabled())
			continue;
		const long t = m->getTeamId();
		if (PlayerTeam(t))
			f(m, t);
	}
}

void RebuildShade () {
	const FogGrid& ex = explored[HomeTeam() & (kTeams - 1)];
	for (int y = 0; y < side; y++)
		for (int x = 0; x < side; x++) {
			unsigned char s = 0;
			if (visible.get(x, y))
				s = 255;
			else if (ex.get(x, y))
				s = kShadeExplored;
			shade[(size_t)y * side + x] = s;
		}
}

} // namespace

void FogBeginMission (FitIniFile* missionFile) {

	FogEndMission();
	bool on = false;
	if (missionFile && (missionFile->seekBlock("MissionSettings") == NO_ERR))
		missionFile->readIdBoolean("FogOfWar", on);
	// the room's option on an original map (the original game's rules otherwise)
	if (MPlayer && !IsNewGameMode(MPlayer->missionSettings) && MPlayer->missionSettings.fogOfWar)
		on = true;
	if (!on)
		return;
	enabled = true;
	side = Terrain::realVerticesMapSide;
	if (side > FogGrid::kMaxSide)
		side = FogGrid::kMaxSide;
	for (int t = 0; t < kTeams; t++) {
		explored[t].reset(side);
		teamActive[t] = false;
		refreshRow[t] = 0;
	}
	visible.reset(side);
	shade.assign((size_t)side * side, 0);
	nextMark = 0.0f;
	nextLog = 30.0f;
	sendTeam = 0;
	messagesThisRound = 0;
	lastHomeCount = -1;
	TerrainFog::side = side;
	TerrainFog::shade = shade.data();
	fprintf(stderr, "[fog] on: %d x %d vertices\n", side, side);
	fflush(stderr);
}

void FogEndMission (void) {

	if (enabled) {
		const int pm = explored[HomeTeam() & (kTeams - 1)].permille();
		fprintf(stderr, "[fog] mission end: explored %d.%d%%\n", pm / 10, pm % 10);
		fflush(stderr);
	}
	enabled = false;
	TerrainFog::shade = NULL;
	TerrainFog::side = 0;
	shade.clear();
}

bool FogEnabled (void) {
	return enabled;
}

void FogUpdate (void) {

	if (!enabled || (scenarioTime < nextMark))
		return;
	nextMark = scenarioTime + kMarkEvery;
	if (IsHost())
		ForLivePlayerUnits([](MoverPtr m, long t) {
			teamActive[t] = true;
			MarkUnit(explored[t], m);
		});
	visible.clear();
	const long home = HomeTeam();
	ForLivePlayerUnits([home](MoverPtr m, long t) {
		if (t == home)
			MarkUnit(visible, m);
	});
	RebuildShade();
	if (MPlayer && MPlayer->isServer()) {
		messagesThisRound = 0;
		sendTeam = 0;
		for (int t = 0; t < kTeams; t++)
			refreshed[t] = false;
		MPlayer->sendFog();
	}
	if (scenarioTime >= nextLog) {
		nextLog = scenarioTime + 30.0f;
		const int pm = explored[home & (kTeams - 1)].permille();
		fprintf(stderr, "[fog] %.0f s: explored %d.%d%%\n", scenarioTime, pm / 10, pm % 10);
		fflush(stderr);
	}
}

int FogExploredPermille (long team) {

	if (!enabled || (team < 0) || (team >= kTeams))
		return -1;
	return explored[team].permille();
}

bool FogExplored (long team, float x, float y) {

	if (!enabled || (team < 0) || (team >= kTeams))
		return true;
	int vx, vy;
	return ToVertex(x, y, vx, vy) && explored[team].get(vx, vy);
}

bool FogNextRows (NetFogRows& msg) {

	if (!enabled || (messagesThisRound >= kMaxMessagesPerRound))
		return false;
	for (; sendTeam < kTeams; sendTeam++) {
		if (!teamActive[sendTeam])
			continue;
		FogGrid& g = explored[sendTeam];
		memset(&msg, 0, sizeof(msg));
		msg.type = MCMSG_FOG;
		msg.team = (unsigned char)sendTeam;
		msg.side = (unsigned char)(side - 1);
		int n = 0;
		if (!refreshed[sendTeam]) {
			// a few unchanged rows in turn: a client that came back catches up
			refreshed[sendTeam] = true;
			for (int k = 0; k < kRefreshRows; k++) {
				const int r = refreshRow[sendTeam];
				refreshRow[sendTeam] = (r + 1) % side;
				if (g.rowDirty(r))
					continue;  // goes below anyway
				msg.row[n] = (unsigned char)r;
				g.packRow(r, msg.bits[n]);
				n++;
			}
		}
		bool more = false;
		for (int y = 0; y < side; y++) {
			if (!g.rowDirty(y))
				continue;
			if (n == NET_FOG_ROWS) {
				more = true;
				break;
			}
			msg.row[n] = (unsigned char)y;
			g.packRow(y, msg.bits[n]);
			g.clearDirty(y);
			n++;
		}
		msg.count = (unsigned char)n;
		if (!more)
			sendTeam++;
		if (n == 0)
			continue;
		messagesThisRound++;
		return true;
	}
	return false;
}

void FogApplyRows (const NetFogRows& msg) {

	if (!enabled || (msg.team >= kTeams) || ((int)msg.side + 1 != side) || (msg.count > NET_FOG_ROWS))
		return;
	FogGrid& g = explored[msg.team];
	for (int i = 0; i < msg.count; i++)
		g.unpackRow(msg.row[i], msg.bits[i]);
	if (msg.team == HomeTeam())
		RebuildShade();
}

} // namespace coop
