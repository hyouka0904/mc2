// SPDX-License-Identifier: GPL-3.0-only
// Game side of the new LAN modes' status effects (code/coop/modifiers.h).
#include "coop/coophooks.h"
#include "gos_env.h"
#include "coop/modifiers.h"
#include "coop/gamerules.h"

#include "gameobj.h"
#include "multplyr.h"
#include "objmgr.h"
#include "mover.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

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
		|| !gos_Env(GosEnv::COOP_TEST_BURN))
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

long ResupplyArea(float x, float y, float radius)
{
	if (!ObjectManager || (MPlayer && !MPlayer->isServer()))
		return 0;
	long n = 0;
	for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
		MoverPtr mover = ObjectManager->getMover(i);
		if (!mover || !mover->getExists() || mover->isDestroyed() || mover->isDisabled())
			continue;
		const long cid = mover->getCommanderId();
		// players' units only (a co-op map's enemy force has a commander too)
		if (cid < 0 || cid >= MAX_MC_PLAYERS || (MPlayer && MPlayer->playerInfo[cid].commanderID < 0))
			continue;
		if (radius >= 0.0f) {
			Stuff::Vector3D pos = mover->getPosition();
			const float dx = pos.x - x, dy = pos.y - y;
			if (dx * dx + dy * dy > radius * radius)
				continue;
		}
		bool needs = false;
		for (long t = 0; t < mover->getNumAmmoTypes(); t++)
			needs = needs || (mover->getAmmoTypeTotal(t) < mover->getAmmoTypeStart(t));
		if (!needs)
			continue;
		for (long t = 0; t < mover->getNumAmmoTypes(); t++)
			mover->setAmmoTypeTotal(t, mover->getAmmoTypeStart(t));
		n++;
	}
	return n;
}

// Test aid (run_net_test.py --scenario ammo): MC2_COOP_TEST_SUPPLY=<seconds>
// refills every player unit once at that mission time, like a called-in
// supply drop over the whole map.
static void TestSupply()
{
	static float doneAt = -1.0f;
	if (scenarioTime < doneAt)
		doneAt = -1.0f;
	const char* when = gos_Env(GosEnv::COOP_TEST_SUPPLY);
	if (doneAt >= 0.0f || !when || !MPlayer || !IsNewGameMode(MPlayer->missionSettings)
		|| scenarioTime < (float)atof(when))
		return;
	doneAt = scenarioTime;
	printf("[coop] test supply refilled %ld units\n", ResupplyArea(0.0f, 0.0f, -1.0f));
	fflush(stdout);
}

namespace {
struct Splash {
	uint32_t	attacker;
	uint32_t	target;		// the unit hit first, spared
	float		x, y, radius, damage;
};
std::vector<Splash> g_splash;
} // namespace

void OnWeaponHit(uint32_t unit, const _WeaponShotInfo* shot)
{
	if (!shot || !shot->attackerWID || shot->masterId < 0 || (MPlayer && !MPlayer->isServer()))
		return;
	const HitEffects* h = ClassHitEffects(shot->attackerWID, WeaponClassOf(shot->masterId));
	if (!h || shot->damage <= 0.0f)
		return;
	static float logged[5] = {-1, -1, -1, -1, -1};	// mission time an effect was last logged
	auto note = [&](int k, const char* what) {
		if (logged[k] >= 0.0f && scenarioTime >= logged[k])
			return;
		logged[k] = scenarioTime;
		printf("[run] hit effect %s: unit %u by %u\n", what, unit, (unsigned)shot->attackerWID);
		fflush(stdout);
	};
	StatusEffect e;
	e.source = shot->attackerWID;
	if (h->mark > 0.0f) {
		e.kind = EFFECT_MARKED;
		e.strength = h->mark;
		e.duration = h->markSeconds;
		AddEffect(unit, e);
		note(0, "mark");
	}
	if (h->burn > 0.0f) {
		e.kind = EFFECT_DAMAGE_OVER_TIME;
		e.strength = h->burn;
		e.duration = h->burnSeconds;
		AddEffect(unit, e);
		note(1, "burn");
	}
	if (h->ion > 0.0f) {
		e.kind = EFFECT_STAT;
		e.stat = STAT_ACCURACY;
		e.strength = 0.25f;
		e.duration = h->ion;
		AddEffect(unit, e);
		note(2, "ion");
	}
	if (h->selfJam > 0.0f && RandomNumber(1000) < (long)(h->selfJam * 1000.0f)) {
		e.kind = EFFECT_STAT;
		e.stat = STAT_ACCURACY;
		e.strength = 0.25f;
		e.duration = h->selfJamSeconds;
		e.source = 0x4a414d;	// one jam at a time
		AddEffect(shot->attackerWID, e);
		note(3, "jam");
	}
	if (h->splash > 0.0f && g_splash.size() < 64) {
		GameObjectPtr obj = ObjectManager ? ObjectManager->getByWatchID(unit) : NULL;
		if (obj) {
			const Stuff::Vector3D pos = obj->getPosition();
			g_splash.push_back({static_cast<uint32_t>(shot->attackerWID), unit, pos.x, pos.y, h->splashRadius, shot->damage * h->splash});
			note(4, "splash");
		}
	}
}

// The queued splash: every other unit near the first one takes a share,
// with no weapon (masterId -1), so a splash never splashes again.
static void ApplySplash()
{
	if (g_splash.empty() || !ObjectManager)
		return;
	std::vector<Splash> splash;
	splash.swap(g_splash);
	for (const Splash& s : splash) {
		for (long i = 0; i < ObjectManager->getNumMovers(); i++) {
			MoverPtr mover = ObjectManager->getMover(i);
			if (!mover || !mover->getExists() || mover->isDestroyed() || mover->getWatchID() == s.target
				|| mover->getWatchID() == s.attacker)
				continue;
			const Stuff::Vector3D pos = mover->getPosition();
			const float dx = pos.x - s.x, dy = pos.y - s.y;
			if (dx * dx + dy * dy > s.radius * s.radius)
				continue;
			GameObjectPtr attacker = ObjectManager->getByWatchID(s.attacker);
			// no friendly splash
			if (attacker && attacker->getTeam() && mover->getTeam() == attacker->getTeam())
				continue;
			WeaponShotInfo shot;
			shot.init(s.attacker, -1, s.damage, mover->calcHitLocation(attacker, -1, ATTACKSOURCE_WEAPONFIRE, 0), 0);
			if (shot.damage > 0.0f)
				mover->handleWeaponHit(&shot, (MPlayer != NULL));
		}
	}
}

void UpdateUnitEffects(float frameLength)
{
	// the host decides; clients see the results through the unit sync
	if (MPlayer && !MPlayer->isServer())
		return;
	TestBurn();
	TestSupply();
	ApplySplash();
	if (Active())
		UpdateEffects(frameLength, DamageOverTime, nullptr);
}

} // namespace coop
