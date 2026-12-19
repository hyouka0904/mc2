// SPDX-License-Identifier: GPL-3.0-only
// The game's side of roguelike runs (code/coop/run.h): the host keeps one
// run per roguelike mode in the user folder (rogue_assault.run,
// rogue_defense.run) so it can carry on another day, chooses the room's map
// from it, gives every player their run money and moves the run on when a
// level ends. The clients only show what the host sends (MCMSG_RUN).
#pragma once

#include "run.h"

namespace coop {

bool IsRogueMode(int mode);
// Every player on one team against the map (co-op and the roguelike modes).
bool IsTeamMode(int mode);
// The map list heading of a map with this GameMode and MissionType.
long ModeHeading(int mode, long missionType);
bool IsModeHeading(long id);

const RunRules& Rules();

// Host. The run of `mode`: loaded from the user folder, else a new one
// (seed: MC2_RUN_SEED, else random).
RunState& HostRun(int mode);
// The room's map for that roguelike mode ("" for other modes).
const char* RunRoomMap(int mode);
// A player's C-Bills for the next level; a player new to the run joins it
// with startMoney.
int RunPlayerMoney(int mode, const char* name, int startMoney);
// The level ended: apply it, save the run and log it.
void RunHostLevelEnded(int mode, const RunReport& report);
// The host picks curse pair 0..2. False when no choice is due.
bool RunHostPick(int mode, int offer);
// The drop tonnage after the run's curses.
int RunDropTonnage(int mode, int tonnage);

// R6: the run's curses and the enemy's blessings in the mission. The host
// gives every unit its multipliers as it appears (code/coop/modifiers.h;
// only the host's numbers count). The extraction time is shortened on
// every machine alike (they all have the run: the host sent it in the room).
void RunMissionReset();
void RunMissionUpdate();
float RunExtractionScale();

// R4: the synergy tags (bits of SynergyTag) of a chassis by its English name.
unsigned RunSynergyTags(const char* chassis);

// What the room shows: the host's run, or what the host sent.
void RunSetView(const RunState& run);
void RunClearView();
const RunState* RunView(int mode);

} // namespace coop
