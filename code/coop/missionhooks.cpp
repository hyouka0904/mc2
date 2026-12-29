// SPDX-License-Identifier: GPL-3.0-only
#include "coop/missionhooks.h"

#include "coop/coopconfig.h"
#include "coop/coopgoals.h"
#include "coop/coophooks.h"
#include "coop/coopmission.h"
#include "coop/fog.h"
#include "coop/gamerules.h"
#include "coop/modifiers.h"
#include "coop/resupply_game.h"
#include "coop/run_game.h"
#include "coop/tutorial.h"
#include "coop/versus_game.h"
#include "gen/genmap.h"

#include "mclib.h"
#include "comndr.h"
#include "mission.h"
#include "missiontutorial.h"
#include "multplyr.h"
#include "team.h"

#include <cstdio>

namespace coop {

MapForce::MapForce(FitIniFile* missionFile, bool fromRoom, const char players[8][3])
	: m_active(fromRoom && MapBringsEnemies(missionFile)), m_players(0),
	  m_enemies(0), m_rivals(0), m_mechs(0), m_vehicles(0)
{
	m_sideHasPlayer[0] = m_sideHasPlayer[1] = false;
	long playersTeam = 0;
	for (long i = 0; i < 8; i++) {
		if (players[i][0] <= -1)
			continue;
		const long team = players[i][1];
		if (m_players++ == 0)
			playersTeam = team;
		if ((team >= 0) && (team < 2))
			m_sideHasPlayer[team] = true;
	}
	SetEnemyTeamActive(m_active);
	SetRivalSide(-1);
	SetPlayersTeam(playersTeam);
}

void MapForce::reserveSides(long& maxTeam, long& maxCommander) const
{
	if (!m_active)
		return;
	if (maxTeam < kEnemyTeam)
		maxTeam = kEnemyTeam;
	if (maxCommander < kEnemyCommander)
		maxCommander = kEnemyCommander;
}

void MapForce::setTeams() const
{
	if (!m_active)
		return;
	Commander::commanders[kEnemyCommander]->setTeam(Team::teams[kEnemyTeam]);
	Commander::commanders[kAllyCommander]->setTeam(Team::teams[PlayersTeam()]);
}

void MapForce::take(long part)
{
	if (part >= (long)m_parts.size())
		m_parts.resize(part + 1, false);
	m_parts[part] = true;
}

void MapForce::readPart(FitIniFile* missionFile, long part, long& commander, char& team)
{
	if (!m_active)
		return;
	bool playerPart = true;
	if (missionFile->readIdBoolean("PlayerPart", playerPart) != NO_ERR)
		playerPart = true;
	long tier = 1;
	if (missionFile->readIdLong("CoopTier", tier) != NO_ERR)
		tier = 1;
	long ally = 0;
	if (missionFile->readIdLong("CoopAlly", ally) != NO_ERR)
		ally = 0;
	long rival = -1;
	if (missionFile->readIdLong("VersusRival", rival) != NO_ERR)
		rival = -1;
	if (playerPart)
		return;

	if (rival >= 0) {
		// M7: only for a side without a player
		if ((rival < 2) && !m_sideHasPlayer[rival]) {
			take(part);
			m_rivals++;
			commander = kRivalCommander;
			team = (char)rival;
			SetRivalSide((int)rival);
			if (Commander::commanders[kRivalCommander] && Team::teams[rival])
				Commander::commanders[kRivalCommander]->setTeam(Team::teams[rival]);
		}
		return;
	}
	if (!EnemyPartLoads(tier, m_players))
		return;
	if (ally) {
		// M5: the players' side, run by the host (an escorted convoy)
		take(part);
		commander = kAllyCommander;
		team = (char)PlayersTeam();
	}
	else if (m_enemies < MAX_MOVERS_PER_TEAM) {	// what a team holds (Team::roster)
		take(part);
		m_enemies++;
		commander = kEnemyCommander;
		team = kEnemyTeam;
	}
}

void MapForce::countUnit(long part, bool mech)
{
	if (has(part))
		(mech ? m_mechs : m_vehicles)++;
}

bool MapForce::leadsGroups(long commander) const
{
	return m_active && ((commander == kEnemyCommander) || (commander == kAllyCommander)
		|| ((commander == kRivalCommander) && (RivalSide() >= 0)));
}

bool MapForce::mayJoinGroup(long commander, long part) const
{
	const bool forceGroup = m_active && ((commander == kEnemyCommander)
		|| (commander == kAllyCommander) || (commander == kRivalCommander));
	return !forceGroup || has(part);
}

void MapForce::log() const
{
	if (RivalSide() >= 0)
		fprintf(stderr, "[versus] AI lance plays side %d (%ld units)\n", RivalSide(), m_rivals);
	if (m_active)
		fprintf(stderr, "[coop] enemy force: %ld mechs, %ld vehicles for %d players\n", m_mechs, m_vehicles, m_players);
	fflush(stderr);
}

void MissionReset()
{
	ResetModifiers();
	RunMissionReset();
}

void MissionBegin(FitIniFile* missionFile, const MapForce& force)
{
	if (force.active()) {
		MarkBuildingsImpassable();
		CoopMissionLoad(missionFile);
		VersusLoad(missionFile);
	}
	else {
		CoopMissionReset();
		VersusEnd();
	}
	FogBeginMission(missionFile);
	ResupplyBegin();
	if (MPlayer && IsNewGameMode(MPlayer->missionSettings))
		MissionTutorialBegin(TutorialKey(MPlayer->missionSettings.gameMode, MPlayer->missionSettings.map));
	GoalsLoad(missionFile);
}

void MissionStep(float frameLength)
{
	UpdateUnitEffects(frameLength);
	UpdateCoopMission();
	gen::TrackUnits();		// test aid: logs where units go on generated maps
	FogUpdate();
	VersusUpdate();
	ResupplyUpdate();
	UpdateGoals();
	RunMissionUpdate();
}

void MissionEnd()
{
	FogEndMission();
	GoalsReset();
	ResetModifiers();
}

} // namespace coop
