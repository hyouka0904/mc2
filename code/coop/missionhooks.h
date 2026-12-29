// SPDX-License-Identifier: GPL-3.0-only
// The one interface code/mission.cpp has to the new LAN modes: the force a
// map made for the room's mode brings along, and the start, the steps and
// the end of a mission. The calls do nothing on classic maps, so the
// original code makes them unconditionally; which mode systems there are and
// the order they run in is decided in missionhooks.cpp only.
#pragma once

#include <vector>

class FitIniFile;

namespace coop {

// The map's own units in a new-mode mission: the enemy force, the players'
// allies and the AI lance of an empty versus side (commanders and teams in
// coopmission.h). Mission::init makes one per load and asks it about each
// part; every machine decides the same way, from the room's mode, the map
// and the players being loaded.
class MapForce {
public:
	// `players`: Mission::init's commandersToLoad (commander, team, ...; -1: none)
	MapForce(FitIniFile* missionFile, bool fromRoom, const char players[8][3]);

	bool active() const { return m_active; }

	// Makes room for the force's team and commanders, then puts them together.
	void reserveSides(long& maxTeam, long& maxCommander) const;
	void setTeams() const;

	// The part whose block is open in missionFile: takes it over, with its
	// commander and team, when the map keeps it for the force.
	void readPart(FitIniFile* missionFile, long part, long& commander, char& team);
	bool has(long part) const { return (part < (long)m_parts.size()) && m_parts[part]; }

	// Counts a loaded part: the units the force adds to the players'.
	void countUnit(long part, bool mech);
	long mechs() const { return m_mechs; }
	long vehicles() const { return m_vehicles; }

	// The map's unit groups: the force's own, and whether a group of
	// `commander` may take `part` (one that did not load may have become a
	// player's 'Mech).
	bool leadsGroups(long commander) const;
	bool mayJoinGroup(long commander, long part) const;

	void log() const;

private:
	void take(long part);

	bool				m_active;
	int					m_players;
	bool				m_sideHasPlayer[2];
	std::vector<bool>	m_parts;
	long				m_enemies;
	long				m_rivals;
	long				m_mechs;
	long				m_vehicles;
};

// Before any unit exists: nothing carries over from the last mission.
void MissionReset();
// The units and the terrain objects are loaded.
void MissionBegin(FitIniFile* missionFile, const MapForce& force);
// Each logic step, after the units moved (not while paused).
void MissionStep(float frameLength);
// Before the units go.
void MissionEnd();

} // namespace coop
