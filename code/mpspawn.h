// SPDX-License-Identifier: GPL-3.0-only
#ifndef MPSPAWN_H
#define MPSPAWN_H

#include "dteam.h"
#include "mclib.h"

#ifndef MAX_MC_PLAYERS
#define	MAX_MC_PLAYERS	8
// Where the index'th mech of a player's force starts: the map's drop
// positions for the zone first (numPositions of them), then rings around
// them (a co-op map has one position per player). The result is the same on
// every machine: each player sends its mechs' positions to the others.
Stuff::Vector3D MPDropPosition(const Stuff::Vector3D* positions, long numPositions, long index);

#endif

// Host: gives each of the numPlayers commander ids in players a random drop
// zone of the mission's map, zones out of reach of neutral turrets first.
// dropZonesCID[zone] = commander id or -1. False when the map cannot be read
// or has fewer zones than players.
bool PickSpawnZones(const char* missionName, const char* const players, int numPlayers,
                    char dropZonesCID[MAX_MC_PLAYERS]);

// Where the index'th mech of a player's force starts: the map's drop
// positions for the zone first (numPositions of them), then rings around
// them (a co-op map has one position per player). The result is the same on
// every machine: each player sends its mechs' positions to the others.
Stuff::Vector3D MPDropPosition(const Stuff::Vector3D* positions, long numPositions, long index);

#endif
