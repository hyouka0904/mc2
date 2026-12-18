//***************************************************************************
// Match stats (F12); see matchstats.h.
//***************************************************************************

#include "matchstats.h"
#include "mclib.h"
#include "gameobj.h"
#include "mover.h"
#include "multplyr.h"
#include "objmgr.h"
#include "team.h"

namespace matchstats {

static float g_dealt[kMaxCommanders];
static float g_taken[kMaxCommanders];

static bool ValidCommander (long cid) {
	return((cid >= 0) && (cid < kMaxCommanders));
}

void Reset (void) {
	for (long i = 0; i < kMaxCommanders; i++)
		g_dealt[i] = g_taken[i] = 0.0f;
}

void NoteHit (GameObject* target, long attackerWID, float damage) {
	// after the end the results are fixed (the clients got them with END_MISSION)
	if (!target || (damage <= 0.0f) || (MPlayer && (!MPlayer->isServer() || MPlayer->endMission)))
		return;
	GameObjectPtr attacker = ObjectManager ? ObjectManager->getByWatchID(attackerWID) : NULL;
	if (attacker == target)
		return;
	const long targetCID = target->getCommanderId();
	if (ValidCommander(targetCID))
		g_taken[targetCID] += damage;
	if (!attacker)
		return;
	long attackerCID = attacker->getCommanderId();
	if ((attackerCID == -1) && attacker->isMover())
		attackerCID = ((MoverPtr)attacker)->prevCommanderId;
	if (!ValidCommander(attackerCID) || (attackerCID == targetCID))
		return;
	// Shooting your own side (force fire) is not damage dealt.
	if (attacker->getTeam() && (attacker->getTeam() == target->getTeam()))
		return;
	g_dealt[attackerCID] += damage;
}

long DamageDealt (long cid) {
	return(ValidCommander(cid) ? (long)(g_dealt[cid] + 0.5f) : 0);
}

long DamageTaken (long cid) {
	return(ValidCommander(cid) ? (long)(g_taken[cid] + 0.5f) : 0);
}

void SetFromHost (long cid, long dealt, long taken) {
	if (!ValidCommander(cid))
		return;
	g_dealt[cid] = (float)dealt;
	g_taken[cid] = (float)taken;
}

} // namespace matchstats
