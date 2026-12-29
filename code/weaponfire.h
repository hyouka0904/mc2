//===========================================================================//
// weaponfire.h - One shot of a weapon, from the hit roll to the bolt.        //
//===========================================================================//
#ifndef WEAPONFIRE_H
#define WEAPONFIRE_H

#include "gameobj.h"

// Mechs, vehicles and turrets each roll their own hit (fireWeapon) and then
// come here. The deciding machine (single player, or the LAN host) calls Hit
// or Miss: they work out the damage, tell the clients and send the bolt off;
// the damage lands when the bolt arrives. A client is told and calls Show.
namespace weaponfire {

struct Shot {
	GameObjectPtr			attacker;
	long					masterId;		// the weapon (MasterComponent::masterList)
	long					weaponIndex;	// its number in the LAN messages
	GameObjectPtr			target;			// NULL: fires at point
	const Stuff::Vector3D*	point;
	float					entryAngle;
	long					sourceHotSpot;
};

bool IsMissile (long masterId);

// MECH3D_WEAPONTYPE_* of the weapon, to ask an appearance for a weapon node.
long NodeType (long masterId);

// Returns the damage on its way. hitLocation: -1 without a target.
float Hit (const Shot& shot, long hitLocation);

// The bolt goes to a spot beside the target that the attacker can see, or
// without damage to the target when there is none.
void Miss (const Shot& shot);

void Show (const Shot& shot, long numMissiles, long hitLocation);

// The commander an attacker fights for, or did until it lost its commander;
// -1: none.
long CommanderOf (GameObjectPtr attacker);

} // namespace weaponfire

#endif
