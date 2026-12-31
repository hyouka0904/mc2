// SPDX-License-Identifier: GPL-3.0-only
// Support vehicles and the recovery team: the call, the transport's flight,
// the drop or recovery, and its way out, in single player, on every LAN
// machine and through a quick save. The HUD (missiongui.cpp, controlgui.cpp)
// picks what comes where; whether this machine starts the flight or asks the
// host is decided here only. The timing is in supportflight.h.
#ifndef SUPPORTCALLS_H
#define SUPPORTCALLS_H

#include "stuff/stuff.hpp"

class FitIniFile;
class Mover;

namespace support {

// object numbers of what the transports bring
enum Vehicle {
	MINELAYER = 120,
	RECOVERY_TEAM = 147,	// a Karnov: brings nothing, picks a 'Mech up
	REPAIR_TRUCK = 182,
	SCOUT = 393,
	ARTILLERY_PIECE = 415
};

// A new mission: no transport anywhere
void Reset ();

// The commander's transport is on the map: no second call until it is gone
bool InTheAir (long commanderID);

// The local player calls a vehicle to pos, or the recovery team to mech
void Call (long vehicle, const Stuff::Vector3D& pos, Mover* mech);

// Every step, paused or not
void Update (bool paused);
void Draw ();

void Save (FitIniFile* file);
void Load (FitIniFile* file);

// Puts the vehicle on the map, shut down if it flies. NULL when there is no room
Mover* BringIn (long vehicle, long commanderID, const Stuff::Vector3D& pos);

// LAN: what the host tells every machine (MCMSG_Reinforcement stage)
enum Stage { CALL = 0, DROP = 2, CALL_RECOVERY = 3, RECOVERED = 5 };
void CarryOut (int stage, long vehicle, long commanderID, const Stuff::Vector3D& pos, long rosterIndex,
	const char* pilotName);

} // namespace support

#endif
