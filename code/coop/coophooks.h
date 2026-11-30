// SPDX-License-Identifier: GPL-3.0-only
// Calls from the mission loop into the new LAN modes' systems.
#pragma once

namespace coop {

// Each simulation step (not while paused): advances status effects and
// applies damage over time. Does nothing while no unit has effects.
void UpdateUnitEffects(float frameLength);

} // namespace coop

namespace coop {

// M2 S3: refills the ammo of player units within `radius` world units of
// (x, y) (radius < 0: everywhere), through the units' own refit rules.
// The host only; clients get the result in the ammo update. Returns how
// many units took ammo.
long ResupplyArea(float x, float y, float radius);

} // namespace coop
