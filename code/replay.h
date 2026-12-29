// SPDX-License-Identifier: GPL-3.0-only
// Replays and state hashes (M8 A2).
//
//   mc2 -mission <name> -record <file>   writes what the player (or a bot)
//                                        ordered, step by step
//   mc2 -replay <file>                   plays the same mission again with
//                                        those orders; the player can watch
//                                        but not order
//   mc2 -replay <file> -replay-check     ... and quits at the recorded end:
//                                        status 0 when every recorded state
//                                        hash matched, 3 when not
//
// The simulation is deterministic: logic runs in fixed steps (A0) and the
// random generator restarts from the recorded state when the mission loads,
// so the same orders at the same steps give the same game. The file is text:
// a header (version, mission, random state, step length), then one line per
// order, queued order, queue switch or start, watch id given to a target,
// camera the player moved (what is in view changes the simulation), pause
// change and every 60 steps a hash of the state. A replay follows the recorded
// camera until its viewer moves it (with -replay-check always). Not recorded
// yet: support powers (air strikes, vehicles from the support menu): using one
// marks the file, and a replay of it warns that it can differ from there. Only
// single player missions started with -mission.
#ifndef REPLAY_H
#define REPLAY_H

#include <stdint.h>

class GameObject;
class TacticalOrder;
class Mover;
class MechWarrior;

namespace replay {

// Command line: true when argv[i] was ours (i is moved past its value).
// -replay sets the mission to start.
bool ParseArg(int argc, char** argv, int& i, char* missionName, bool& startMission);

bool Recording();
bool Replaying();

// Before a -mission quick start loads: restarts the random generator from
// the recorded state (or records it)
void MissionLoading(const char* missionName);

// Mission::update, around the interface update: orders recorded for this
// step go in before, pause changes are recorded after
void BeforeInterface();
void AfterInterface(bool paused);
// The end of Mission::update
void EndStep();
// The mission ended or the game quits
void Finish(const char* why);

// Hooks for player orders. Return false to drop the order: during a replay
// only the recorded orders reach the units.
// Mover::handleTacticalOrder holds one while it runs; `allowed` false: drop
// the order.
struct OrderScope {
	OrderScope(Mover* mover, const TacticalOrder& order, long priority, bool queue);
	~OrderScope();
	bool allowed = true;
	bool counted = false;
};
bool QueuedOrder(MechWarrior* pilot, const TacticalOrder& order);
bool QueueSwitch(MechWarrior* pilot, int kind, bool setting); // kind 'x' execute, 'l' loop
// MechWarrior::executeTacOrderQueue: recorded when the player's input calls
// it, not when the pilot's own update does
bool QueueRun(MechWarrior* pilot);
// Support powers are not replayed: recording marks the file, a replay
// blocks them. Returns false to block.
bool SupportPower(const char* what);

// GameObjectManager::setWatchID. An order at a building nothing has targeted
// yet gives it the next watch id, and ids given later depend on that: those
// given outside the simulation (by the player's input or a bot) are recorded.
// Returns false to give none: a replay gives only the recorded ones there.
bool GivesWatchId(GameObject* obj);

// The simulation is paused for this step: the recorded pause during a replay
bool SimPaused(bool live);

// A hash of the simulation state: units (position, heading, damage, order),
// buildings' damage, mission time and the random generator
uint64_t StateHash();

} // namespace replay

#endif
