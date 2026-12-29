// SPDX-License-Identifier: GPL-3.0-only
// F14: a player who lost the connection to the host comes back to the
// running mission (doc/en/dev/multiplayer.md, "Coming back").
//
// The host keeps the player's slot (playerInfo leftSession, its AI drives
// their units) and the token it gave them at join. A join request with that
// token while the mission runs gets the slot back: the host sends the
// player what the original load handshake carried (settings, players,
// commandersToLoad and every force), the player loads the mission as usual
// while the others keep playing, and once loaded the host sends a picture
// of the world over a few frames (MCMSG_REJOIN). Then the player commands
// their units again.
#include "multplyr.h"
extern bool FromMP;
#include "multplyr_wire.h"
#include "mprejoin.h"

#include "mclib.h"
#include "bldng.h"
#include "controlgui.h"
#include "mech.h"
#include "comndr.h"
#include "mission.h"
#include "mover.h"
#include "objective.h"
#include "objmgr.h"
#include "team.h"
#include "turret.h"
#include "warrior.h"
#include "../res/resource.h"
#include "net/gos_net.h"

#include <cstdio>
#include <cstring>

extern float scenarioTime;
extern MoverPtr BringInReinforcement (long vehicleID, long rosterIndex, long commanderID, Stuff::Vector3D pos, bool exists);

namespace {

// Units per REJOIN_UNITS message: the snapshot of a big battle takes a few
// frames instead of one large burst.
const long kUnitsPerMessage = 24;
const long kObjectsPerMessage = 256;

// Bytes of a rejoin message: header, then count records of T.
template <typename T>
long RejoinSize(long count) {
	return((long)sizeof(NetRejoin) + count * (long)sizeof(T));
}

void SendRejoin(MultiPlayer* mp, NETPLAYER to, unsigned char subType, const void* records, long count, long recordSize) {
	static unsigned char buffer[sizeof(NetRejoin) + 64 * 1024];
	NetRejoin hdr;
	hdr.type = MCMSG_REJOIN;
	hdr.subType = subType;
	hdr.count = (unsigned short)count;
	hdr.missionTime = scenarioTime;
	const long bytes = count * recordSize;
	if ((long)sizeof(hdr) + bytes > (long)sizeof(buffer))
		return;
	memcpy(buffer, &hdr, sizeof(hdr));
	if (bytes > 0)
		memcpy(buffer + sizeof(hdr), records, bytes);
	mp->sendMessage(to, buffer, (int)(sizeof(hdr) + bytes), true);
}

unsigned short Sixteenths(float v) {
	if (v <= 0.0f)
		return(0);
	const float s = v * 16.0f + 0.5f;
	return((unsigned short)((s > 65535.0f) ? 65535.0f : s));
}

// The objectives of a team (the host evaluates its own team's only, so it
// sends them only to players on its team).
CObjectives* TeamObjectives(long team) {
	if ((team < 0) || (team >= MAX_TEAMS) || !Team::teams[team])
		return(NULL);
	return(&Team::teams[team]->objectives);
}

} // namespace

//***************************************************************************
// Host
//***************************************************************************

// The join request carried the slot's token: hand the slot back and send
// what the load handshake needs (multplyr.cpp checked the token).
void MultiPlayer::hostAcceptRejoin (NETPLAYER sender, long cid) {

	availableCIDs[cid] = false;
	rejoinStage[cid] = REJOIN_LOADING;
	rejoinCursor[cid] = 0;
	fprintf(stderr, "[net] commander %ld is coming back\n", cid);

	MCMSG_PlayerCID reply;
	reply.subType = 0;
	reply.commanderID = (char)cid;
	reply.rejoin = 1;
	reply.rejoinToken = rejoinTokens[cid];
	sendMessage(sender, &reply, sizeof(reply), true);

	MCMSG_MissionSettingsUpdate settings;
	memcpy(&settings.missionSettings, &missionSettings, sizeof(missionSettings));
	sendMessage(sender, &settings, sizeof(settings), true);
	for (long i = 0; i < MAX_MC_PLAYERS; i++) {
		if (!IsHumanPlayer(playerInfo[i]))
			continue;
		MCMSG_PlayerUpdate update;
		update.stage = 1;
		MC2Player info = playerInfo[i];
		if (i == cid)
			info.leftSession = false;	// the room screen would take it for a kick
		memcpy(&update.info, &info, sizeof(update.info));
		sendMessage(sender, &update, sizeof(update), true);
	}

	// The load handshake: commandersToLoad, every force in the order the
	// host added them (so the net roster comes out the same), then go.
	MCMSG_MissionSetup setup;
	setup.subType = 0;
	setup.randomSeed = randomSeed;
	memcpy(setup.commandersToLoad, commandersToLoad, sizeof(commandersToLoad));
	CompressedMech none;
	memset(&none, 0, sizeof(none));
	none.commanderID = (char)commanderID;
	memcpy(&setup.mechData, &none, sizeof(none));
	sendMessage(sender, &setup, sizeof(setup), true);
	for (long i = 0; i < MAX_MC_PLAYERS; i++) {
		if (!mechDataReceived[i])
			continue;
		long last = -1;
		for (long j = 0; j < 12; j++)
			if (mechData[i][j].objNumber > -1)
				last = j;
		setup.subType = 1;
		if (last < 0) {
			CompressedMech noMechs;
			memset(&noMechs, 0, sizeof(noMechs));
			noMechs.objNumber = -1;
			noMechs.lastMech = true;
			noMechs.commanderID = (char)i;
			memcpy(&setup.mechData, &noMechs, sizeof(noMechs));
			sendMessage(sender, &setup, sizeof(setup), true);
			continue;
		}
		for (long j = 0; j <= last; j++) {
			if (mechData[i][j].objNumber < 0)
				continue;
			CompressedMech mech = mechData[i][j];
			mech.commanderID = (char)i;
			mech.lastMech = (j == last);
			memcpy(&setup.mechData, &mech, sizeof(mech));
			sendMessage(sender, &setup, sizeof(setup), true);
		}
	}
	setup.subType = 6;
	memcpy(&setup.mechData, &none, sizeof(none));
	sendMessage(sender, &setup, sizeof(setup), true);
	if (net)
		net->flush();

	char format[256];
	char text[512];
	cLoadString(IDS_MP_PLAYER_REJOINING, format, 255);
	snprintf(text, sizeof(text), format, playerInfo[cid].name);
	addLocalChat(cid, text, true, false);
}

//---------------------------------------------------------------------------

void MultiPlayer::hostRejoinLoaded (long cid) {

	fprintf(stderr, "[net] commander %ld loaded the mission again\n", cid);
	rejoinStage[cid] = REJOIN_SENDING;
	rejoinCursor[cid] = 0;
}

//---------------------------------------------------------------------------
// Every frame on the host: the snapshot for players who loaded again,
// a part per frame. Cursor 0: BEGIN and the damaged objects; then units
// from roster index cursor-1 on; then objectives and DONE.

void MultiPlayer::updateRejoins (void) {

	for (long cid = 0; cid < MAX_MC_PLAYERS; cid++) {
		if (rejoinStage[cid] != REJOIN_SENDING)
			continue;
		const NETPLAYER to = playerInfo[cid].player;
		if (!to) {
			rejoinStage[cid] = REJOIN_NONE;
			continue;
		}
		long& cursor = rejoinCursor[cid];
		if (cursor == 0) {
			// which slots hold a unit, and the reinforcements to bring in
			struct {
				NetRejoinRoster roster;
				NetRejoinUnit spawns[MAX_MULTIPLAYER_MOVERS];
			} begin;
			memset(&begin, 0, sizeof(begin));
			long numSpawns = 0;
			for (long i = 0; i < MAX_MULTIPLAYER_MOVERS; i++) {
				MoverPtr mover = moverRoster[i];
				if (!mover)
					continue;
				begin.roster.present[i >> 3] |= (unsigned char)(1 << (i & 7));
				if (rosterSpawn[i] < 0)
					continue;
				NetRejoinUnit& u = begin.spawns[numSpawns++];
				u.index = (unsigned char)i;
				u.commanderID = (char)mover->getCommanderId();
				u.spawnVehicle = rosterSpawn[i];
				u.pos[0] = mover->getPosition().x;
				u.pos[1] = mover->getPosition().y;
			}
			static unsigned char buffer[sizeof(begin)];
			memcpy(buffer, &begin.roster, sizeof(begin.roster));
			memcpy(buffer + sizeof(begin.roster), begin.spawns, numSpawns * sizeof(NetRejoinUnit));
			NetRejoin hdr;
			hdr.type = MCMSG_REJOIN;
			hdr.subType = REJOIN_BEGIN;
			hdr.count = (unsigned short)numSpawns;
			hdr.missionTime = scenarioTime;
			static unsigned char msg[sizeof(NetRejoin) + sizeof(begin)];
			memcpy(msg, &hdr, sizeof(hdr));
			const long bytes = (long)sizeof(begin.roster) + numSpawns * (long)sizeof(NetRejoinUnit);
			memcpy(msg + sizeof(hdr), buffer, bytes);
			sendMessage(to, msg, (int)(sizeof(hdr) + bytes), true);

			// damaged and destroyed buildings and turrets
			static NetRejoinObject objects[kObjectsPerMessage];
			long n = 0, total = 0;
			const long numBuildings = ObjectManager->getNumBuildings();
			const long numTurrets = ObjectManager->getNumTurrets();
			for (long k = 0; k < numBuildings + numTurrets; k++) {
				GameObjectPtr obj = (k < numBuildings) ? (GameObjectPtr)ObjectManager->getBuilding(k)
														: (GameObjectPtr)ObjectManager->getTurret(k - numBuildings);
				if (!obj || ((obj->getDamage() <= 0.0f) && !obj->isDestroyed()))
					continue;
				objects[n].partId = (int)obj->getPartId();
				objects[n].damage = obj->getDamage();
				objects[n].destroyed = obj->isDestroyed() ? 1 : 0;
				total++;
				if (++n == kObjectsPerMessage) {
					SendRejoin(this, to, REJOIN_OBJECTS, objects, n, sizeof(NetRejoinObject));
					n = 0;
				}
			}
			if (n)
				SendRejoin(this, to, REJOIN_OBJECTS, objects, n, sizeof(NetRejoinObject));
			fprintf(stderr, "[net] rejoin snapshot for commander %ld: %ld reinforcements, %ld objects\n",
					cid, numSpawns, total);
			cursor = 1;
			continue;
		}
		if (cursor <= MAX_MULTIPLAYER_MOVERS) {
			NetRejoinUnit units[kUnitsPerMessage];
			long n = 0;
			long i = cursor - 1;
			for (; (i < MAX_MULTIPLAYER_MOVERS) && (n < kUnitsPerMessage); i++) {
				MoverPtr mover = moverRoster[i];
				if (!mover)
					continue;
				NetRejoinUnit& u = units[n++];
				memset(&u, 0, sizeof(u));
				u.index = (unsigned char)i;
				u.commanderID = (char)mover->getCommanderId();
				u.spawnVehicle = rosterSpawn[i];
				u.pos[0] = mover->getPosition().x;
				u.pos[1] = mover->getPosition().y;
				u.rotation = mover->getRotation();
				u.wounds = mover->getPilot() ? mover->getPilot()->getWounds() : 0.0f;
				u.numBody = (unsigned char)((mover->numBodyLocations < NET_REJOIN_BODY) ? mover->numBodyLocations : NET_REJOIN_BODY);
				u.numArmor = (unsigned char)((mover->numArmorLocations < NET_REJOIN_ARMOR) ? mover->numArmorLocations : NET_REJOIN_ARMOR);
				for (long b = 0; b < u.numBody; b++) {
					u.internal[b] = Sixteenths(mover->body[b].curInternalStructure);
					if (mover->body[b].damageState == IS_DAMAGE_DESTROYED)
						u.bodyDestroyed |= (unsigned char)(1 << b);
					for (long c = 0; (c < MAX_CRITSPACES_PER_BODYLOCATION) && (c < 16); c++)
						if (mover->body[b].criticalSpaces[c].hit)
							u.critHit[b] |= (unsigned short)(1 << c);
				}
				for (long a = 0; a < u.numArmor; a++)
					u.armor[a] = Sixteenths(mover->armor[a].curArmor);
			}
			if (n)
				SendRejoin(this, to, REJOIN_UNITS, units, n, sizeof(NetRejoinUnit));
			cursor = i + 1;
			if (i < MAX_MULTIPLAYER_MOVERS)
				continue;
			cursor = MAX_MULTIPLAYER_MOVERS + 1;
		}
		// objectives (players on the host's team), then the player commands again
		CObjectives* objectives = (playerInfo[cid].team == playerInfo[commanderID].team)
									? TeamObjectives(playerInfo[cid].team) : NULL;
		if (objectives) {
			NetRejoinObjective list[256];
			long n = 0;
			for (CObjectives::EIterator it = objectives->Begin(); !it.IsDone() && (n < 256); it++, n++) {
				CObjective* o = *it;
				list[n].index = (unsigned char)n;
				list[n].active = o->IsActive() ? 1 : 0;
				list[n].resolved = o->IsResolved() ? 1 : 0;
				list[n].status = (unsigned char)o->ResolvedStatus();
				list[n].activationTime = o->ActivationTime();
			}
			SendRejoin(this, to, REJOIN_OBJECTIVES, list, n, sizeof(NetRejoinObjective));
		}
		SendRejoin(this, to, REJOIN_DONE, NULL, 0, 0);
		rejoinStage[cid] = REJOIN_NONE;
		playerInfo[cid].leftSession = false;
		lastFullUpdateTime = 0.0;	// every unit's state in the next update
		fprintf(stderr, "[net] commander %ld is back in command\n", cid);
		sendPlayerActionChat(0, playerInfo[cid].name, IDS_MP_PLAYER_REJOINED);
	}
}

//***************************************************************************
// Client
//***************************************************************************

// Until the snapshot begins, the updates of the running game have no world
// to go to (or would make units the snapshot makes in its own order).
bool MultiPlayer::rejoinDropsMessage (unsigned char type) const {

	if (!rejoinLoading)
		return(false);
	switch (type) {
		case MCMSG_MOVER_UPDATE:
		case MCMSG_TURRET_UPDATE:
		case MCMSG_MOVER_WEAPONFIRE_UPDATE:
		case MCMSG_TURRET_WEAPONFIRE_UPDATE:
		case MCMSG_MOVER_CRITICAL_UPDATE:
		case MCMSG_WEAPONHIT_UPDATE:
		case MCMSG_WORLD_UPDATE:
		case MCMSG_AMMO_UPDATE:
		case MCMSG_REINFORCEMENT:
		case MCMSG_PLAYER_ARTILLERY:
			return(true);
		default:
			return(false);
	}
}

//---------------------------------------------------------------------------

void MultiPlayer::rememberRejoinTicket (void) {

	if (iAmHost || !myRejoinToken || (commanderID < 0) || !sessionIPAddress[0])
		return;
	mprejoin::Ticket ticket;
	ticket.token = myRejoinToken;
	ticket.commanderID = (int)commanderID;
	strncpy(ticket.address, sessionIPAddress, sizeof(ticket.address) - 1);
	strncpy(ticket.sessionName, sessionName, sizeof(ticket.sessionName) - 1);
	mprejoin::Save(ticket);
}

//---------------------------------------------------------------------------

static void ApplyRejoinUnit (MultiPlayer* mp, const NetRejoinUnit& u) {

	MoverPtr mover = (u.index < MAX_MULTIPLAYER_MOVERS) ? mp->moverRoster[u.index] : NULL;
	if (!mover)
		return;
	// a 'Mech some player's recovery team took over
	if ((u.commanderID >= 0) && (u.commanderID < MAX_MC_PLAYERS) && (u.commanderID != mover->getCommanderId())
		&& Commander::commanders[u.commanderID] && Commander::commanders[u.commanderID]->team) {
		mission->tradeMover(mover, Commander::commanders[u.commanderID]->team->getId(), u.commanderID, NULL, NULL);
		fprintf(stderr, "[net] rejoin: unit %d now of commander %d\n", u.index, u.commanderID);
	}
	Stuff::Vector3D pos;
	pos.x = u.pos[0];
	pos.y = u.pos[1];
	pos.z = land->getTerrainElevation(pos);
	mover->setPosition(pos);
	mover->setLastValidPosition(pos);
	mover->setRotation(u.rotation);
	if (mover->getPilot())
		mover->getPilot()->setWounds(u.wounds);
	const bool mech = mover->getObjectClass() == BATTLEMECH;
	const long numBody = (u.numBody < mover->numBodyLocations) ? u.numBody : mover->numBodyLocations;
	for (long b = 0; b < numBody; b++) {
		// a lost arm or torso as on the host (the centre torso: the unit's
		// status says whether it is destroyed)
		if ((u.bodyDestroyed & (1 << b)) && (mover->body[b].damageState != IS_DAMAGE_DESTROYED)
			&& !(mech && (b == MECH_BODY_LOCATION_CTORSO)))
			mover->destroyBodyLocation(b);
		for (long c = 0; (c < MAX_CRITSPACES_PER_BODYLOCATION) && (c < 16); c++) {
			CriticalSpace& space = mover->body[b].criticalSpaces[c];
			if ((u.critHit[b] & (1 << c)) && !space.hit && (space.inventoryID != 255)) {
				space.hit = true;
				mover->hitInventoryItem(space.inventoryID);
			}
		}
		mover->body[b].curInternalStructure = u.internal[b] / 16.0f;
	}
	const long numArmor = (u.numArmor < mover->numArmorLocations) ? u.numArmor : mover->numArmorLocations;
	for (long a = 0; a < numArmor; a++)
		mover->armor[a].curArmor = u.armor[a] / 16.0f;
}

//---------------------------------------------------------------------------

void MultiPlayer::handleRejoin (NETPLAYER sender, const unsigned char* data, int size) {

	if (!rejoining || (size < (int)sizeof(NetRejoin)) || !mission || !ObjectManager)
		return;
	NetRejoin hdr;
	memcpy(&hdr, data, sizeof(hdr));
	const unsigned char* records = data + sizeof(NetRejoin);
	const long bytes = size - (long)sizeof(NetRejoin);
	switch (hdr.subType) {
		case REJOIN_BEGIN: {
			if (bytes < (long)sizeof(NetRejoinRoster) + hdr.count * (long)sizeof(NetRejoinUnit))
				return;
			NetRejoinRoster roster;
			memcpy(&roster, records, sizeof(roster));
			// the host's clock: timers, the extraction countdown, the log
			scenarioTime = hdr.missionTime;
			// units the host no longer has (a mission script removed them)
			long removed = 0;
			for (long i = 0; i < MAX_MULTIPLAYER_MOVERS; i++)
				if (moverRoster[i] && !(roster.present[i >> 3] & (1 << (i & 7)))) {
					mission->removeMover(moverRoster[i]);
					moverRoster[i] = NULL;
					removed++;
				}
			// the host's reinforcements, each in the host's slot
			long made = 0;
			for (long k = 0; k < hdr.count; k++) {
				NetRejoinUnit u;
				memcpy(&u, records + sizeof(roster) + k * sizeof(NetRejoinUnit), sizeof(u));
				if ((u.index >= MAX_MULTIPLAYER_MOVERS) || moverRoster[u.index] || (u.commanderID < 0)
					|| (u.commanderID >= MAX_MC_PLAYERS))
					continue;
				Stuff::Vector3D pos;
				pos.x = u.pos[0];
				pos.y = u.pos[1];
				pos.z = land->getTerrainElevation(pos);
				forcedRosterIndex = u.index;
				nextSpawnVehicle = u.spawnVehicle;
				BringInReinforcement(u.spawnVehicle, 255, u.commanderID, pos, true);
				forcedRosterIndex = -1;
				nextSpawnVehicle = -1;
				if (moverRoster[u.index])
					made++;
			}
			rejoinLoading = false;	// the game's updates apply from here on
			fprintf(stderr, "[net] rejoin: host time %.1f, %ld units removed, %ld reinforcements\n",
					hdr.missionTime, removed, made);
			break;
		}
		case REJOIN_OBJECTS:
			if (bytes < hdr.count * (long)sizeof(NetRejoinObject))
				return;
			for (long k = 0; k < hdr.count; k++) {
				NetRejoinObject o;
				memcpy(&o, records + k * sizeof(o), sizeof(o));
				GameObjectPtr obj = ObjectManager->findByPartId(o.partId);
				if (!obj || obj->isDestroyed())
					continue;
				const float missing = o.damage - obj->getDamage();
				if (missing <= 0.0f)
					continue;
				// a hit of the missing damage: a building destroyed on the
				// host falls here too, with its effects
				WeaponShotInfo shot;
				shot.init(0, -1, missing, 0, 0.0f);
				FromMP = true;
				obj->handleWeaponHit(&shot, false);
				FromMP = false;
			}
			break;
		case REJOIN_UNITS:
			if (bytes < hdr.count * (long)sizeof(NetRejoinUnit))
				return;
			for (long k = 0; k < hdr.count; k++) {
				NetRejoinUnit u;
				memcpy(&u, records + k * sizeof(u), sizeof(u));
				ApplyRejoinUnit(this, u);
			}
			break;
		case REJOIN_OBJECTIVES: {
			if (bytes < hdr.count * (long)sizeof(NetRejoinObjective))
				return;
			CObjectives* objectives = TeamObjectives(playerInfo[commanderID].team);
			if (!objectives)
				return;
			long n = 0;
			for (CObjectives::EIterator it = objectives->Begin(); !it.IsDone() && (n < hdr.count); it++, n++) {
				NetRejoinObjective o;
				memcpy(&o, records + n * sizeof(o), sizeof(o));
				CObjective* obj = *it;
				obj->IsActive(o.active != 0);
				obj->ActivationTime(o.activationTime);
				if (o.resolved && !obj->IsResolved())
					obj->Status((objective_status_type)o.status);
			}
			break;
		}
		case REJOIN_DONE: {
			rejoinSynced = true;
			rememberRejoinTicket();
			fprintf(stderr, "[net] rejoin: back in command at %.1f\n", hdr.missionTime);
			char text[256];
			cLoadString(IDS_MP_REJOIN_SYNCED, text, 255);
			addLocalChat(-1, text, true, false);
			break;
		}
		default:
			break;
	}
}
