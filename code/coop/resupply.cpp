// SPDX-License-Identifier: GPL-3.0-only
// Supply crates of the new LAN modes; see resupply.h.
#include "resupply.h"

namespace coop {

int CrateCharges(int kind)
{
	switch (kind) {
	case CRATE_AIRDROP: return 8;
	case CRATE_CALLED: return 4;
	default: return 1;
	}
}

void ResupplyReset(ResupplyState& s)
{
	s = ResupplyState();
}

int CrateCount(const ResupplyState& s)
{
	int n = 0;
	for (const Crate& c : s.crates)
		n += (c.team >= 0) ? 1 : 0;
	return n;
}

int AddCrate(ResupplyState& s, float x, float y, int team, int kind)
{
	int slot = -1;
	for (int i = 0; i < kMaxCrates && slot < 0; i++)
		if (s.crates[i].team < 0)
			slot = i;
	if (slot < 0) {
		// all used: the oldest goes, in its own slot (the others keep theirs,
		// so no machine shows them again)
		slot = 0;
		for (int i = 1; i < kMaxCrates; i++)
			if (s.added[i] < s.added[slot])
				slot = i;
	}
	s.added[slot] = s.nextAdded++;
	Crate& c = s.crates[slot];
	c.x = x;
	c.y = y;
	c.team = team < 0 ? 0 : team;
	c.kind = kind;
	c.charges = CrateCharges(kind);
	c.owner = -1;
	return slot;
}

CallResult TryCall(ResupplyState& s, int player, float now, bool allowed, float cooldown, int points, int cost)
{
	if (!allowed || player < 0 || player >= kResupplyPlayers)
		return CALL_OFF;
	if (now < s.readyAt[player])
		return CALL_COOLDOWN;
	if (points < cost)
		return CALL_POINTS;
	s.readyAt[player] = now + cooldown;
	return CALL_OK;
}

float CooldownLeft(const ResupplyState& s, int player, float now)
{
	if (player < 0 || player >= kResupplyPlayers)
		return 0.0f;
	const float left = s.readyAt[player] - now;
	return left > 0.0f ? left : 0.0f;
}

int CrateFor(const ResupplyState& s, float x, float y, int team)
{
	int best = -1;
	float bestD = kCratePickup * kCratePickup;
	for (int i = 0; i < kMaxCrates; i++) {
		const Crate& c = s.crates[i];
		if (c.team < 0 || c.team != team || c.charges <= 0)
			continue;
		const float dx = c.x - x, dy = c.y - y, d = dx * dx + dy * dy;
		if (d <= bestD) {
			bestD = d;
			best = i;
		}
	}
	return best;
}

bool UseCharge(ResupplyState& s, int crate)
{
	if (crate < 0 || crate >= kMaxCrates || s.crates[crate].team < 0)
		return false;
	Crate& c = s.crates[crate];
	if (--c.charges > 0)
		return false;
	c = Crate();
	return true;
}

bool SalvageDrop(ResupplyState& s, int every)
{
	if (every <= 1)
		return every == 1;
	s.salvageSeed = s.salvageSeed * 1103515245u + 12345u;
	return ((s.salvageSeed >> 16) % (unsigned)every) == 0;
}

}  // namespace coop
