// SPDX-License-Identifier: GPL-3.0-only
// Supply crates in the game (ROADMAP M2 S3, M3); the rules are in resupply.h.
//
// The host keeps the crates: an airdrop when a co-op map's resupply
// objective succeeds (coopmission.cpp), a called-in drop when a player asks
// (key K at the cursor: CallSupplyAt; a client sends MCMSG_RESUPPLY_CALL),
// a salvage crate from some enemy kills in the roguelike modes. Each logic
// step the host refills the player units next to a crate of their team
// (ammo then travels in MCMSG_AMMO_UPDATE). The crates and the cooldowns go
// to the clients in MCMSG_RESUPPLY, which only draw them.
#ifndef COOP_RESUPPLY_GAME_H
#define COOP_RESUPPLY_GAME_H

#include "coop/resupply.h"

class aFont;
class GameTacMap;
struct _NetResupply;
namespace Stuff { class Vector3D; }

namespace coop {

void ResupplyBegin(void);				// a mission loads
void ResupplyUpdate(void);				// host: each game logic step
const ResupplyState& ResupplyNow(void);

// host
void ResupplyAirdrop(float x, float y, int team);
void ResupplyCall(long commanderID, float x, float y);	// checked here
void ResupplyOnKill(long killerCID, long loserCID, const Stuff::Vector3D* where);
bool ResupplyNext(struct _NetResupply& msg);	// true: send it now
// client
void ResupplyApply(const struct _NetResupply& msg);

// the local player's key: a drop at a world point (says why not in the chat)
void CallSupplyAt(const Stuff::Vector3D& where);

void DrawResupply(aFont& font);			// the crates on the screen
void DrawResupplyOnTacMap(GameTacMap* tacMap);

}  // namespace coop

#endif
