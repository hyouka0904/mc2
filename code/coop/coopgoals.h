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
//   WaveCount (l), WaveFirst/WaveBreak/WaveLimit (f), WaveObjective<w>,
//   ClearedObjective<w> (l)                                   (M6 R8)
//       The host sets flag "wave<w>" WaveFirst seconds into the mission,
//       then WaveBreak seconds after the last wave is beaten: the CoopWave
//       units whose Trigger is objective WaveObjective<w> leave. Once they
//       are all gone (or WaveLimit seconds passed) flag "cleared<w>", after
//       the last "waves_done".
//   ProtectNeeded (l), ProtectBuildings (l), ProtectX<i>/ProtectY<i> (f)
//       The buildings at those points and the allied units are protected:
//       flag "protect_lost" and the mission fails once fewer than
//       ProtectNeeded stand before the waves are done.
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
int GoalsWave();			// waves sent so far, -1 without waves
int GoalsProtected();		// protected targets standing, -1 without

} // namespace coop
