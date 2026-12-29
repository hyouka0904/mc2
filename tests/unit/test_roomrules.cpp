// SPDX-License-Identifier: GPL-3.0-only
// The LAN room's rules (code/roomrules.h).
#include "mc2test.h"
#include "roomrules.h"

#include <cstring>

namespace {

MissionSettings Settings()
{
	MissionSettings s;
	memset(&s, 0, sizeof(s));
	strcpy(s.map, "mc2_m01");
	s.defaultCBills = 150000;
	s.dropWeight = 300;
	s.timeLimit = -1.0f;
	s.maxPlayers = 8;
	s.preparationRevision = 5;
	return s;
}

struct Room {
	MissionSettings s = Settings();
	MC2Player players[MAX_MC_PLAYERS];

	Room()
	{
		memset(players, 0, sizeof(players));
		for (MC2Player& p : players)
			p.commanderID = -1;
	}
	MC2Player& join(int cid, int team)
	{
		MC2Player& p = players[cid];
		p.commanderID = (char)cid;
		p.player = 100 + cid;
		p.team = (char)team;
		p.cBills = 150000;
		p.ready = true;
		p.preparedRevision = 5;
		p.loadoutCost = 90000;
		return p;
	}
};

} // namespace

TEST(numbers_step_within_their_limits)
{
	MissionSettings s = Settings();
	room::Step(s, room::DROP_WEIGHT, 1);
	CHECK_EQ(s.dropWeight, 310);
	s.dropWeight = 1195;
	room::Step(s, room::DROP_WEIGHT, 1);
	CHECK_EQ(s.dropWeight, 1200);
	CHECK(!room::CanStep(s, room::DROP_WEIGHT, 1));
	s.dropWeight = 1290;	// typed
	room::Step(s, room::DROP_WEIGHT, -1);
	CHECK_EQ(s.dropWeight, 1280);
	s.dropWeight = 35;
	room::Step(s, room::DROP_WEIGHT, -1);
	CHECK_EQ(s.dropWeight, 30);
	CHECK(!room::CanStep(s, room::DROP_WEIGHT, -1));

	s.defaultCBills = 52000;
	room::Step(s, room::CBILLS, -1);
	CHECK_EQ(s.defaultCBills, 50000);
	CHECK(!room::CanStep(s, room::CBILLS, -1));
	CHECK(room::CanStep(s, room::CBILLS, 1));

	s.resourcePoints = 400;
	room::Step(s, room::RESOURCE_POINTS, -1);
	CHECK_EQ(s.resourcePoints, 0);
	CHECK(!room::CanStep(s, room::RESOURCE_POINTS, -1));
}

TEST(time_limit_goes_from_none_to_a_minute_and_from_five_to_none)
{
	MissionSettings s = Settings();
	CHECK(!room::CanStep(s, room::TIME_LIMIT, -1));
	room::Step(s, room::TIME_LIMIT, 1);
	CHECK_EQ(s.timeLimit, 60.0f);
	s.timeLimit = 360.0f;
	room::Step(s, room::TIME_LIMIT, -1);
	CHECK_EQ(s.timeLimit, 300.0f);
	room::Step(s, room::TIME_LIMIT, -1);
	CHECK_EQ(s.timeLimit, -1.0f);
	s.timeLimit = 3600.0f;
	CHECK(!room::CanStep(s, room::TIME_LIMIT, 1));
}

TEST(typed_values_use_the_boxes_units_and_are_fixed_up)
{
	MissionSettings s = Settings();
	room::Enter(s, room::CBILLS, 200);
	CHECK_EQ(s.defaultCBills, 200000);
	room::Enter(s, room::TIME_LIMIT, 10);
	CHECK_EQ(s.timeLimit, 600.0f);
	CHECK(!room::Fix(s));
	room::Enter(s, room::CBILLS, 1);
	room::Enter(s, room::DROP_WEIGHT, 5);
	CHECK(room::Fix(s));
	CHECK_EQ(s.defaultCBills, 50000);
	CHECK_EQ(s.dropWeight, 30);
}

TEST(hill_missions_always_have_a_time_limit)
{
	MissionSettings s = Settings();
	room::Fix(s);
	CHECK_EQ(s.timeLimit, -1.0f);
	s.missionType = MISSION_TYPE_KING_OF_THE_HILL;
	room::Fix(s);
	CHECK_EQ(s.timeLimit, 300.0f);
}

TEST(everyone_present_must_be_ready_with_a_drop_that_counts)
{
	Room r;
	r.join(0, 0);
	MC2Player& p = r.join(1, 1);
	CHECK(room::AllReady(r.players, r.s));
	p.away = true;
	CHECK(!room::AllReady(r.players, r.s));
	p.away = false;
	p.loadoutCost = 150001;		// more than the player has
	CHECK(!room::AllReady(r.players, r.s));
	p.loadoutCost = 0;
	r.s.preparationRevision++;	// the host changed a setting
	CHECK(!room::AllReady(r.players, r.s));
	r.players[0].preparedRevision = r.s.preparationRevision;
	p.leftSession = true;
	CHECK(room::AllReady(r.players, r.s));
}

TEST(original_game_needs_opponents_new_modes_do_not)
{
	Room r;
	r.join(0, 0);
	CHECK(!room::CanPlay(r.s, r.players, 0));
	CHECK(room::CanPlay(r.s, r.players, 1));
	CHECK(!room::CanPlay(r.s, r.players, 2));
	r.join(3, 0);
	CHECK(!room::CanPlay(r.s, r.players, 0));	// one team
	r.players[3].team = 1;
	CHECK(room::CanPlay(r.s, r.players, 0));
	r.s.maxPlayers = 1;
	CHECK(!room::CanPlay(r.s, r.players, 0));
	CHECK(!room::CanPlay(r.s, r.players, 1));
	r.s.maxPlayers = 8;
	r.s.map[0] = 0;
	CHECK(!room::CanPlay(r.s, r.players, 0));
}

TEST(preparation_counts_until_the_room_or_the_player_changes)
{
	Room r;
	MC2Player& me = r.join(0, 0);
	me.ready = false;
	room::Preparation prep;
	CHECK(!prep.current(r.s, me));
	prep.make(r.s, me, "");
	CHECK(prep.current(r.s, me, ""));
	CHECK(!prep.current(r.s, me, "shop7"));		// a run rerolled the shop
	CHECK(!prep.ready(r.s, me));
	prep.finish(r.s, me, true, 60000, 300);
	CHECK(me.ready);
	CHECK_EQ(me.loadoutCost, 90000);
	CHECK(prep.ready(r.s, me));

	me.away = true;
	CHECK(!prep.ready(r.s, me));
	me.away = false;
	me.team = 1;
	CHECK(!prep.ready(r.s, me));
	me.team = 0;
	me.faction = 2;
	CHECK(!prep.ready(r.s, me));
	me.faction = 0;
	r.s.preparationRevision++;
	CHECK(!prep.ready(r.s, me));
	r.s.preparationRevision--;
	CHECK(prep.ready(r.s, me));

	CHECK(prep.cancel(me));
	CHECK(!me.ready);
	CHECK(!prep.ready(r.s, me));
	CHECK(!prep.cancel(me));	// nothing left to tell the others
}

TEST(drop_without_pilot_too_heavy_or_too_dear_does_not_pass)
{
	Room r;
	MC2Player& me = r.join(0, 0);
	room::Preparation prep;
	prep.make(r.s, me, "");
	prep.finish(r.s, me, false, 60000, 300);
	CHECK(!me.ready);
	CHECK_EQ(me.loadoutCost, 0);
	prep.finish(r.s, me, true, -1, 300);
	CHECK(!me.ready);
	prep.finish(r.s, me, true, 60000, 301);
	CHECK(!me.ready);
	me.away = true;
	prep.finish(r.s, me, true, 60000, 300);
	CHECK(!me.ready);
	CHECK_EQ(me.loadoutCost, 90000);
}

TEST(changed_budget_keeps_a_drop_it_still_pays_for)
{
	Room r;
	MC2Player& me = r.join(0, 0);
	room::Preparation prep;
	CHECK_EQ(prep.followBudget(me, 0), 0);
	prep.make(r.s, me, "");
	me.cBills = 100000;
	CHECK_EQ(prep.followBudget(me, 60000), -50000);		// 90000 spent
	CHECK(prep.current(r.s, me));
	me.cBills = 80000;
	CHECK_EQ(prep.followBudget(me, 10000), 0);
	CHECK(!prep.current(r.s, me));
}
