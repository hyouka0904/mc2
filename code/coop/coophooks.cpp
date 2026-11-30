// SPDX-License-Identifier: GPL-3.0-only
// Game side of the new LAN modes' status effects (code/coop/modifiers.h).
#include "coop/coophooks.h"
#include "coop/modifiers.h"

#include "gameobj.h"
#include "multplyr.h"
#include "objmgr.h"
#include "mover.h"

#include <cstdio>
#include <cstdlib>

extern MultiPlayer* MPlayer;
extern float scenarioTime;

namespace coop {

static void DamageOverTime(uint32_t unit, float damage, void*)
{
	GameObjectPtr obj = ObjectManager ? ObjectManager->getByWatchID(unit) : NULL;
	if (!obj || obj->isDestroyed()) {
		RemoveUnit(unit);
		return;
	}
	WeaponShotInfo shot;
	// like a mine: no attacker, a hit location of the unit's choosing
	shot.init(0, -2, damage, obj->calcHitLocation(NULL, -1, ATTACKSOURCE_MINE, 0), 0);
	if (shot.damage > 0.0f)
		obj->handleWeaponHit(&shot, (MPlayer != NULL));
}

// Test aid (scripts/run_net_test.py --scenario effects): MC2_COOP_TEST_BURN=1
// sets every player unit on fire 20 seconds into a new-mode game, so the
// hooks and the one-team end of the mission can be checked end to end.
static void TestBurn()
{
	static float appliedAt = -1.0f;
	if (scenarioTime < appliedAt)
		appliedAt = -1.0f;		// a new mission
	if (appliedAt >= 0.0f || scenarioTime < 20.0f || !MPlayer || !IsNewGameMode(MPlayer->missionSettings)
		|| !getenv("MC2_COOP_TEST_BURN"))
		return;
	appliedAt = scenarioTime;
	StatusEffect burn;
	burn.kind = EFFECT_DAMAGE_OVER_TIME;
	burn.strength = 4.0f;
	burn.duration = 600.0f;
	long n = 0;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		const long cid = mover ? mover->getCommanderId() : -1;
		if (cid >= 0 && cid < MAX_MC_PLAYERS && MPlayer->playerInfo[cid].commanderID > -1
			&& AddEffect(mover->getWatchID(), burn))
			n++;
	}
	printf("[coop] test burn on %ld units\n", n);
	fflush(stdout);
}

void UpdateUnitEffects(float frameLength)
{
	// the host decides; clients see the results through the unit sync
	if (MPlayer && !MPlayer->isServer())
		return;
	TestBurn();
	if (Active())
		UpdateEffects(frameLength, DamageOverTime, nullptr);
}

} // namespace coop
