// SPDX-License-Identifier: GPL-3.0-only
// Co-op mission goals beyond the original objective conditions (ROADMAP M5):
// escort, salvage and recon. The map's [CoopMission] block turns them on:
//
//   EscortNeeded (l), EscortRadius (f), EscortPoints (l), EscortX<i>/EscortY<i> (f)
//       The allied units (coop::kAllyCommander, the convoy) drive from route
//       point to route point; they stop while an enemy is near and wait for
//       each other. Flag "convoy_done" once EscortNeeded of them are within
//       EscortRadius of the last point, "convoy_intact" if none was lost;
//       the mission fails once fewer than EscortNeeded are left.
//   SalvageNeeded (l), SalvageRadius (f), SalvageSeconds (f)
//       The enemy mechs that start disabled are wrecks, numbered in load
//       order. A player unit within SalvageRadius of one for SalvageSeconds
//       (in total) recovers it: flag "wreck<k>", and "salvage_done" once
//       SalvageNeeded are recovered.
//   ReconPermille (l), ReconTime (f)
//       Flag "scout_done" once the players' team explored ReconPermille
//       thousandths of the map (fog of war, code/coop/fog.h); the mission
//       fails when that has not happened within ReconTime seconds.
//
// Only the host decides (it sets the flags; objectives in a co-op room are
// the host's, MCMSG_OBJECTIVES). Every machine announces progress in the
// chat from what it sees itself: the convoy units and the fog are the same
// everywhere.
#pragma once

class FitIniFile;

namespace coop {

void GoalsLoad(FitIniFile* missionFile);	// after the units load
void GoalsReset();
void UpdateGoals();							// every frame
bool GoalsFailed();							// host: the mission is lost

// for the bot observation and tests
int GoalsSalvaged();
int GoalsConvoyAlive();

} // namespace coop
