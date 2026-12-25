// SPDX-License-Identifier: GPL-3.0-only
// LAN multiplayer wire formats that are not MCMSG_* classes: the discovery
// beacon and the in-mission sync records. Fixed-size fields, packed, little
// endian on every supported platform.
//
// Changing any structure here or in multplyr.h changes the wire format:
// bump MC2_NET_PROTOCOL_STAMP so older builds refuse to join instead of
// desyncing. unit_netlayout (code/netlayout.cpp) fails until you do.
#pragma once

#include "multplyr.h"

#include <cstddef>

#define MC2_NET_PROTOCOL_STAMP	"MC2NET-15"		// bump when a field changes meaning; sizes are in NetWireStamp (netlayout.h)

#pragma pack(1)
// Discovery answer payload (see GosNetSession::setDiscoveryPayload).
typedef struct _NetBeacon {
	char			magic[4];				// "MC2S"
	char			protocol[15];
	char			name[MAXLEN_SESSION_NAME];
	char			map[MAXLEN_MAP_NAME];
	unsigned char	maxPlayers;
	unsigned char	numPlayers;
	unsigned char	locked;
	unsigned char	inProgress;
	unsigned int	dataHash;
	unsigned int	sessionId;				// random per hosted session
	// Added in 0.2; hosts before that send the beacon without it.
	char			gameVersion[24];
	// Added in 0.3 (MC2NET-11): the host's mods and their hash; 0 = none.
	// Since MC2NET-12 (F9) only the mods' game part: gos_ModsGameSummary
	// (cut to fit) and gos_ModsGameHash. Mods that only change what a
	// player sees or hears are left out.
	char			mods[96];
	unsigned int	modsHash;
	// Added in MC2NET-14 (F13): the room's game mode for the room list:
	// coop::GameMode and the map's MissionType.
	unsigned char	gameMode;
	unsigned char	missionType;
} NetBeacon;
#define NET_BEACON_MIN_SIZE		offsetof(NetBeacon, gameVersion)

//***************************************************************************
// In-mission messages (host <-> clients)
//***************************************************************************

// MCMSG_MOVER_UPDATE: host -> all. Header, then numEntries NetMoverEntry.
typedef struct _NetMoverUpdate {
	unsigned char	type;
	unsigned short	updateId;
	unsigned char	numEntries;
	float			missionTime;
	int				teamScore[MAX_TEAMS];
	int				playerScore[MAX_MC_PLAYERS];
	short			kills[MAX_MC_PLAYERS];
	short			losses[MAX_MC_PLAYERS];
	int				resourcePoints[MAX_MC_PLAYERS];
	unsigned char	leftSession;		// bit per commander
	int				damageDealt[MAX_MC_PLAYERS];	// hold-Tab stats (F12), since MC2NET-14
	int				damageTaken[MAX_MC_PLAYERS];
	unsigned short	pingMs[MAX_MC_PLAYERS];			// host's round trip to each player (host itself 0)
	short			mechKills[MAX_MC_PLAYERS];		// the kills that were BattleMechs
} NetMoverUpdate;

typedef struct _NetMoverEntry {
	unsigned char	index;				// net roster index
	unsigned char	flags;				// 1 = status chunk, 2 = move chunk
	unsigned short	speedCap;			// with the move chunk: group speed cap, cm/sec (0 = none)
	unsigned int	status;
	unsigned int	move;
} NetMoverEntry;

// MCMSG_MOVER_WEAPONFIRE_UPDATE: host -> all. Per mover: index, counts,
// then fire chunks (u32), critical hit chunks (u8), radio chunks (u8).
typedef struct _NetMoverEventsHeader {
	unsigned char	type;
	unsigned char	numMovers;
} NetMoverEventsHeader;

typedef struct _NetMoverEvents {
	unsigned char	index;
	unsigned char	numFire;
	unsigned char	numCrit;
	unsigned char	numRadio;
} NetMoverEvents;

// MCMSG_TURRET_UPDATE: host -> all. Turret targets (part ids, 0 = none).
typedef struct _NetTurretUpdate {
	unsigned char	type;
	unsigned char	numEntries;
} NetTurretUpdate;

typedef struct _NetTurretEntry {
	unsigned char	index;
	int				targetPartId;
} NetTurretEntry;

// MCMSG_TURRET_WEAPONFIRE_UPDATE: host -> all. Per turret: index, count,
// fire chunks.
typedef struct _NetTurretFire {
	unsigned char	index;
	unsigned char	numFire;
} NetTurretFire;

// MCMSG_WEAPONHIT_UPDATE / MCMSG_WORLD_UPDATE: host -> all.
typedef struct _NetChunkList {
	unsigned char	type;
	unsigned short	count;
} NetChunkList;

// MCMSG_LOADOUT (new LAN modes, M2 S2): a player's preparation, sent to the
// host whenever it changes; the host keeps a copy and passes it on to
// everybody, so each machine can show its teammates' drops.
#define NET_LOADOUT_MAX_MECHS		12
#define NET_LOADOUT_MAX_COMPONENTS	50
typedef struct _NetLoadoutMech {
	char			variantName[64];
	char			pilotName[32];
	int				chassisNameID;		// string id of the chassis name
	int				cost;
	unsigned char	tonnage;
	unsigned char	numComponents;
	unsigned char	components[NET_LOADOUT_MAX_COMPONENTS];	// master component ids
} NetLoadoutMech;

typedef struct _NetLoadout {
	unsigned char	type;				// MCMSG_LOADOUT
	char			commanderID;
	unsigned char	numMechs;			// in the drop
	unsigned char	ready;
	int				budgetLeft;			// C-Bills
	int				dropWeight;			// tons used
	NetLoadoutMech	mechs[NET_LOADOUT_MAX_MECHS];
} NetLoadout;

// MCMSG_AMMO_UPDATE (new LAN modes, M2 S3): host -> all, once a second. Each
// unit's ammo per type, so resupply on the host shows on every machine.
// Header, then numEntries NetAmmoEntry.
#define NET_AMMO_TYPES	10			// MAX_AMMO_TYPES in mover.h
typedef struct _NetAmmoUpdate {
	unsigned char	type;				// MCMSG_AMMO_UPDATE
	unsigned char	numEntries;
} NetAmmoUpdate;

typedef struct _NetAmmoEntry {
	unsigned char	index;				// net roster index
	unsigned char	numTypes;
	unsigned short	amount[NET_AMMO_TYPES];
} NetAmmoEntry;

// MCMSG_COOP_RESULT (co-op maps, M3 C4): host -> all when the mission ends.
// The results screen's co-op lines (code/coop/coopmission.h CoopResult).
typedef struct _NetCoopResult {
	unsigned char	type;				// MCMSG_COOP_RESULT
	unsigned char	success;
	unsigned char	primaryDone, primaryTotal;
	unsigned char	optionalDone, optionalTotal;
	unsigned char	pad[2];
	int				damage[8];			// by commander id
} NetCoopResult;

// MCMSG_OBJECTIVES (LAN new modes): host -> all whenever the objectives of
// the host's team change, and every few seconds. The clients do not judge
// objectives themselves (CObjective::hostDecides): they show what the host
// decided, so every machine agrees on what is done and when.
#define NET_MAX_OBJECTIVES	64
typedef struct _NetObjectiveState {
	unsigned char	active;
	unsigned char	resolved;
	unsigned char	status;				// objective_status_type when resolved
	unsigned char	pad;
} NetObjectiveState;

typedef struct _NetObjectives {
	unsigned char	type;				// MCMSG_OBJECTIVES
	unsigned char	team;				// whose objectives
	unsigned char	count;
	unsigned char	pad;
	NetObjectiveState	o[NET_MAX_OBJECTIVES];
} NetObjectives;

// MCMSG_FOG (M4 G9): host -> all, rows of a team's explored grid
// (coop::FogGrid), one bit per terrain vertex: the rows that changed every
// half second, and a few unchanged ones in turn so a client that came back
// catches up. Only the host marks what is explored.
#define NET_FOG_ROWS		16
#define NET_FOG_ROW_BYTES	32		// 256 vertices
typedef struct _NetFogRows {
	unsigned char	type;				// MCMSG_FOG
	unsigned char	team;
	unsigned char	count;				// rows used
	unsigned char	side;				// vertices per side - 1 (the grid's size check)
	unsigned char	row[NET_FOG_ROWS];
	unsigned char	bits[NET_FOG_ROWS][NET_FOG_ROW_BYTES];
} NetFogRows;

// MCMSG_RUN (M6): host -> all in a roguelike room, the run the host keeps
// (code/coop/run.h): the level, the curses and every player's C-Bills.
// Sent when it changes and every few seconds; clients only show it.
#define NET_RUN_PLAYERS		8
#define NET_RUN_PICKS		8
typedef struct _NetRunPlayer {
	char			name[32];
	int				money;
	short			kills;
	short			lost;
	unsigned int	unlocked;			// R5: mods (bit per row of mods.csv)
	int				modSpent;			// fees paid this level
	unsigned char	installs[12];		// mod + 1 per drop slot; 0 none
	unsigned char	rerolls;			// R3: shop rerolls this level (the shop's salt)
	unsigned char	pad[3];
} NetRunPlayer;

typedef struct _NetRunState {
	unsigned char	type;				// MCMSG_RUN
	unsigned char	mode;				// GameMode
	unsigned char	level, levels;
	unsigned char	over, won, lastLevel, numCurses;
	unsigned char	curses[NET_RUN_PICKS];
	unsigned char	blessings[NET_RUN_PICKS];
	unsigned char	choosing, numPlayers;
	unsigned char	offerCurse[3], offerBless[3];
	unsigned char	pad[4];
	unsigned int	seed;
	NetRunPlayer	players[NET_RUN_PLAYERS];
} NetRunState;

// MCMSG_RUN_MOD (M6 R5): a player -> the host. The host checks the money
// and that the mod is offered or unlocked, then sends the run again.
enum {
	RUN_MOD_UNLOCK = 0,					// mod = the mod to unlock (one of the offers)
	RUN_MOD_INSTALL,					// mod on the 'Mech in drop slot `slot`; 255 takes it off
	RUN_MOD_REROLL						// R3: a new shop for the player (mods and 'Mechs)
};
typedef struct _NetRunMod {
	unsigned char	type;				// MCMSG_RUN_MOD
	unsigned char	action;				// RUN_MOD_*
	unsigned char	slot;
	unsigned char	mod;
} NetRunMod;

// MCMSG_VERSUS (M7): host -> all on a versus capture map, the points and
// the victory bars (code/coop/versus.h), when a point changes hands and
// every two seconds. Only the host steps them; clients only draw them.
#define NET_VERSUS_POINTS	8
typedef struct _NetVersus {
	unsigned char	type;				// MCMSG_VERSUS
	unsigned char	mode;				// VERSUS_*
	unsigned char	numPoints;
	signed char		winner;				// side whose bar is full, -1
	signed char		owner[NET_VERSUS_POINTS];
	signed char		capturer[NET_VERSUS_POINTS];
	unsigned short	progress[NET_VERSUS_POINTS];	// capture bar in ms
	unsigned int	bar[2];				// victory units x 1000
} NetVersus;

// MCMSG_RESUPPLY (new LAN modes, M2 S3): host -> all when a crate comes,
// is used or goes, and every two seconds: the supply crates on the ground
// and each player's call cooldown (code/coop/resupply.h). The clients only
// draw them.
#define NET_RESUPPLY_CRATES		16
#define NET_RESUPPLY_PLAYERS	8
typedef struct _NetCrate {
	float			x, y;
	signed char		team;				// -1: empty slot
	unsigned char	charges;
	unsigned char	kind;				// coop::CrateKind
	unsigned char	pad;
} NetCrate;

typedef struct _NetResupply {
	unsigned char	type;				// MCMSG_RESUPPLY
	unsigned char	pad;
	unsigned short	cooldown[NET_RESUPPLY_PLAYERS];	// tenths of a second left, by commander
	unsigned char	pad2[2];
	NetCrate		crates[NET_RESUPPLY_CRATES];
} NetResupply;

// MCMSG_RESUPPLY_CALL (new LAN modes, M2 S3): a player -> host, a supply
// drop at a point; the host checks the cooldown and resource points.
typedef struct _NetResupplyCall {
	unsigned char	type;				// MCMSG_RESUPPLY_CALL
	signed char		commanderID;
	unsigned char	pad[2];
	float			x, y;
} NetResupplyCall;

// MCMSG_REJOIN (F14): host -> a player who came back mid-mission, once that
// player loaded the mission again. The game goes on meanwhile; the host
// spreads the picture of the world over a few frames: BEGIN (clock and
// which net roster slots hold a unit), OBJECTS (damaged buildings and
// turrets), UNITS, OBJECTIVES, then DONE (the player commands again). Each
// message is a NetRejoin header and count records of its kind.
enum {
	REJOIN_BEGIN = 0,
	REJOIN_OBJECTS,
	REJOIN_UNITS,
	REJOIN_OBJECTIVES,
	REJOIN_DONE
};

typedef struct _NetRejoin {
	unsigned char	type;				// MCMSG_REJOIN
	unsigned char	subType;			// REJOIN_*
	unsigned short	count;
	float			missionTime;		// the host's scenarioTime when sent
} NetRejoin;

// REJOIN_BEGIN: one NetRejoinRoster (a bit per net roster slot that holds
// a unit), then count NetRejoinUnit for the units the mission load does not
// make (reinforcements: index, commanderID, spawnVehicle and pos are set).
typedef struct _NetRejoinRoster {
	unsigned char	present[(MAX_MULTIPLAYER_MOVERS + 7) / 8];
} NetRejoinRoster;

typedef struct _NetRejoinObject {
	int				partId;
	float			damage;
	unsigned char	destroyed;
} NetRejoinObject;

#define NET_REJOIN_BODY		8			// MAX_MOVER_BODY_LOCATIONS
#define NET_REJOIN_ARMOR	11			// MAX_MOVER_ARMOR_LOCATIONS
typedef struct _NetRejoinUnit {
	unsigned char	index;				// net roster index
	char			commanderID;
	short			spawnVehicle;		// reinforcement vehicle id; -1: made by the mission load
	float			pos[2];
	float			rotation;
	float			wounds;				// pilot
	unsigned char	numBody;
	unsigned char	numArmor;
	unsigned char	bodyDestroyed;		// bit per body location
	unsigned char	pad;
	unsigned short	internal[NET_REJOIN_BODY];	// 1/16 points
	unsigned short	armor[NET_REJOIN_ARMOR];	// 1/16 points
	unsigned short	critHit[NET_REJOIN_BODY];	// bit per critical space hit
} NetRejoinUnit;

typedef struct _NetRejoinObjective {
	unsigned char	index;				// in the player's team's list
	unsigned char	active;
	unsigned char	resolved;
	unsigned char	status;				// objective_status_type when resolved
	double			activationTime;
} NetRejoinObjective;
#pragma pack()
