// SPDX-License-Identifier: GPL-3.0-only
// Calls from the mission loop into the new LAN modes' systems.
#pragma once

namespace coop {

// Each simulation step (not while paused): advances status effects and
// applies damage over time. Does nothing while no unit has effects.
void UpdateUnitEffects(float frameLength);

} // namespace coop
