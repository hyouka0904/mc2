// SPDX-License-Identifier: GPL-3.0-only
// See simview.h.
#include "simview.h"

#include "gameobj.h"
#include "gos_env.h"

namespace simview {

static bool everythingOffScreen()
{
	static const bool off = gos_Env(GosEnv::SIM_OFFSCREEN) != nullptr;
	return off;
}

bool OnScreen(bool inView)
{
	return inView && !everythingOffScreen();
}

Stuff::Vector3D MuzzleSpot(GameObject* owner, long hotSpot)
{
	return everythingOffScreen() ? owner->getPosition() : owner->getPositionFromHS(hotSpot);
}

Stuff::Vector3D HitSpot(GameObject* target, long hotSpot)
{
	if (everythingOffScreen())
		return target->getPosition();
	if (!target->isMech())
		return target->getPositionFromHS(hotSpot);
	return hotSpot ? target->getAppearance()->getHitNodeLeft() : target->getAppearance()->getHitNodeRight();
}

Stuff::Vector3D BlastSpot(GameObject* building)
{
	return everythingOffScreen() ? building->getPosition() : building->getAppearance()->getHitNode();
}

float TurretSightZ(GameObject* turret)
{
	return everythingOffScreen() ? turret->getPosition().z : turret->getAppearance()->getWeaponNodePosition(0).z;
}

} // namespace simview
