// SPDX-License-Identifier: GPL-3.0-only
// Orders from a player to units: the mouse and keys (missiongui.cpp,
// controlgui.cpp), a bot (botapi.cpp) and, on a LAN host, the orders its
// clients send (multplyr_sync.cpp). Callers say which unit does what. Whether
// this machine carries the order out or sends it to the host is decided here
// only. Replays hook in below, at Mover::handleTacticalOrder and the pilot's
// queue.
#ifndef UNITORDERS_H
#define UNITORDERS_H

class TacticalOrder;
class Mover;

namespace unitorders {

enum When {
	NOW,		// replaces what the unit does
	WAY_POINT,	// queued; the queue waits for StartWayPoints
	QUEUED		// queued and the queue runs (laying mines)
};

// The unit is selected and the local player's own
bool IsCommanded (Mover* unit);

// The unit takes the order, with its own attack range. A LAN client sends
// the range the order has.
void Give (Mover* unit, TacticalOrder& order, When when = NOW);

// The queued way points are complete: the unit sets off
void StartWayPoints (Mover* unit);

// A fixed gun fires at its point until told to stop
void SetSuppressionFire (Mover* unit, bool on);

// The commanded units carry on with their order at their attack range, from
// where they are when fireFromHere
void ApplyRangeToCommanded (bool fireFromHere);

// Host: what a client's message says, carried out as sent
void CarryOut (Mover* unit, TacticalOrder& order, When when);
void CarryOutRange (Mover* unit, bool fireFromHere);

} // namespace unitorders

#endif
