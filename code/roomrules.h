// SPDX-License-Identifier: GPL-3.0-only
// The rules of the LAN room: what the host's settings may be, when a
// player's prepared drop counts and when the game may start. No screen, no
// network: the room screen (mpparameterscreen.cpp) and MultiPlayer ask here
// (unit_roomrules).
#pragma once

#include "multplyr.h"

#include <string>

namespace room {

// The host's numbers, each with a +, a - and a box to type in.
enum Number { DROP_WEIGHT, CBILLS, TIME_LIMIT, RESOURCE_POINTS };

// One press of + (direction 1) or - (-1).
void Step(MissionSettings& s, Number n, int direction);
bool CanStep(const MissionSettings& s, Number n, int direction);
// A typed value as the box shows it (C-Bills in thousands, time in minutes);
// Fix brings it within the limits.
void Enter(MissionSettings& s, Number n, long typed);
// The least a room needs; hill and territory missions need a time limit.
// True when the C-Bills changed.
bool Fix(MissionSettings& s);

// The player's drop was prepared under the room's current settings and their
// C-Bills pay for it.
bool DropCounts(const MC2Player& p, const MissionSettings& s);
// Everybody in the room is Ready with a drop that counts.
bool AllReady(const MC2Player (&players)[MAX_MC_PLAYERS], const MissionSettings& s);

// Room size and sides. minPlayers: the new mode's; 0: the original game,
// which needs two players on different teams.
bool CanPlay(const MissionSettings& s, const MC2Player (&players)[MAX_MC_PLAYERS], int minPlayers);

// The local player's own preparation: what the logistics data was set up
// for, and whether the drop that came out of it passed.
class Preparation {
public:
	void forget() { m_made = m_passed = false; }

	// The logistics data still fits the room: same settings, C-Bills, faction.
	bool current(const MissionSettings& s, const MC2Player& me) const;
	bool current(const MissionSettings& s, const MC2Player& me, const std::string& shop) const;
	void make(const MissionSettings& s, const MC2Player& me, const std::string& shop);

	// The C-Bills changed (the new modes share a budget): a drop they still
	// pay for stays. Returns what to add to `left`, the C-Bills not spent.
	int followBudget(const MC2Player& me, int left);

	// Back from preparing with this drop: fills in the player's entry.
	void finish(const MissionSettings& s, MC2Player& me, bool hasPilot, int left, int weight);
	// Preparing again: false when the player's entry had nothing to clear.
	bool cancel(MC2Player& me);

	// Whether Ready shows for a player who is in the room.
	bool ready(const MissionSettings& s, const MC2Player& me) const;

private:
	bool		m_made = false;
	bool		m_passed = false;
	uint32_t	m_revision = 0;
	int			m_budget = 0;
	int			m_faction = -1;
	int			m_team = -1;
	std::string	m_shop;		// a roguelike run's own shop
};

// The faction whose shop a player gets.
int Faction(const MC2Player& p);

} // namespace room
