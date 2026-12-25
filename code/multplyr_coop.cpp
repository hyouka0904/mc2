// SPDX-License-Identifier: GPL-3.0-only
// The new LAN modes' part of the MultiPlayer class (ROADMAP M2): players
// share their preparation (NetLoadout) so the teammate panel can show it.
// The original multiplayer game never sends or reads these messages.
#include "coop/coopmission.h"
#include "coop/fog.h"
#include "coop/run_game.h"
#include "coop/versus_game.h"
#include "coop/resupply_game.h"
#include "gos_env.h"
#include"mclib.h"
#include"multplyr.h"
#include"multplyr_wire.h"
#include"logisticsdata.h"
#include"logisticsmech.h"
#include"logisticspilot.h"
#include"mover.h"
#include"mission.h"
#include"missiongui.h"
#include"objective.h"
#include"team.h"

#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>

#define HOST_NETPLAYER_ID	((NETPLAYER)1)		// as HOST_NETPLAYER in multplyr.cpp

// each player's drop, by commander id (type 0: nothing received yet)
static NetLoadout teamLoadouts[MAX_MC_PLAYERS];

//---------------------------------------------------------------------------
// The local player's drop, as the logistics screens have it now.

static void BuildLocalLoadout (MultiPlayer* mp, NetLoadout& out) {

	memset(&out, 0, sizeof(out));
	out.type = MCMSG_LOADOUT;
	out.commanderID = (char)mp->commanderID;
	MC2Player* me = mp->getPlayerInfo(mp->commanderID);
	out.ready = (me && me->ready) ? 1 : 0;
	if (!mp->localPreparationCurrent || !LogisticsData::instance) {
		// not prepared for this map and budget yet: what the logistics
		// data holds belongs to another map or budget
		out.budgetLeft = me ? me->cBills : 0;
		return;
	}
	out.budgetLeft = LogisticsData::instance->getCBills();
	out.dropWeight = LogisticsData::instance->getCurrentDropWeight();
	EList<LogisticsMech*, LogisticsMech*> force;
	LogisticsData::instance->getForceGroup(force);
	for (auto iter = force.Begin(); !iter.IsDone() && out.numMechs < NET_LOADOUT_MAX_MECHS; iter++) {
		LogisticsMech* mech = *iter;
		NetLoadoutMech& m = out.mechs[out.numMechs++];
		strncpy(m.variantName, mech->getName(), sizeof(m.variantName) - 1);
		if (mech->getPilot())
			strncpy(m.pilotName, mech->getPilot()->getName(), sizeof(m.pilotName) - 1);
		m.chassisNameID = (int)mech->getChassisName();
		m.cost = mech->getCost();
		const int tons = (int)(mech->getMaxWeight() + 0.5f);
		m.tonnage = (unsigned char)(tons < 0 ? 0 : (tons > 255 ? 255 : tons));
		const long count = mech->getComponentCount();
		if (count > 0 && count <= 256) {
			long list[256];
			long got = count;
			mech->getComponents(got, list);
			if (got > NET_LOADOUT_MAX_COMPONENTS)
				got = NET_LOADOUT_MAX_COMPONENTS;
			for (long i = 0; i < got; i++)
				m.components[i] = (unsigned char)list[i];
			m.numComponents = (unsigned char)got;
		}
	}
}

//---------------------------------------------------------------------------
// Called from syncLobbyState (every 0.1 s in the room and preparation): sends
// the local drop when it changed. Teammates see it within a second.

void MultiPlayer::sendLoadoutIfChanged (void) {

	// syncLobbyState only runs in the room and its preparation screens
	if (!IsNewGameMode(missionSettings) || (commanderID < 0) || missionSettings.inProgress)
		return;
	NetLoadout now;
	BuildLocalLoadout(this, now);
	if (memcmp(&now, &teamLoadouts[commanderID], sizeof(now)) == 0)
		return;
	if (iAmHost)
		handleLoadout(HOST_NETPLAYER_ID, (const unsigned char*)&now, sizeof(now));
	else {
		memcpy(&teamLoadouts[commanderID], &now, sizeof(now)); // compared bytewise
		sendMessage(MCGROUP_SERVER, &now, sizeof(now), true);
	}
}

//---------------------------------------------------------------------------

void MultiPlayer::handleLoadout (NETPLAYER sender, const unsigned char* data, int size) {

	if (!IsNewGameMode(missionSettings) || (size < (int)sizeof(NetLoadout)))
		return;
	NetLoadout msg;
	memcpy(&msg, data, sizeof(msg));
	if (msg.numMechs > NET_LOADOUT_MAX_MECHS)
		msg.numMechs = NET_LOADOUT_MAX_MECHS;
	for (int i = 0; i < NET_LOADOUT_MAX_MECHS; i++) {
		NetLoadoutMech& m = msg.mechs[i];
		m.variantName[sizeof(m.variantName) - 1] = 0;
		m.pilotName[sizeof(m.pilotName) - 1] = 0;
		if (m.numComponents > NET_LOADOUT_MAX_COMPONENTS)
			m.numComponents = NET_LOADOUT_MAX_COMPONENTS;
	}
	if (iAmHost) {
		// a client may only speak for itself
		const long cid = (sender == HOST_NETPLAYER_ID) ? commanderID : findPlayer(sender);
		if ((cid < 0) || (cid >= MAX_MC_PLAYERS))
			return;
		msg.commanderID = (char)cid;
		memcpy(&teamLoadouts[cid], &msg, sizeof(msg));
		sendMessage(0, &msg, sizeof(msg), true);
	}
	else {
		if ((msg.commanderID < 0) || (msg.commanderID >= MAX_MC_PLAYERS) || (msg.commanderID == commanderID))
			return;
		memcpy(&teamLoadouts[(int)msg.commanderID], &msg, sizeof(msg));
	}
	printf("[coop] loadout of commander %d: %d mechs, %d tons, %d C-Bills left\n",
		(int)msg.commanderID, (int)msg.numMechs, msg.dropWeight, msg.budgetLeft);
	fflush(stdout);
}

//---------------------------------------------------------------------------

void MultiPlayer::clearLoadouts (long cid) {

	if ((cid >= 0) && (cid < MAX_MC_PLAYERS))
		memset(&teamLoadouts[cid], 0, sizeof(NetLoadout));
	else if (cid < 0)
		memset(teamLoadouts, 0, sizeof(teamLoadouts));
}

const NetLoadout* MultiPlayer::getLoadout (long cid) {

	if ((cid < 0) || (cid >= MAX_MC_PLAYERS) || (teamLoadouts[cid].type != MCMSG_LOADOUT))
		return(NULL);
	return(&teamLoadouts[cid]);
}

//---------------------------------------------------------------------------
// M2 S3: ammo of every unit, host -> all once a second in the new modes, so
// a resupply on the host shows on every machine (shots already match: the
// clients replay the host's weapon fire).

void MultiPlayer::sendAmmoUpdate (void) {

	if (!iAmHost)
		return;
	static unsigned char buffer[sizeof(NetAmmoUpdate) + MAX_MULTIPLAYER_MOVERS * sizeof(NetAmmoEntry)];
	NetAmmoUpdate* hdr = (NetAmmoUpdate*)buffer;
	NetAmmoEntry* entries = (NetAmmoEntry*)(buffer + sizeof(NetAmmoUpdate));
	hdr->type = MCMSG_AMMO_UPDATE;
	hdr->numEntries = 0;
	// Only units whose ammo changed since the last message, and everyone
	// every 10 seconds (and at the start of each mission)
	static NetAmmoEntry lastSent[MAX_MULTIPLAYER_MOVERS];
	static float lastFull = -1.0f;
	bool full = (lastFull < 0.0f) || (scenarioTime < lastFull) || (scenarioTime - lastFull >= 10.0f);
	if (full)
		lastFull = scenarioTime;
	for (long i = 0; i < MAX_MULTIPLAYER_MOVERS && hdr->numEntries < 255; i++) {
		MoverPtr mover = moverRoster[i];
		if (!mover || !mover->getExists() || (mover->getNumAmmoTypes() <= 0))
			continue;
		NetAmmoEntry e;
		memset(&e, 0, sizeof(e));
		e.index = (unsigned char)i;
		long types = mover->getNumAmmoTypes();
		if (types > NET_AMMO_TYPES)
			types = NET_AMMO_TYPES;
		e.numTypes = (unsigned char)types;
		for (long t = 0; t < types; t++) {
			long amount = mover->getAmmoTypeTotal(t);
			e.amount[t] = (unsigned short)(amount < 0 ? 0 : (amount > 65535 ? 65535 : amount));
		}
		if (!full && (memcmp(&e, &lastSent[i], sizeof(e)) == 0))
			continue;
		memcpy(&lastSent[i], &e, sizeof(e)); // compared bytewise
		entries[hdr->numEntries++] = e;
	}
	if (hdr->numEntries)
		sendMessage(0, buffer, (int)(sizeof(NetAmmoUpdate) + hdr->numEntries * sizeof(NetAmmoEntry)), true);
}

void MultiPlayer::handleAmmoUpdate (NETPLAYER sender, const unsigned char* data, int size) {

	if (!IsNewGameMode(missionSettings) || (size < (int)sizeof(NetAmmoUpdate)))
		return;
	NetAmmoUpdate hdr;
	memcpy(&hdr, data, sizeof(hdr));
	if (size < (int)(sizeof(NetAmmoUpdate) + hdr.numEntries * sizeof(NetAmmoEntry)))
		return;
	for (int n = 0; n < hdr.numEntries; n++) {
		NetAmmoEntry e;
		memcpy(&e, data + sizeof(NetAmmoUpdate) + n * sizeof(NetAmmoEntry), sizeof(e));
		if (e.index >= MAX_MULTIPLAYER_MOVERS)
			continue;
		MoverPtr mover = moverRoster[e.index];
		if (!mover || !mover->getExists())
			continue;
		long types = (e.numTypes < mover->getNumAmmoTypes()) ? e.numTypes : mover->getNumAmmoTypes();
		if (types > NET_AMMO_TYPES)
			types = NET_AMMO_TYPES;
		for (long t = 0; t < types; t++)
			if (mover->getAmmoTypeTotal(t) != (long)e.amount[t])
				mover->setAmmoTypeTotal(t, e.amount[t]);
	}
}

//---------------------------------------------------------------------------
// M3 C4: the co-op results (objectives done, damage taken), host -> all at
// the end of a co-op mission, before the end message.

void MultiPlayer::sendCoopResult (bool success) {

	coop::CoopResult result;
	memset(&result, 0, sizeof(result));
	if (!iAmHost || !coop::CoopMissionActive()) {
		coop::SetCoopResult(result);
		return;
	}
	coop::BuildCoopResult(success, result);
	coop::SetCoopResult(result);
	if (coop::IsRogueMode(missionSettings.gameMode))
		reportRunLevel(result.success, result.optionalDone);
	NetCoopResult msg;
	memset(&msg, 0, sizeof(msg));
	msg.type = MCMSG_COOP_RESULT;
	msg.success = result.success ? 1 : 0;
	msg.primaryDone = (unsigned char)result.primaryDone;
	msg.primaryTotal = (unsigned char)result.primaryTotal;
	msg.optionalDone = (unsigned char)result.optionalDone;
	msg.optionalTotal = (unsigned char)result.optionalTotal;
	for (int i = 0; i < 8; i++)
		msg.damage[i] = result.damage[i];
	printf("[coop] result: %s, objectives %d/%d, optional %d/%d, rating %c\n", result.success ? "success" : "failed",
		   result.primaryDone, result.primaryTotal, result.optionalDone, result.optionalTotal, coop::CoopRating(result));
	fflush(stdout);
	sendMessage(0, &msg, sizeof(msg), true);
}

void MultiPlayer::handleCoopResult (NETPLAYER sender, const unsigned char* data, int size) {

	if (size < (int)sizeof(NetCoopResult))
		return;
	NetCoopResult msg;
	memcpy(&msg, data, sizeof(msg));
	coop::CoopResult result;
	memset(&result, 0, sizeof(result));
	result.valid = true;
	result.success = msg.success != 0;
	result.primaryDone = msg.primaryDone;
	result.primaryTotal = msg.primaryTotal;
	result.optionalDone = msg.optionalDone;
	result.optionalTotal = msg.optionalTotal;
	for (int i = 0; i < 8; i++)
		result.damage[i] = msg.damage[i];
	coop::SetCoopResult(result);
	printf("[coop] result: %s, objectives %d/%d, optional %d/%d, rating %c\n", result.success ? "success" : "failed",
		   result.primaryDone, result.primaryTotal, result.optionalDone, result.optionalTotal, coop::CoopRating(result));
	fflush(stdout);
}

//---------------------------------------------------------------------------
// The objectives of every team that has some (the host's team, and in
// versus the other side's too), host -> all in the new modes, whenever one
// changes and every 5 seconds. Only the host judges them (the clients' view
// of the world lags, and judging there finished objectives at other times
// on each machine); the clients take its word for their own team
// (CObjective::hostDecides).

void MultiPlayer::sendObjectives (void) {

	if (!iAmHost || !Team::home)
		return;
	static NetObjectives lastSent[MAX_TEAMS];
	static float lastTime[MAX_TEAMS] = {-1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f};
	for (long t = 0; t < MAX_TEAMS; t++) {
		Team* team = Team::teams[t];
		if (!team || (t == coop::kEnemyTeam) || ((team != Team::home) && (team->objectives.Count() == 0)))
			continue;
		// judge the objectives (activations too) once a frame, then report changes
		team->objectives.Status();
		NetObjectives msg;
		memset(&msg, 0, sizeof(msg));
		msg.type = MCMSG_OBJECTIVES;
		msg.team = (unsigned char)t;
		long n = 0;
		for (CObjectives::EIterator it = team->objectives.Begin(); !it.IsDone() && (n < NET_MAX_OBJECTIVES); it++, n++) {
			CObjective* o = *it;
			msg.o[n].active = o->IsActive() ? 1 : 0;
			msg.o[n].resolved = o->IsResolved() ? 1 : 0;
			msg.o[n].status = o->IsResolved() ? (unsigned char)o->ResolvedStatus() : 0;
		}
		msg.count = (unsigned char)n;
		const bool changed = memcmp(&msg, &lastSent[t], sizeof(msg)) != 0;
		if (!changed && (lastTime[t] >= 0.0f) && (scenarioTime >= lastTime[t]) && (scenarioTime - lastTime[t] < 5.0f))
			continue;
		memcpy(&lastSent[t], &msg, sizeof(msg));
		lastTime[t] = scenarioTime;
		sendMessage(0, &msg, sizeof(msg), true);
	}
}

void MultiPlayer::handleObjectives (NETPLAYER sender, const unsigned char* data, int size) {

	// A late message can arrive after the mission ended (results screen): nothing to update.
	if ((size < (int)sizeof(NetObjectives)) || !Team::home || !CObjective::hostDecides || !mission ||
		!mission->isActive() || !mission->missionInterface)
		return;
	NetObjectives msg;
	memcpy(&msg, data, sizeof(msg));
	if (msg.team != Team::home->getId())
		return;
	long n = 0;
	for (CObjectives::EIterator it = Team::home->objectives.Begin(); !it.IsDone() && (n < msg.count); it++, n++) {
		CObjective* o = *it;
		if (msg.o[n].active && !o->IsActive()) {
			o->IsActive(true);
			o->ActivationTime(mission->actualTime);
			mission->missionInterface->showObjectives(true);
		}
		if (msg.o[n].resolved)
			o->ApplyHostStatus((objective_status_type)msg.o[n].status);
	}
}

//---------------------------------------------------------------------------
// Fog of war (M4 G9): the host's explored rows; see code/coop/fog.h.

void MultiPlayer::sendFog (void) {

	if (!isServer())
		return;
	NetFogRows msg;
	while (coop::FogNextRows(msg))
		sendMessage(0, &msg, sizeof(msg), true);
}

void MultiPlayer::handleFog (NETPLAYER sender, const unsigned char* data, int size) {

	if (size < (int)sizeof(NetFogRows))
		return;
	NetFogRows msg;
	memcpy(&msg, data, sizeof(msg));
	coop::FogApplyRows(msg);
}

//---------------------------------------------------------------------------
// Versus (M7): the host's points and victory bars; see code/coop/versus_game.h.

void MultiPlayer::sendVersus (void) {

	if (!iAmHost)
		return;
	NetVersus msg;
	if (coop::VersusNext(msg))
		sendMessage(0, &msg, sizeof(msg), true);
}

void MultiPlayer::handleVersus (NETPLAYER sender, const unsigned char* data, int size) {

	if ((size < (int)sizeof(NetVersus)) || !mission || !mission->isActive())
		return;
	NetVersus msg;
	memcpy(&msg, data, sizeof(msg));
	coop::VersusApply(msg);
}

//---------------------------------------------------------------------------
// Supply crates (M2 S3): the host's crates and cooldowns; see
// code/coop/resupply_game.h.

void MultiPlayer::sendResupply (void) {

	if (!iAmHost)
		return;
	NetResupply msg;
	if (coop::ResupplyNext(msg))
		sendMessage(0, &msg, sizeof(msg), true);
}

void MultiPlayer::handleResupply (NETPLAYER sender, const unsigned char* data, int size) {

	if ((size < (int)sizeof(NetResupply)) || !mission || !mission->isActive())
		return;
	NetResupply msg;
	memcpy(&msg, data, sizeof(msg));
	coop::ResupplyApply(msg);
}

void MultiPlayer::sendResupplyCall (float x, float y) {

	NetResupplyCall msg;
	memset(&msg, 0, sizeof(msg));
	msg.type = MCMSG_RESUPPLY_CALL;
	msg.commanderID = (signed char)commanderID;
	msg.x = x;
	msg.y = y;
	sendMessage(MCGROUP_SERVER, &msg, sizeof(msg), true);
}

void MultiPlayer::handleResupplyCall (NETPLAYER sender, const unsigned char* data, int size) {

	if ((size < (int)sizeof(NetResupplyCall)) || !mission || !mission->isActive())
		return;
	NetResupplyCall msg;
	memcpy(&msg, data, sizeof(msg));
	// a player calls for itself only
	const long cid = findPlayer(sender);
	if ((cid < 0) || (cid != msg.commanderID))
		return;
	coop::ResupplyCall(cid, msg.x, msg.y);
}

//---------------------------------------------------------------------------
// Roguelike runs (M6, code/coop/run_game.h): the host moves its run on when
// a level ends and tells everybody where the run stands.

// A 'Mech's health: what is left of its armor and internal structure.
static float MechHealth (MoverPtr mover) {

	float cur = 0.0f, max = 0.0f;
	for (long i = 0; i < mover->numBodyLocations; i++) {
		cur += mover->body[i].curInternalStructure;
		max += mover->body[i].maxInternalStructure;
	}
	for (long i = 0; i < mover->numArmorLocations; i++) {
		cur += mover->armor[i].curArmor;
		max += mover->armor[i].maxArmor;
	}
	if (max <= 0.0f)
		return 1.0f;
	const float h = cur / max;
	return h < 0.0f ? 0.0f : (h > 1.0f ? 1.0f : h);
}

// A player's name in the run: the name, and a number after it when an
// earlier commander in the room has the same one (two "Unnamed Player"s
// keep their own C-Bills).
void MultiPlayer::runPlayerName (long commanderID, char* out, int size) {

	const char* name = playerInfo[commanderID].name;
	int same = 0;
	for (long cid = 0; cid < commanderID; cid++)
		if (playerInfo[cid].player && !strcmp(playerInfo[cid].name, name))
			same++;
	if (same)
		snprintf(out, size, "%.27s %d", name, same + 1);
	else
		snprintf(out, size, "%s", name);
}

void MultiPlayer::reportRunLevel (bool success, int optionalDone) {

	coop::RunReport report;
	report.success = success;
	report.optionalDone = optionalDone;
	char names[coop::kRunPlayers][32];
	for (long cid = 0; cid < MAX_MC_PLAYERS && report.numPlayers < coop::kRunPlayers; cid++) {
		const MC2Player& info = playerInfo[cid];
		if (!info.player || !info.name[0])
			continue;
		runPlayerName(cid, names[report.numPlayers], sizeof(names[0]));
		coop::RunPlayerReport& r = report.players[report.numPlayers];
		r.name = names[report.numPlayers++];
		const NetLoadout* drop = getLoadout(cid);
		r.left = drop ? drop->budgetLeft : 0;
		r.kills = info.kills;
		double value = 0.0, damage = 0.0;
		for (long i = 0; i < MAX_MULTIPLAYER_MOVERS; i++) {
			MoverPtr mover = moverRoster[i];
			if (!mover || (mover->getObjectClass() != BATTLEMECH) || (mover->getCommanderId() != cid))
				continue;
			if (!mover->getExists() || mover->isDestroyed() || mover->isDisabled()) {
				r.mechsLost++;
				continue;
			}
			const float health = MechHealth(mover);
			value += (double)mover->getCBills() * health;
			damage += (double)mover->getCBills() * (1.0f - health);
		}
		r.mechValue = (int)value;
		r.damageValue = (int)damage;
		printf("[run] %s: %d left, 'Mechs worth %d (damage %d), %d kills, %d lost\n", r.name, r.left, r.mechValue,
			   r.damageValue, r.kills, r.mechsLost);
	}
	fflush(stdout);
	coop::RunHostLevelEnded((int)missionSettings.gameMode, report);
	sendRunState(true);
}

void MultiPlayer::sendRunState (bool force) {

	if (!iAmHost || !coop::IsRogueMode(missionSettings.gameMode))
		return;
	const int mode = (int)missionSettings.gameMode;
	// R5: an install goes with its 'Mech: drop those whose slot changed
	for (long i = 0; i < MAX_MC_PLAYERS; i++) {
		if (!IsHumanPlayer(playerInfo[i]) || teamLoadouts[i].commanderID != (char)i)
			continue;
		const char* variants[NET_LOADOUT_MAX_MECHS];
		const int n = teamLoadouts[i].numMechs < NET_LOADOUT_MAX_MECHS ? teamLoadouts[i].numMechs : NET_LOADOUT_MAX_MECHS;
		for (int m = 0; m < n; m++)
			variants[m] = teamLoadouts[i].mechs[m].variantName;
		char name[32];
		runPlayerName(i, name, sizeof(name));
		coop::RunHostCheckInstalls(mode, name, variants, n);
	}
	const coop::RunState& run = coop::HostRun(mode);
	coop::RunSetView(run);
	NetRunState msg;
	memset(&msg, 0, sizeof(msg));
	msg.type = MCMSG_RUN;
	msg.mode = (unsigned char)run.mode;
	msg.level = (unsigned char)run.level;
	msg.levels = (unsigned char)coop::Rules().levels;
	msg.over = run.over ? 1 : 0;
	msg.won = run.won ? 1 : 0;
	msg.lastLevel = (unsigned char)run.lastLevel;
	msg.numCurses = (unsigned char)run.numCurses;
	memcpy(msg.curses, run.curses, sizeof(msg.curses));
	memcpy(msg.blessings, run.blessings, sizeof(msg.blessings));
	msg.choosing = run.choosing ? 1 : 0;
	memcpy(msg.offerCurse, run.offerCurse, sizeof(msg.offerCurse));
	memcpy(msg.offerBless, run.offerBless, sizeof(msg.offerBless));
	msg.seed = run.seed;
	msg.numPlayers = (unsigned char)(run.numPlayers < NET_RUN_PLAYERS ? run.numPlayers : NET_RUN_PLAYERS);
	for (int i = 0; i < msg.numPlayers; i++) {
		snprintf(msg.players[i].name, sizeof(msg.players[i].name), "%s", run.players[i].name);
		msg.players[i].money = run.players[i].money;
		msg.players[i].kills = (short)run.players[i].kills;
		msg.players[i].lost = (short)run.players[i].lost;
		msg.players[i].unlocked = run.players[i].unlocked;
		msg.players[i].modSpent = run.players[i].modSpent;
		memcpy(msg.players[i].installs, run.players[i].installs, sizeof(msg.players[i].installs));
		msg.players[i].rerolls = run.players[i].rerolls;
	}
	static NetRunState lastSent;
	static double lastTime = -100.0;
	const double now = (double)SDL_GetTicks() / 1000.0;
	if (!force && (memcmp(&msg, &lastSent, sizeof(msg)) == 0) && (now - lastTime < 3.0))
		return;
	memcpy(&lastSent, &msg, sizeof(msg));
	lastTime = now;
	sendMessage(0, &msg, sizeof(msg), true);
}

void MultiPlayer::handleRunState (NETPLAYER sender, const unsigned char* data, int size) {

	if (size < (int)sizeof(NetRunState))
		return;
	NetRunState msg;
	memcpy(&msg, data, sizeof(msg));
	coop::RunState run;
	run.mode = msg.mode;
	run.seed = msg.seed;
	run.level = msg.level;
	run.over = msg.over != 0;
	run.won = msg.won != 0;
	run.lastLevel = msg.lastLevel;
	run.numCurses = msg.numCurses < coop::kRunMaxPicks ? msg.numCurses : coop::kRunMaxPicks;
	memcpy(run.curses, msg.curses, sizeof(run.curses));
	memcpy(run.blessings, msg.blessings, sizeof(run.blessings));
	run.choosing = msg.choosing != 0;
	memcpy(run.offerCurse, msg.offerCurse, sizeof(run.offerCurse));
	memcpy(run.offerBless, msg.offerBless, sizeof(run.offerBless));
	run.numPlayers = msg.numPlayers < coop::kRunPlayers ? msg.numPlayers : coop::kRunPlayers;
	for (int i = 0; i < run.numPlayers; i++) {
		snprintf(run.players[i].name, sizeof(run.players[i].name), "%.31s", msg.players[i].name);
		run.players[i].money = msg.players[i].money;
		run.players[i].kills = msg.players[i].kills;
		run.players[i].lost = msg.players[i].lost;
		run.players[i].unlocked = msg.players[i].unlocked;
		run.players[i].modSpent = msg.players[i].modSpent;
		memcpy(run.players[i].installs, msg.players[i].installs, sizeof(run.players[i].installs));
		run.players[i].rerolls = msg.players[i].rerolls <= coop::kRunMaxRerolls ? msg.players[i].rerolls : 0;
	}
	const coop::RunState* before = coop::RunView(run.mode);
	if (!before || (before->level != run.level) || (before->numCurses != run.numCurses) || (before->choosing != run.choosing)) {
		printf("[run] host's run: level %d, %d curses%s\n", run.level, run.numCurses, run.choosing ? ", choosing" : "");
		fflush(stdout);
	}
	coop::RunSetView(run);
}

//---------------------------------------------------------------------------
// M6 R5: mods. A player asks; only the host changes the run (and the money).

bool MultiPlayer::requestRunMod (int action, int slot, int mod) {

	if (!coop::IsRogueMode(missionSettings.gameMode) || missionSettings.inProgress || (commanderID < 0))
		return false;
	NetRunMod msg;
	msg.type = MCMSG_RUN_MOD;
	msg.action = (unsigned char)action;
	msg.slot = (unsigned char)slot;
	msg.mod = (unsigned char)(mod < 0 ? 255 : mod);
	if (iAmHost) {
		handleRunMod(HOST_NETPLAYER_ID, (const unsigned char*)&msg, sizeof(msg));
		return true;
	}
	sendMessage(MCGROUP_SERVER, &msg, sizeof(msg), true);
	return true;
}

void MultiPlayer::handleRunMod (NETPLAYER sender, const unsigned char* data, int size) {

	if (!iAmHost || (size < (int)sizeof(NetRunMod)) || missionSettings.inProgress)
		return;
	NetRunMod msg;
	memcpy(&msg, data, sizeof(msg));
	const long cid = (sender == HOST_NETPLAYER_ID) ? commanderID : findPlayer(sender);
	if ((cid < 0) || (cid >= MAX_MC_PLAYERS) || !IsHumanPlayer(playerInfo[cid]))
		return;
	const int mod = msg.mod == 255 ? -1 : msg.mod;
	const char* variant = nullptr;
	if (msg.action == RUN_MOD_INSTALL) {
		// the 'Mech in that slot as the host last heard of the player's drop
		const NetLoadout& drop = teamLoadouts[cid];
		if ((drop.commanderID != (char)cid) || (msg.slot >= drop.numMechs) || (msg.slot >= NET_LOADOUT_MAX_MECHS))
			return;
		variant = drop.mechs[msg.slot].variantName;
	}
	const NetLoadout& drop = teamLoadouts[cid];
	const int spare = ((drop.commanderID == (char)cid) && drop.numMechs > 0) ? drop.budgetLeft : -1;
	char name[32];
	runPlayerName(cid, name, sizeof(name));
	const bool done = msg.action == RUN_MOD_REROLL
		? coop::RunHostReroll((int)missionSettings.gameMode, name, spare)
		: coop::RunHostMod((int)missionSettings.gameMode, name, msg.action, msg.slot, mod, variant, spare);
	if (done) {
		applyNewModeRules();	// the player's C-Bills less the fee
		sendRunState(true);
	}
}

// MC2_RUN_MOD=1 (bot tests): unlock the level's first mod, then fit it on the
// first 'Mech once the drop has one. MC2_RUN_MOD=2 rerolls the shop first. Runs in the room and its preparation
// screens, after the drop went to the host (the same ordered channel).
void MultiPlayer::runModBot (void) {

	const char* env = gos_Env(GosEnv::RUN_MOD);
	if (!env || (env[0] != '1' && env[0] != '2') || !coop::IsRogueMode(missionSettings.gameMode) || missionSettings.inProgress ||
		(commanderID < 0))
		return;
	const coop::RunState* run = coop::RunView((int)missionSettings.gameMode);
	if (!run)
		return;
	char name[32];
	runPlayerName(commanderID, name, sizeof(name));
	const coop::RunPlayer* me = nullptr;
	for (int i = 0; i < run->numPlayers; i++)
		if (!strcmp(run->players[i].name, name))
			me = &run->players[i];
	if (!me)
		return;
	int offers[3];
	coop::RunPlayerModOffers(*run, (int)(me - run->players), offers);
	const int mod = offers[0];
	if (mod < 0)
		return;
	int action = -1;
	// MC2_RUN_MOD=2: reroll the shop once first (R3)
	if (env[0] == '2' && me->rerolls == 0)
		action = RUN_MOD_REROLL;
	else if (!((me->unlocked >> mod) & 1))
		action = RUN_MOD_UNLOCK;
	else if ((me->installs[0] != mod + 1) && (teamLoadouts[commanderID].numMechs > 0))
		action = RUN_MOD_INSTALL;
	// a new request at once (the drop may be ready soon), the same one again after a second
	static int lastAction = -1;
	static double lastTime = 0.0;
	const double now = (double)SDL_GetTicks() / 1000.0;
	if ((action < 0) || ((action == lastAction) && (now - lastTime < 1.0)))
		return;
	lastAction = action;
	lastTime = now;
	requestRunMod(action, 0, mod);
}
