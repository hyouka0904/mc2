// SPDX-License-Identifier: GPL-3.0-only
// Supply crates in the game (ROADMAP M2 S3, M3); see resupply_game.h.
#include "coop/resupply_game.h"
#include "coop/coopconfig.h"
#include "coop/coopmission.h"
#include "gos_env.h"
#include "missiontutorial.h"

#include "mclib.h"
#include "afont.h"
#include "comndr.h"
#include "controlgui.h"
#include "gametacmap.h"
#include "mission.h"
#include "multplyr.h"
#include "multplyr_wire.h"
#include "objmgr.h"
#include "team.h"
#include "mover.h"
#include "../res/resource.h"
#include "uiskin.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern float scenarioTime;

namespace coop {

namespace {

const float kStep = 0.5f;			// host looks for units at crates twice a game second
const float kResend = 2.0f;			// game seconds between unchanged resends
const int kSalvageEvery = 4;		// about one enemy kill in four drops a crate

ResupplyState g_state;
bool g_dirty = true;
float g_nextStep = 0.0f;
float g_lastSend = -100.0f;
Crate g_shown[kMaxCrates];			// crates this machine has announced

bool IsHost() { return !MPlayer || MPlayer->isServer(); }

bool Active()
{
	return MPlayer && IsNewGameMode(MPlayer->missionSettings) && mission && mission->isActive();
}

const ModeConfig& Mode()
{
	const int m = MPlayer ? MPlayer->missionSettings.gameMode : 0;
	return Coop().modes[(m >= 0 && m < MODE_COUNT) ? m : 0];
}

bool IsPlayer(long cid)
{
	return cid >= 0 && cid < MAX_MC_PLAYERS && MPlayer && MPlayer->playerInfo[cid].commanderID > -1;
}

int PlayerTeam(long cid)
{
	if (cid < 0 || cid >= MAX_MC_PLAYERS || !Commander::commanders[cid] || !Commander::commanders[cid]->getTeam())
		return 0;
	return (int)Commander::commanders[cid]->getTeam()->getId();
}

void Chat(const char* text)
{
	if (ControlGui::instance)
		ControlGui::instance->setChatText("", text, 0xf0000000, 0);
}

// the chat line for a crate this machine has not shown yet
void Announce()
{
	for (int i = 0; i < kMaxCrates; i++) {
		const Crate& c = g_state.crates[i];
		Crate& seen = g_shown[i];
		const bool fresh = c.team >= 0 && (seen.team < 0 || seen.x != c.x || seen.y != c.y || seen.kind != c.kind);
		seen = c;
		if (!fresh)
			continue;
		char format[256], text[256];
		if (c.kind == CRATE_CALLED) {
			cLoadString(IDS_RESUPPLY_CALLED, format, 255);
			const char* name = (c.owner >= 0 && c.owner < MAX_MC_PLAYERS && MPlayer) ? MPlayer->playerInfo[c.owner].name : "";
			snprintf(text, sizeof(text), format, name);
		}
		else
			cLoadString(c.kind == CRATE_AIRDROP ? IDS_RESUPPLY_AIRDROP : IDS_RESUPPLY_SALVAGE, text, 255);
		Chat(text);
		fprintf(stderr, "[resupply] crate %d (%s) at (%.0f, %.0f) for team %d, %d charges\n", i,
				c.kind == CRATE_CALLED ? "called" : (c.kind == CRATE_AIRDROP ? "airdrop" : "salvage"), c.x, c.y, c.team,
				c.charges);
	}
}

int Add(float x, float y, int team, int kind, int owner)
{
	const int slot = AddCrate(g_state, x, y, team, kind);
	g_state.crates[slot].owner = owner;
	g_dirty = true;
	Announce();
	return slot;
}

// Test aid (run_net_test.py --scenario ammo): MC2_COOP_TEST_CALL_SUPPLY=<s>.
// 5 s before, the host gives every player the cost of a drop and takes
// half of every player unit's ammo (a short test fight uses little); at <s>
// each machine's player calls one in at its first unit, through the key's
// path.
void TestCall()
{
	static float doneAt = -1.0f, paidAt = -1.0f;
	if (scenarioTime < doneAt || scenarioTime < paidAt)
		doneAt = paidAt = -1.0f;
	const char* when = gos_Env(GosEnv::COOP_TEST_CALL_SUPPLY);
	if (!when || !MPlayer)
		return;
	const float at = (float)atof(when);
	if (IsHost() && paidAt < 0.0f && scenarioTime >= at - 5.0f) {
		paidAt = scenarioTime;
		for (long cid = 0; cid < MAX_MC_PLAYERS; cid++)
			if (IsPlayer(cid))
				MPlayer->playerInfo[cid].resourcePoints += Mode().callSupplyCost;
		for (long i = 0; ObjectManager && i < ObjectManager->getNumMovers(); i++) {
			MoverPtr m = ObjectManager->getMover(i);
			if (m && m->getExists() && !m->isDestroyed() && IsPlayer(m->getCommanderId()))
				for (long t = 0; t < m->getNumAmmoTypes(); t++)
					m->setAmmoTypeTotal(t, m->getAmmoTypeTotal(t) / 2);
		}
		fprintf(stderr, "[resupply] test: every player got %d RP, half the ammo went\n", Mode().callSupplyCost);
	}
	if (doneAt >= 0.0f || scenarioTime < at || !ObjectManager)
		return;
	doneAt = scenarioTime;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr m = ObjectManager->getMover(i);
		if (m && m->getExists() && !m->isDestroyed() && m->getCommanderId() == MPlayer->commanderID) {
			fprintf(stderr, "[resupply] test: calling a drop at my first unit\n");
			CallSupplyAt(m->getPosition());
			return;
		}
	}
}

} // namespace

void ResupplyBegin()
{
	ResupplyReset(g_state);
	for (Crate& c : g_shown)
		c = Crate();
	g_dirty = true;
	g_nextStep = 0.0f;
	g_lastSend = -100.0f;
}

void ResupplyUpdate()
{
	if (!Active())
		return;
	TestCall();
	if (!IsHost() || !ObjectManager)
		return;
	if (scenarioTime < g_nextStep - 2.0f * kStep)
		g_nextStep = 0.0f;	// a new mission's clock
	if (scenarioTime < g_nextStep || CrateCount(g_state) == 0)
		return;
	g_nextStep = scenarioTime + kStep;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || !mover->getExists() || mover->isDestroyed() || mover->isDisabled())
			continue;
		if (!IsPlayer(mover->getCommanderId()))
			continue;
		bool needs = false;
		for (long t = 0; t < mover->getNumAmmoTypes(); t++)
			needs = needs || NeedsAmmo(mover->getAmmoTypeTotal(t), mover->getAmmoTypeStart(t));
		if (!needs)
			continue;
		const Stuff::Vector3D pos = mover->getPosition();
		const int crate = CrateFor(g_state, pos.x, pos.y, (int)mover->getTeamId());
		if (crate < 0)
			continue;
		for (long t = 0; t < mover->getNumAmmoTypes(); t++)
			mover->setAmmoTypeTotal(t, mover->getAmmoTypeStart(t));
		const bool gone = UseCharge(g_state, crate);
		g_dirty = true;
		fprintf(stderr, "[resupply] crate %d refilled unit %ld of commander %ld%s\n", crate, mover->getNetRosterIndex(),
				mover->getCommanderId(), gone ? " (crate used up)" : "");
	}
	if (g_dirty)
		Announce();	// keeps the host's record of shown crates current
}

void ResupplyAirdrop(float x, float y, int team)
{
	if (IsHost())
		Add(x, y, team, CRATE_AIRDROP, -1);
}

void ResupplyCall(long commanderID, float x, float y)
{
	if (!IsHost() || !Active() || !IsPlayer(commanderID))
		return;
	const ModeConfig& mode = Mode();
	int& points = MPlayer->playerInfo[commanderID].resourcePoints;
	const CallResult r = TryCall(g_state, (int)commanderID, scenarioTime, mode.callSupply, mode.callSupplyCooldown, points,
								 mode.callSupplyCost);
	if (r != CALL_OK) {
		fprintf(stderr, "[resupply] commander %ld's call refused (%d)\n", commanderID, (int)r);
		g_dirty = true;	// the caller gets the cooldown again
		return;
	}
	points -= mode.callSupplyCost;
	fprintf(stderr, "[resupply] commander %ld called a drop at (%.0f, %.0f) for %d RP (%d left)\n", commanderID, x, y,
			mode.callSupplyCost, points);
	Add(x, y, PlayerTeam(commanderID), CRATE_CALLED, (int)commanderID);
}

void ResupplyOnKill(long killerCID, long loserCID, const Stuff::Vector3D* where)
{
	if (!IsHost() || !Active() || !where || !Mode().salvageAmmo || !IsPlayer(killerCID))
		return;
	if (loserCID != kEnemyCommander || !SalvageDrop(g_state, kSalvageEvery))
		return;
	Add(where->x, where->y, PlayerTeam(killerCID), CRATE_SALVAGE, -1);
}

bool ResupplyNext(NetResupply& msg)
{
	memset(&msg, 0, sizeof(msg));
	if (!Active())
		return false;
	msg.type = MCMSG_RESUPPLY;
	for (int p = 0; p < NET_RESUPPLY_PLAYERS && p < kResupplyPlayers; p++) {
		const float left = CooldownLeft(g_state, p, scenarioTime) * 10.0f + 0.5f;
		msg.cooldown[p] = (unsigned short)(left > 65535.0f ? 65535.0f : left);
	}
	for (int i = 0; i < NET_RESUPPLY_CRATES && i < kMaxCrates; i++) {
		const Crate& c = g_state.crates[i];
		msg.crates[i].x = c.x;
		msg.crates[i].y = c.y;
		msg.crates[i].team = (signed char)c.team;
		msg.crates[i].charges = (unsigned char)(c.charges < 0 ? 0 : c.charges);
		msg.crates[i].kind = (unsigned char)c.kind;
		msg.crates[i].pad = (unsigned char)(c.owner < 0 ? 0xff : c.owner);
	}
	if (!g_dirty && (scenarioTime >= g_lastSend) && (scenarioTime - g_lastSend < kResend))
		return false;
	g_dirty = false;
	g_lastSend = scenarioTime;
	return true;
}

void ResupplyApply(const NetResupply& msg)
{
	const int before = CrateCount(g_state);
	for (int p = 0; p < NET_RESUPPLY_PLAYERS && p < kResupplyPlayers; p++)
		g_state.readyAt[p] = scenarioTime + msg.cooldown[p] / 10.0f;
	for (int i = 0; i < NET_RESUPPLY_CRATES && i < kMaxCrates; i++) {
		Crate& c = g_state.crates[i];
		c.x = msg.crates[i].x;
		c.y = msg.crates[i].y;
		c.team = msg.crates[i].team;
		c.charges = msg.crates[i].charges;
		c.kind = msg.crates[i].kind;
		c.owner = msg.crates[i].pad == 0xff ? -1 : msg.crates[i].pad;
	}
	Announce();
	if (CrateCount(g_state) != before)
		fprintf(stderr, "[resupply] crates: %d\n", CrateCount(g_state));
}

void CallSupplyAt(const Stuff::Vector3D& where)
{
	if (!Active())
		return;
	MissionTutorialEvent("supply");
	const ModeConfig& mode = Mode();
	const long me = MPlayer->commanderID;
	char format[256], text[256];
	if (!mode.callSupply) {
		cLoadString(IDS_RESUPPLY_OFF, text, 255);
		Chat(text);
		return;
	}
	const float left = CooldownLeft(g_state, (int)me, scenarioTime);
	if (left > 0.0f) {
		cLoadString(IDS_RESUPPLY_COOLDOWN, format, 255);
		snprintf(text, sizeof(text), format, (int)(left + 0.99f));
		Chat(text);
		return;
	}
	if (me < 0 || me >= MAX_MC_PLAYERS || MPlayer->playerInfo[me].resourcePoints < mode.callSupplyCost) {
		cLoadString(IDS_RESUPPLY_POINTS, format, 255);
		snprintf(text, sizeof(text), format, mode.callSupplyCost);
		Chat(text);
		return;
	}
	if (IsHost())
		ResupplyCall(me, where.x, where.y);
	else {
		MPlayer->sendResupplyCall(where.x, where.y);
		fprintf(stderr, "[resupply] asked the host for a drop at (%.0f, %.0f)\n", where.x, where.y);
	}
}

void DrawResupply(aFont& font)
{
	if (!Active() || !eye || !land || CrateCount(g_state) == 0)
		return;
	const long home = Team::home ? Team::home->getId() : 0;
	const long sw = Environment.screenWidth, sh = Environment.screenHeight;
	const long size = sh >= 900 ? 14 : 9;
	char format[64], text[64];
	cLoadString(IDS_RESUPPLY_MARKER, format, 63);
	for (const Crate& c : g_state.crates) {
		if (c.team < 0 || c.team != home)
			continue;
		Stuff::Vector3D pos(c.x, c.y, 0.0f);
		pos.z = land->getTerrainElevation(pos);
		Stuff::Vector4D screen;
		eye->projectZ(pos, screen);
		const long x = (long)screen.x, y = (long)screen.y;
		if (screen.z <= 0.0f || screen.z >= 1.0f || x < -size || y < -size || x > sw + size || y > sh + size)
			continue;
		// an amber box with a dark lid, the charges left under it
		GUI_RECT box = {x - size, y - size, x + size, y + size};
		if (!uiskin::DrawPicture(uiskin::ICON_SUPPLY_CRATE, box)) {
			drawRect(box, 0xffd08a10);
			GUI_RECT lid = {x - size, y - size, x + size, y - size / 2};
			drawRect(lid, 0xff5a3a08);
			drawEmptyRect(box, 0xff000000, 0xff000000);
		}
		snprintf(text, sizeof(text), format, c.charges);
		const long w = (long)font.width(text) + 4;
		font.render(text, x - w / 2, y + size + 2, w, (long)font.height() + 2, 0xffffd060, false, 2);
	}
}

void DrawResupplyOnTacMap(GameTacMap* tacMap)
{
	if (!tacMap || !Active() || CrateCount(g_state) == 0)
		return;
	const long home = Team::home ? Team::home->getId() : 0;
	for (const Crate& c : g_state.crates) {
		if (c.team < 0 || c.team != home)
			continue;
		Stuff::Vector3D world(c.x, c.y, 0.0f);
		gos_VERTEX v;
		tacMap->worldToTacMap(world, v);
		GUI_RECT r = {(long)v.x - 2, (long)v.y - 2, (long)v.x + 3, (long)v.y + 3};
		drawRect(r, 0xffffb020);
	}
}

}  // namespace coop
