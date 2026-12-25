// SPDX-License-Identifier: GPL-3.0-only
// Supply crates of the new LAN modes (code/coop/resupply.h, ROADMAP M2 S3).
#include "mc2test.h"
#include "resupply.h"

using namespace coop;

TEST(crates_add_and_pick_the_nearest)
{
	ResupplyState s;
	CHECK_EQ(CrateCount(s), 0);
	CHECK_EQ(CrateFor(s, 0.0f, 0.0f, 0), -1);
	const int a = AddCrate(s, 0.0f, 0.0f, 0, CRATE_CALLED);
	const int b = AddCrate(s, 100.0f, 0.0f, 0, CRATE_AIRDROP);
	const int c = AddCrate(s, 90.0f, 0.0f, 1, CRATE_SALVAGE);
	CHECK_EQ(CrateCount(s), 3);
	CHECK_EQ(s.crates[a].charges, 4);
	CHECK_EQ(s.crates[b].charges, 8);
	CHECK_EQ(s.crates[c].charges, 1);
	CHECK_EQ(CrateFor(s, 80.0f, 0.0f, 0), b);		// the nearest of its team
	CHECK_EQ(CrateFor(s, 80.0f, 0.0f, 1), c);
	CHECK_EQ(CrateFor(s, 0.0f, kCratePickup + 1.0f, 0), -1);	// too far from every crate
	CHECK_EQ(CrateFor(s, -kCratePickup - 1.0f, 0.0f, 0), -1);
	CHECK_EQ(CrateFor(s, 0.0f, 0.0f, 2), -1);
}

TEST(charges_run_out)
{
	ResupplyState s;
	const int a = AddCrate(s, 0.0f, 0.0f, 0, CRATE_CALLED);
	for (int i = 0; i < 3; i++)
		CHECK(!UseCharge(s, a));
	CHECK(UseCharge(s, a));
	CHECK_EQ(CrateCount(s), 0);
	CHECK_EQ(CrateFor(s, 0.0f, 0.0f, 0), -1);
	CHECK(!UseCharge(s, a));
	CHECK(!UseCharge(s, -1));
	CHECK(!UseCharge(s, kMaxCrates));
}

TEST(full_list_drops_the_oldest)
{
	ResupplyState s;
	for (int i = 0; i < kMaxCrates; i++)
		AddCrate(s, (float)i * 1000.0f, 0.0f, 0, CRATE_SALVAGE);
	CHECK_EQ(CrateCount(s), kMaxCrates);
	const int slot = AddCrate(s, -5000.0f, 0.0f, 0, CRATE_CALLED);
	CHECK_EQ(slot, 0);						// the first one went, in its place
	CHECK_EQ(CrateCount(s), kMaxCrates);
	CHECK(s.crates[1].x == 1000.0f);		// the others keep their slots
	CHECK(s.crates[slot].x == -5000.0f);
	// a crate used up in the middle, then refilled: it is the newest now
	UseCharge(s, 5);
	CHECK_EQ(AddCrate(s, 1.0f, 0.0f, 0, CRATE_SALVAGE), 5);
	CHECK_EQ(AddCrate(s, 2.0f, 0.0f, 0, CRATE_SALVAGE), 1);	// then the oldest left
}

TEST(call_cooldown_and_points)
{
	ResupplyState s;
	CHECK_EQ(TryCall(s, 0, 10.0f, false, 90.0f, 5000, 2000), CALL_OFF);
	CHECK_EQ(TryCall(s, -1, 10.0f, true, 90.0f, 5000, 2000), CALL_OFF);
	CHECK_EQ(TryCall(s, kResupplyPlayers, 10.0f, true, 90.0f, 5000, 2000), CALL_OFF);
	CHECK_EQ(TryCall(s, 0, 10.0f, true, 90.0f, 1999, 2000), CALL_POINTS);
	CHECK(CooldownLeft(s, 0, 10.0f) == 0.0f);		// a refused call costs no time
	CHECK_EQ(TryCall(s, 0, 10.0f, true, 90.0f, 2000, 2000), CALL_OK);
	CHECK(CooldownLeft(s, 0, 40.0f) == 60.0f);
	CHECK_EQ(TryCall(s, 0, 99.0f, true, 90.0f, 9000, 2000), CALL_COOLDOWN);
	CHECK_EQ(TryCall(s, 1, 99.0f, true, 90.0f, 9000, 2000), CALL_OK);	// each player has their own
	CHECK_EQ(TryCall(s, 0, 100.0f, true, 90.0f, 9000, 2000), CALL_OK);
	ResupplyReset(s);
	CHECK(CooldownLeft(s, 0, 101.0f) == 0.0f);
}

TEST(a_unit_takes_a_charge_at_three_quarters)
{
	CHECK(!NeedsAmmo(100, 100));
	CHECK(!NeedsAmmo(76, 100));
	CHECK(NeedsAmmo(75, 100));
	CHECK(NeedsAmmo(0, 100));
	CHECK(!NeedsAmmo(0, 0));		// a weapon without ammo
}

TEST(salvage_is_repeatable)
{
	ResupplyState a, b;
	int drops = 0;
	for (int i = 0; i < 400; i++) {
		const bool x = SalvageDrop(a, 4);
		CHECK_EQ(x, SalvageDrop(b, 4));
		drops += x ? 1 : 0;
	}
	CHECK(drops > 60 && drops < 140);	// about one in four
	CHECK(SalvageDrop(a, 1));
	CHECK(!SalvageDrop(a, 0));
}
