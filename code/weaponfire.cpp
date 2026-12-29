//===========================================================================//
// weaponfire.cpp - One shot of a weapon, from the hit roll to the bolt.      //
//===========================================================================//
#include "mclib.h"

#include "weaponfire.h"

#include "cmponent.h"
#include "mech3d.h"
#include "mover.h"
#include "multplyr.h"
#include "objmgr.h"
#include "terrain.h"
#include "turret.h"
#include "weaponbolt.h"

namespace weaponfire {

bool IsMissile (long masterId) {

	return(MasterComponent::masterList[masterId].getForm() == COMPONENT_FORM_WEAPON_MISSILE);
}

//---------------------------------------------------------------------------

long NodeType (long masterId) {

	if (IsMissile(masterId))
		return(MECH3D_WEAPONTYPE_MISSILE);
	if (MasterComponent::masterList[masterId].getForm() == COMPONENT_FORM_WEAPON_BALLISTIC)
		return(MECH3D_WEAPONTYPE_BALLISTIC);
	return(MECH3D_WEAPONTYPE_ENERGY);
}

//---------------------------------------------------------------------------

// Half of the missiles find their way, all of a streak's; 0: no missiles.
static long missilesOf (long masterId, bool hit) {

	if (!IsMissile(masterId))
		return(0);
	const long launched = MasterComponent::masterList[masterId].getWeaponAmmoAmount();
	if (hit && MasterComponent::masterList[masterId].getWeaponStreak())
		return(launched);
	long missiles = (long)(launched / 2.0 + 0.5);
	if (missiles < 1)
		missiles = 1;
	if (missiles > launched)
		missiles = launched;
	return(missiles);
}

//---------------------------------------------------------------------------

static WeaponShotInfo shotInfo (const Shot& shot, long numMissiles, long hitLocation) {

	Assert(hitLocation != -2, shot.masterId, " weaponfire: Bad Hit Location ");
	float damage = MasterComponent::masterList[shot.masterId].getWeaponDamage();
	if (IsMissile(shot.masterId))
		damage = numMissiles * damage;		// one bolt for all of them
	WeaponShotInfo info;
	info.init(shot.attacker->getWatchID(), shot.masterId, damage, hitLocation, shot.entryAngle);
	return(info);
}

//---------------------------------------------------------------------------
// The host records the shot, to be broadcast with the next update.
static void tellClients (const Shot& shot, bool hit, const Stuff::Vector3D* point, long numMissiles, long hitLocation) {

	if (!MPlayer || !MPlayer->isServer())
		return;

	WeaponFireChunk chunk;
	chunk.init();
	if (point)
		chunk.buildLocationTarget(*point, shot.weaponIndex, hit, numMissiles);
	else if (shot.target->isMover())
		chunk.buildMoverTarget(shot.target, shot.weaponIndex, hit, shot.entryAngle, numMissiles, hitLocation);
	else
		chunk.buildTerrainTarget(shot.target, shot.weaponIndex, hit, numMissiles);
	chunk.pack(shot.attacker);

	// what the clients will read must be what was meant
	WeaponFireChunk readBack;
	readBack.init();
	readBack.data = chunk.data;
	readBack.unpack(shot.attacker);
	if (!chunk.equalTo(&readBack))
		Fatal(shot.masterId, " weaponfire: Bad WeaponFireChunk ");

	if (shot.attacker->isMover())
		((MoverPtr)shot.attacker)->addWeaponFireChunk(CHUNK_SEND, &chunk);
	else
		((TurretPtr)shot.attacker)->addWeaponFireChunk(CHUNK_SEND, &chunk);
}

//---------------------------------------------------------------------------
// To the target, else to the point; neither: nothing to draw.
static void launch (const Shot& shot, WeaponShotInfo& info, GameObjectPtr target, const Stuff::Vector3D* point) {

	WeaponBoltPtr bolt = ObjectManager->createWeaponBolt(MasterComponent::masterList[shot.masterId].getWeaponSpecialEffect());
	if (!bolt) {
		// (only with a mod's effect that is no bolt: the hit lands at once)
		if (target && (!MPlayer || MPlayer->isServer()))
			target->handleWeaponHit(&info, MPlayer != NULL);
		return;
	}
	if (target)
		bolt->connect(shot.attacker, target, &info, shot.sourceHotSpot);
	else if (point)
		bolt->connect(shot.attacker, *point, &info, shot.sourceHotSpot);
}

//---------------------------------------------------------------------------

float Hit (const Shot& shot, long hitLocation) {

	const long numMissiles = missilesOf(shot.masterId, true);
	WeaponShotInfo info = shotInfo(shot, numMissiles, hitLocation);
	const Stuff::Vector3D* point = shot.target ? NULL : shot.point;
	tellClients(shot, true, point, numMissiles, hitLocation);
	const float damage = info.damage;
	launch(shot, info, shot.target, point);
	return(damage);
}

//---------------------------------------------------------------------------

void Miss (const Shot& shot) {

	const long numMissiles = missilesOf(shot.masterId, false);
	WeaponShotInfo info = shotInfo(shot, numMissiles, -1);

	// Try four spots around the target; the last one stays when none is in sight.
	const float missRadius = shot.target ? 25.0f : 5.0f;
	static const float steps[4][2] = { {1.0f, 0.0f}, {-2.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, -2.0f} };
	Stuff::Vector3D spot = shot.target ? shot.target->getPosition() : *shot.point;
	bool inSight = false;
	for (long i = 0; (i < 4) && !inSight; i++) {
		spot.x += steps[i][0] * missRadius;
		spot.y += steps[i][1] * missRadius;
		spot.z = land->getTerrainElevation(spot);
		inSight = shot.attacker->lineOfSight(spot, true);
	}

	tellClients(shot, false, &spot, numMissiles, -1);
	if (inSight) {
		launch(shot, info, NULL, &spot);
		return;
	}
	info.setDamage(0.0f);
	launch(shot, info, shot.target, NULL);
}

//---------------------------------------------------------------------------

void Show (const Shot& shot, long numMissiles, long hitLocation) {

	if (IsMissile(shot.masterId) && (numMissiles <= 0))
		return;
	WeaponShotInfo info = shotInfo(shot, numMissiles, hitLocation);
	launch(shot, info, shot.target, shot.point);
}

//---------------------------------------------------------------------------

long CommanderOf (GameObjectPtr attacker) {

	const long commander = attacker->getCommanderId();
	if ((commander == -1) && attacker->isMover())
		return(((MoverPtr)attacker)->prevCommanderId);
	return(commander);
}

} // namespace weaponfire
