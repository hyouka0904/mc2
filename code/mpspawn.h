// SPDX-License-Identifier: GPL-3.0-only
#ifndef MPSPAWN_H
#define MPSPAWN_H

#include "dteam.h"

#ifndef MAX_MC_PLAYERS
#define	MAX_MC_PLAYERS	8
#endif

// Host: gives each of the numPlayers commander ids in players a random drop
// zone of the mission's map, zones out of reach of neutral turrets first.
// dropZonesCID[zone] = commander id or -1. False when the map cannot be read
// or has fewer zones than players.
bool PickSpawnZones(const char* missionName, const char* const players, int numPlayers,
                    char dropZonesCID[MAX_MC_PLAYERS]);

#endif
