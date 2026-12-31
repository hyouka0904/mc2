// SPDX-License-Identifier: GPL-3.0-only
// Which LAN messages a machine takes (code/netmessages.h).
#include "mc2test.h"
#include "netmessages.h"
#include "multplyr_wire.h"

using netmsg::Accepts;

static const bool HOST = true, CLIENT = false, WAITING = true, PLAYING = false;
static const int BIG = 10000;

TEST(only_the_host_may_tell_what_happens)
{
    const unsigned char fromHost[] = { MCMSG_MOVER_UPDATE, MCMSG_WORLD_UPDATE, MCMSG_WEAPONHIT_UPDATE,
        MCMSG_END_MISSION, MCMSG_MISSION_SETTINGS_UPDATE, MCMSG_PLAYER_CID, MCMSG_RUN, MCMSG_REJOIN };
    for (unsigned char type : fromHost) {
        CHECK(Accepts(type, BIG, CLIENT, PLAYING));
        CHECK(!Accepts(type, BIG, HOST, PLAYING));
    }
}

TEST(only_the_host_takes_orders)
{
    const unsigned char toHost[] = { MCMSG_PLAYER_ORDER, MCMSG_HOLD_POSITION, MCMSG_PLAYER_ARTILLERY,
        MCMSG_RUN_MOD, MCMSG_RESUPPLY_CALL };
    for (unsigned char type : toHost) {
        CHECK(Accepts(type, BIG, HOST, PLAYING));
        CHECK(!Accepts(type, BIG, CLIENT, PLAYING));
    }
}

TEST(chat_and_room_go_both_ways)
{
    const unsigned char both[] = { MCMSG_CHAT, MCMSG_PLAYER_UPDATE, MCMSG_MISSION_SETUP, MCMSG_LEAVE_SESSION,
        MCMSG_LOADOUT, MCMSG_REINFORCEMENT };
    for (unsigned char type : both) {
        CHECK(Accepts(type, BIG, HOST, PLAYING));
        CHECK(Accepts(type, BIG, CLIENT, PLAYING));
    }
}

TEST(short_messages_are_dropped)
{
    CHECK(!Accepts(MCMSG_PLAYER_ORDER, (int)sizeof(MCMSG_PlayerOrder) - 1, HOST, PLAYING));
    CHECK(Accepts(MCMSG_PLAYER_ORDER, (int)sizeof(MCMSG_PlayerOrder), HOST, PLAYING));
    CHECK(!Accepts(MCMSG_MOVER_UPDATE, (int)sizeof(NetMoverUpdate) - 1, CLIENT, PLAYING));
    CHECK(!Accepts(MCMSG_CHAT, (int)sizeof(MCMSG_Chat), HOST, PLAYING));    // no text
    for (int type = 0; type < 256; type++)
        CHECK(!Accepts((unsigned char)type, 0, HOST, PLAYING) && !Accepts((unsigned char)type, 0, CLIENT, PLAYING));
}

TEST(a_player_coming_back_waits_for_the_world)
{
    CHECK(!Accepts(MCMSG_MOVER_UPDATE, BIG, CLIENT, WAITING));
    CHECK(!Accepts(MCMSG_REINFORCEMENT, BIG, CLIENT, WAITING));
    CHECK(!Accepts(MCMSG_AMMO_UPDATE, BIG, CLIENT, WAITING));
    CHECK(Accepts(MCMSG_REJOIN, BIG, CLIENT, WAITING));
    CHECK(Accepts(MCMSG_CHAT, BIG, CLIENT, WAITING));
    CHECK(Accepts(MCMSG_END_MISSION, BIG, CLIENT, WAITING));
}

TEST(what_nobody_handles_is_dropped)
{
    CHECK(!Accepts(MCMSG_START_MISSION, BIG, HOST, PLAYING));    // a client must not start the host's battle
    CHECK(!Accepts(MCMSG_UNUSED_PAUSE, BIG, CLIENT, PLAYING));
    CHECK(!Accepts(255, BIG, HOST, PLAYING));
}

TEST(each_message_has_one_line)
{
    for (int type = 0; type < 256; type++) {
        const netmsg::Message* m = netmsg::Find((unsigned char)type);
        CHECK(!m || (m->type == type));
        CHECK(!m || (m->minSize > 0));
    }
}
