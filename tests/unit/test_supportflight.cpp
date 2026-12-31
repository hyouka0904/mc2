// SPDX-License-Identifier: GPL-3.0-only
// When a support transport drops, recovers and leaves (code/supportflight.h).
#include "mc2test.h"
#include "supportflight.h"

using namespace support;

namespace {

Flight Vtol(float frame, bool delivered)
{
	return Flight{ false, frame, 0, false, delivered, true, false };
}

Flight Karnov(long gesture, bool inTransition, bool delivered, bool mechLost, bool timeOver)
{
	return Flight{ true, 0.0f, gesture, inTransition, delivered, mechLost, timeOver };
}

} // namespace

TEST(VtolDropsOnceAndLeaves)
{
	// played frame by frame, as the game does
	bool delivered = false;
	int drops = 0, droppedAt = -1, goneAt = -1;
	for (int frame = 0; frame < 400 && goneAt < 0; frame++) {
		const Step step = NextStep(Vtol((float)frame, delivered));
		if (step == DROP_VEHICLE) {
			drops++;
			droppedAt = frame;
			delivered = true;
		}
		else if (step == GONE)
			goneAt = frame;
		else
			CHECK_EQ((int)step, (int)FLY_ON);
	}
	CHECK_EQ(drops, 1);
	CHECK_EQ(droppedAt, 145);
	CHECK_EQ(goneAt, 300);
}

TEST(VtolNeverLeavesWithItsVehicle)
{
	// one long step past both marks: the vehicle comes first
	CHECK_EQ((int)NextStep(Vtol(350.0f, false)), (int)DROP_VEHICLE);
	CHECK_EQ((int)NextStep(Vtol(350.0f, true)), (int)GONE);
}

TEST(KarnovRecoversTheMech)
{
	CHECK_EQ((int)NextStep(Karnov(LANDING, true, false, false, false)), (int)FLY_ON);
	CHECK_EQ((int)NextStep(Karnov(LANDING, false, false, false, false)), (int)START_RECOVERY);
	CHECK_EQ((int)NextStep(Karnov(HOVERING, false, false, false, false)), (int)FLY_ON);
	CHECK_EQ((int)NextStep(Karnov(HOVERING, false, false, false, true)), (int)RECOVER_MECH);
	CHECK_EQ((int)NextStep(Karnov(HOVERING, true, true, false, true)), (int)FLY_ON);
	CHECK_EQ((int)NextStep(Karnov(HOVERING, false, true, false, true)), (int)FLY_AWAY);
	CHECK_EQ((int)NextStep(Karnov(LEAVING, true, true, false, true)), (int)FLY_ON);
	CHECK_EQ((int)NextStep(Karnov(LEAVING, false, true, false, true)), (int)GONE);
}

TEST(KarnovLeavesWhenTheMechIsLost)
{
	CHECK_EQ((int)NextStep(Karnov(HOVERING, false, false, true, false)), (int)FLY_AWAY);
	CHECK_EQ((int)NextStep(Karnov(LEAVING, false, false, true, false)), (int)GONE);
}
