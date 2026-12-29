// SPDX-License-Identifier: GPL-3.0-only
#include "roomrules.h"

namespace room {

static const int kMinDropWeight = 30, kMaxDropWeight = 1200;
static const int kMinCBills = 50000, kMaxCBills = 999000;
static const float kMaxTimeLimit = 3600.0f;		// seconds; 0 or less: none
static const int kMaxResourcePoints = 99900;

void Step(MissionSettings& s, Number n, int direction)
{
	switch (n) {
	case DROP_WEIGHT:
		s.dropWeight += 10 * direction;
		// (a typed weight may be over the +'s limit: the - goes on from it)
		if ((direction > 0) && (s.dropWeight > kMaxDropWeight))
			s.dropWeight = kMaxDropWeight;
		if ((direction < 0) && (s.dropWeight < kMinDropWeight))
			s.dropWeight = kMinDropWeight;
		break;
	case CBILLS:
		s.defaultCBills += 5000 * direction;
		if (s.defaultCBills < kMinCBills)
			s.defaultCBills = kMinCBills;
		break;
	case TIME_LIMIT:
		if (direction > 0)
			s.timeLimit = (s.timeLimit < 0 ? 0 : s.timeLimit) + 60;
		else
			s.timeLimit = (s.timeLimit <= 300) ? -1 : s.timeLimit - 60;
		break;
	case RESOURCE_POINTS:
		if (s.resourcePoints < 0)
			s.resourcePoints = 0;
		s.resourcePoints += 1000 * direction;
		if (s.resourcePoints < 0)
			s.resourcePoints = 0;
		break;
	}
}

bool CanStep(const MissionSettings& s, Number n, int direction)
{
	const bool up = direction > 0;
	switch (n) {
	case DROP_WEIGHT:
		return up ? s.dropWeight < kMaxDropWeight : s.dropWeight > kMinDropWeight;
	case CBILLS:
		return up ? s.defaultCBills < kMaxCBills : s.defaultCBills > kMinCBills;
	case TIME_LIMIT:
		return up ? s.timeLimit < kMaxTimeLimit : s.timeLimit > 0;
	case RESOURCE_POINTS:
		return up ? s.resourcePoints < kMaxResourcePoints : s.resourcePoints > 0;
	}
	return false;
}

void Enter(MissionSettings& s, Number n, long typed)
{
	switch (n) {
	case DROP_WEIGHT:		s.dropWeight = typed; break;
	case CBILLS:			s.defaultCBills = typed * 1000; break;
	case TIME_LIMIT:		s.timeLimit = typed * 60; break;
	case RESOURCE_POINTS:	s.resourcePoints = typed; break;
	}
}

bool Fix(MissionSettings& s)
{
	if ((s.timeLimit < 60) && ((s.missionType == MISSION_TYPE_KING_OF_THE_HILL)
		|| (s.missionType == MISSION_TYPE_LAST_MAN_ON_THE_HILL)
		|| (s.missionType == MISSION_TYPE_TERRITORIES)))
		s.timeLimit = 300;
	if (s.dropWeight < kMinDropWeight)
		s.dropWeight = kMinDropWeight;
	if (s.defaultCBills >= kMinCBills)
		return false;
	s.defaultCBills = kMinCBills;
	return true;
}

bool DropCounts(const MC2Player& p, const MissionSettings& s)
{
	return (p.preparedRevision == s.preparationRevision) && (p.loadoutCost >= 0) && (p.loadoutCost <= p.cBills);
}

bool AllReady(const MC2Player (&players)[MAX_MC_PLAYERS], const MissionSettings& s)
{
	for (const MC2Player& p : players)
		if (IsPresentPlayer(p) && (!p.ready || p.away || !DropCounts(p, s)))
			return false;
	return true;
}

bool CanPlay(const MissionSettings& s, const MC2Player (&players)[MAX_MC_PLAYERS], int minPlayers)
{
	if (!s.map[0] || (s.dropWeight < kMinDropWeight))
		return false;
	int count = 0, firstTeam = 0;
	bool opponents = false;
	for (const MC2Player& p : players) {
		if (!IsHumanPlayer(p))
			continue;
		if (count++ == 0)
			firstTeam = p.team;
		else if (p.team != firstTeam)
			opponents = true;
	}
	if (count > s.maxPlayers)
		return false;
	return minPlayers ? (count >= minPlayers) : opponents;
}

int Faction(const MC2Player& p)
{
	return ((p.faction >= 0) && (p.faction < 4)) ? p.faction : 0;
}

bool Preparation::current(const MissionSettings& s, const MC2Player& me) const
{
	return m_made && (m_revision == s.preparationRevision) && (m_budget == me.cBills) && (m_faction == Faction(me));
}

bool Preparation::current(const MissionSettings& s, const MC2Player& me, const std::string& shop) const
{
	return current(s, me) && (m_shop == shop);
}

void Preparation::make(const MissionSettings& s, const MC2Player& me, const std::string& shop)
{
	m_made = true;
	m_revision = s.preparationRevision;
	m_budget = me.cBills;
	m_faction = Faction(me);
	m_shop = shop;
}

int Preparation::followBudget(const MC2Player& me, int left)
{
	const int spent = m_budget - left;
	const int change = me.cBills - m_budget;
	if (!m_made || (spent < 0) || (spent > me.cBills))
		return 0;
	m_budget = me.cBills;
	return change;
}

void Preparation::finish(const MissionSettings& s, MC2Player& me, bool hasPilot, int left, int weight)
{
	m_passed = current(s, me) && hasPilot && (left >= 0) && (left <= m_budget) && (weight <= s.dropWeight);
	m_team = me.team;
	me.ready = m_passed && !me.away;
	me.preparedRevision = m_revision;
	me.loadoutCost = m_passed ? m_budget - left : 0;
}

bool Preparation::cancel(MC2Player& me)
{
	m_passed = false;
	if (!me.ready && !me.loadoutCost && !me.preparedRevision)
		return false;
	me.ready = false;
	me.loadoutCost = 0;
	me.preparedRevision = 0;
	return true;
}

bool Preparation::ready(const MissionSettings& s, const MC2Player& me) const
{
	return m_passed && current(s, me) && (me.preparedRevision == s.preparationRevision)
		&& (m_team == me.team) && !me.away;
}

} // namespace room
