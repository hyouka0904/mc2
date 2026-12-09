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

#define MC2_NET_PROTOCOL_STAMP	"MC2NET-14"		// bump when a field changes meaning; sizes are in NetWireStamp (netlayout.h)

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

typedef struct _NetPause {
	unsigned char	type;			// MCMSG_PAUSE
	unsigned char	paused;
	char			commanderID;	// who asked
	unsigned char	refused;		// host: no pauses left
} NetPause;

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
#pragma pack()
