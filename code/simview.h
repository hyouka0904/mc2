// SPDX-License-Identifier: GPL-3.0-only
// What the simulation may know about the camera.
//
// In the original the picture reaches into the battle in two ways, kept here:
//   - shots start and hit at the unit's weapon and hit nodes, and a unit that
//     is off screen has no node positions: its own position stands in, so a
//     shot lands a step earlier or later;
//   - a withdrawing unit, and the crew of a captured vehicle, go once they are
//     off screen.
// The simulation asks these functions and nothing else about the view. A
// replay therefore needs the recorded camera (replay.h).
//
// MC2_SIM_OFFSCREEN (tests): the simulation takes everything as off screen, so
// the camera must not change the battle at all. run_replay_test.py plays a
// battle with the camera held elsewhere: a new read of the view that does not
// come through here makes it diverge.
#ifndef SIMVIEW_H
#define SIMVIEW_H

#include "stuff/stuff.hpp"

class GameObject;

namespace simview {

// `inView`: what the unit's recalcBounds said this step
bool OnScreen(bool inView);

// Where a shot from `owner` leaves, and where one at `target` arrives (a
// 'Mech is hit left when `hotSpot` is set, otherwise right)
Stuff::Vector3D MuzzleSpot(GameObject* owner, long hotSpot);
Stuff::Vector3D HitSpot(GameObject* target, long hotSpot);
// Where a destroyed building blows up
Stuff::Vector3D BlastSpot(GameObject* building);
// How high a turret looks and shoots from
float TurretSightZ(GameObject* turret);

} // namespace simview

#endif
