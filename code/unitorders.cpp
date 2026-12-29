// SPDX-License-Identifier: GPL-3.0-only
#include "unitorders.h"

#include "mclib.h"
#include "comndr.h"
#include "mover.h"
#include "multplyr.h"
#include "tacordr.h"
#include "team.h"
#include "warrior.h"

namespace unitorders {

static bool hostDecides (void) {

	return(MPlayer && !MPlayer->isServer());
}

bool IsCommanded (Mover* unit) {

	return(unit->isSelected() && (unit->getCommander()->getId() == Commander::home->getId()));
}

void CarryOut (Mover* unit, TacticalOrder& order, When when) {

	order.pack(NULL, NULL);
	if (when == NOW) {
		unit->handleTacticalOrder(order);
		return;
	}
	if (when == WAY_POINT)
		unit->getPilot()->setExecutingQueue(false);
	unit->getPilot()->addQueuedTacOrder(order);
	if (when == QUEUED)
		unit->getPilot()->setExecutingQueue(true);
}

void Give (Mover* unit, TacticalOrder& order, When when) {

	if (hostDecides()) {
		MPlayer->sendPlayerOrder(order, unit, when == WAY_POINT);
		return;
	}
	order.attackParams.range = (FireRangeType)unit->attackRange;
	CarryOut(unit, order, when);
}

void StartWayPoints (Mover* unit) {

	if (hostDecides()) {
		TacticalOrder order;
		order.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_WAYPOINTS_DONE);
		MPlayer->sendPlayerOrder(order, unit, false);
		return;
	}
	unit->getPilot()->setExecutingQueue(true);
	unit->getPilot()->executeTacOrderQueue();
}

void SetSuppressionFire (Mover* unit, bool on) {

	unit->suppressionFire = on;
	if (!on && hostDecides()) {
		// a wait order clears it on the host
		TacticalOrder order;
		order.init(ORDER_ORIGIN_PLAYER, TACTICAL_ORDER_WAIT);
		MPlayer->sendPlayerOrder(order, unit, false);
	}
}

void CarryOutRange (Mover* unit, bool fireFromHere) {

	TacticalOrder* order = unit->getPilot()->getCurTacOrder();
	if (order->code == TACTICAL_ORDER_NONE)
		return;
	order->attackParams.range = (FireRangeType)unit->attackRange;
	order->attackParams.pursue = (unit->attackRange != FIRERANGE_CURRENT) && !fireFromHere;
	CarryOut(unit, *order, NOW);
}

void ApplyRangeToCommanded (bool fireFromHere) {

	if (hostDecides()) {
		MPlayer->sendHoldPosition();
		return;
	}
	for (long i = 0; i < Team::home->getRosterSize(); i++)
		if (IsCommanded(Team::home->getMover(i)))
			CarryOutRange(Team::home->getMover(i), fireFromHere);
}

} // namespace unitorders
