// SPDX-License-Identifier: GPL-3.0-only
// Supply crates of the new LAN modes (ROADMAP M2 S3, M3): ammo comes back
// from crates on the ground. A crate lands where a co-op map's resupply
// objective drops it (airdrop), where a player calls one in (costs resource
// points, then that player waits CallSupplyCooldown seconds), or, in the
// roguelike modes, where some enemies die (salvage). A player unit of the
// crate's team that is short of ammo and comes within kCratePickup refills
// and uses one of the crate's charges; an empty crate is gone.
//
// Only the host keeps the crates and refills units; it sends the list and
// the players' cooldowns to the clients (MCMSG_RESUPPLY), which only draw
// them. No engine dependency: unit_resupply compiles it alone.
#pragma once

namespace coop {

const int kMaxCrates = 16;
const int kResupplyPlayers = 8;
const float kCratePickup = 160.0f;	// world units around a crate

enum CrateKind {
	CRATE_AIRDROP = 0,		// a co-op map's resupply objective
	CRATE_CALLED = 1,		// a player called it in
	CRATE_SALVAGE = 2,		// an enemy dropped it (roguelike modes)
};

int CrateCharges(int kind);	// units one crate of the kind refills

struct Crate {
	float x = 0.0f, y = 0.0f;
	int team = -1;			// whose units may use it; -1: nobody (free slot)
	int charges = 0;
	int kind = CRATE_AIRDROP;
	int owner = -1;			// the commander who called it in
};

struct ResupplyState {
	Crate crates[kMaxCrates];
	float readyAt[kResupplyPlayers] = {};	// mission second a player may call again
	unsigned salvageSeed = 1;
	unsigned added[kMaxCrates] = {};	// order the crates came (host only; not sent)
	unsigned nextAdded = 1;
};

void ResupplyReset(ResupplyState& s);
int CrateCount(const ResupplyState& s);
// A new crate; the oldest one makes room when all slots are used. Returns
// its slot.
int AddCrate(ResupplyState& s, float x, float y, int team, int kind);

enum CallResult {
	CALL_OK = 0,
	CALL_OFF,			// the mode has no called-in drops
	CALL_COOLDOWN,		// the player called one too recently
	CALL_POINTS,		// not enough resource points
};
// Whether a player may call a drop now; on CALL_OK it starts the cooldown
// (the caller takes the points).
CallResult TryCall(ResupplyState& s, int player, float now, bool allowed, float cooldown, int points, int cost);
float CooldownLeft(const ResupplyState& s, int player, float now);

// Whether a unit with `total` of an ammo type that started with `start`
// takes a crate's charge: at three quarters or less, so a unit firing
// next to a crate does not use it up round by round.
inline bool NeedsAmmo(long total, long start) { return start > 0 && total * 4 <= start * 3; }

// The crate a unit at (x, y) of `team` may use, -1 for none (the nearest).
int CrateFor(const ResupplyState& s, float x, float y, int team);
// One charge used; true when the crate is now gone.
bool UseCharge(ResupplyState& s, int crate);

// Salvage: whether this kill drops a crate (one in `every` on average,
// from the state's own seed so the host decides the same way every run).
bool SalvageDrop(ResupplyState& s, int every);

}  // namespace coop
