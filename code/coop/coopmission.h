// SPDX-License-Identifier: GPL-3.0-only
// Co-op missions (ROADMAP M3): a map made for a new mode says so in its
// .fit ([MissionSettings] st GameMode = "coop"). In a room of that mode the
// map's own units (parts with PlayerPart = FALSE) load as the enemy force:
// the host runs their brains, the clients follow the host's updates. The
// players' drop zones are the PlayerPart = TRUE parts, as on any
// multiplayer map. The original game never loads these units.
//
// The enemy force always uses the last commander and team slot. Players
// are numbered from 0 when a mission loads, and a co-op map holds fewer
// than 8 (MaximumNumberOfPlayers), so they never reach it.
#pragma once

class FitIniFile;

namespace coop {

const int kEnemyCommander = 7;
const int kEnemyTeam = 7;
// M5: map units on the players' side ([PartN] l CoopAlly = 1, such as an
// escorted convoy) belong to this commander on the players' team; the host
// runs them like the enemy force. A co-op map holds at most 4 players.
// M5 K4: the co-op missions after coop01 are generated maps with fixed
// seeds (escort, salvage, recon); the room's map list shows them under the
// co-op heading, and M7 the versus maps under theirs. Every machine makes
// them itself (code/gen/mapinstall.h).
extern const char* const kGeneratedCoopMaps[5];

const int kAllyCommander = 6;
// M7: on a versus map, the AI lance of a side no player has ([PartN]
// l VersusRival = side) belongs to this commander on that side's team; the
// host runs it like the enemy force. A versus room holds two players
// (commanders 0 and 1).
const int kRivalCommander = 5;
void SetRivalSide(int side);	// -1: no AI side in this mission
int RivalSide();
void SetPlayersTeam(long team);
long PlayersTeam();

// True while a mission with a co-op enemy force loads or runs: the enemy
// team is part of the session even though no player is on it.
void SetEnemyTeamActive(bool active);
bool EnemyTeamActive();

// [PartN] l CoopTier = n: the unit is only there with n or more players
// (default 1), which scales the enemy force with the room size.
inline bool EnemyPartLoads(long tier, int players) {
	if (tier < 1)
		tier = 1;
	return tier <= players;
}

// The map's [CoopMission] block (written by scripts/build_coop_maps.py):
//   ExtractionObjective, ExtractionTime  the extraction must succeed within
//                                        ExtractionTime seconds of becoming
//                                        active, or the mission is lost
//   ResupplyObjective                    completing it drops a supply crate
//   ResupplyDropX, ResupplyDropY         where (default: among the players'
//                                        units; code/coop/resupply_game.h)
// Load at mission start (Reset when the map has none).
void CoopMissionLoad(FitIniFile* missionFile);
void CoopMissionReset();
bool CoopMissionActive();	// the mission loaded has a [CoopMission] block
// Every frame on every machine: extraction warnings in the chat; on the
// host also the rewards.
void UpdateCoopMission();
// Seconds the extraction has left, -1 when it is not running.
float CoopExtractionLeft();
// The host's mission status check: true once the extraction ran out.
bool CoopMissionFailed();
// M3 C4, the results screen. The host counts the damage each player's
// units take on a co-op map and, when the mission ends, sends it with the
// objectives done (MCMSG_COOP_RESULT); every machine keeps the last result.
struct CoopResult {
	bool	valid;
	bool	success;
	int		damage[8];			// by commander id
	int		primaryDone, primaryTotal;
	int		optionalDone, optionalTotal;
};
void NoteDamageTaken(long commanderId, float damage);
void BuildCoopResult(bool success, CoopResult& out);	// the host
void SetCoopResult(const CoopResult& result);
const CoopResult& LastCoopResult();
// S: every objective; A: every primary and one optional; B: primaries
// only; D: failed.
char CoopRating(const CoopResult& result);

// After the terrain objects load: the buildings a co-op map adds block
// movement like the map's own.
void MarkBuildingsImpassable();

} // namespace coop
