// SPDX-License-Identifier: GPL-3.0-only
#include "netmessages.h"

#include "multplyr_wire.h"

namespace netmsg {

static const bool NEEDS_WORLD = true;

static const Message kMessages[] = {
    // room and session
    { MCMSG_CHAT,                    BOTH_WAYS, sizeof(MCMSG_Chat) + 1,              false }, // and at least one byte of text
    { MCMSG_PLAYER_CID,              FROM_HOST, sizeof(MCMSG_PlayerCID),             false },
    { MCMSG_PLAYER_UPDATE,           BOTH_WAYS, sizeof(MCMSG_PlayerUpdate),          false },
    { MCMSG_MISSION_SETTINGS_UPDATE, FROM_HOST, sizeof(MCMSG_MissionSettingsUpdate), false },
    { MCMSG_MISSION_SETUP,           BOTH_WAYS, sizeof(MCMSG_MissionSetup),          false },
    { MCMSG_LEAVE_SESSION,           BOTH_WAYS, sizeof(MCMSG_LeaveSession),          false },
    { MCMSG_END_MISSION,             FROM_HOST, sizeof(MCMSG_EndMission),            false },
    { MCMSG_LOADOUT,                 BOTH_WAYS, sizeof(NetLoadout),                  false },
    { MCMSG_REJOIN,                  FROM_HOST, sizeof(NetRejoin),                   false },

    // orders
    { MCMSG_PLAYER_ORDER,            TO_HOST,   sizeof(MCMSG_PlayerOrder),           false },
    { MCMSG_HOLD_POSITION,           TO_HOST,   sizeof(MCMSG_HoldPosition),          false },
    { MCMSG_PLAYER_ARTILLERY,        TO_HOST,   sizeof(MCMSG_PlayerArtillery),       false },
    { MCMSG_REINFORCEMENT,           BOTH_WAYS, sizeof(MCMSG_Reinforcement),         NEEDS_WORLD },
    { MCMSG_RESUPPLY_CALL,           TO_HOST,   sizeof(NetResupplyCall),             false },

    // the running battle
    { MCMSG_MOVER_UPDATE,            FROM_HOST, sizeof(NetMoverUpdate),              NEEDS_WORLD },
    { MCMSG_TURRET_UPDATE,           FROM_HOST, sizeof(NetTurretUpdate),             NEEDS_WORLD },
    { MCMSG_MOVER_WEAPONFIRE_UPDATE, FROM_HOST, sizeof(NetMoverEventsHeader),        NEEDS_WORLD },
    { MCMSG_TURRET_WEAPONFIRE_UPDATE,FROM_HOST, sizeof(NetMoverEventsHeader),        NEEDS_WORLD },
    { MCMSG_WEAPONHIT_UPDATE,        FROM_HOST, sizeof(NetChunkList),                NEEDS_WORLD },
    { MCMSG_WORLD_UPDATE,            FROM_HOST, sizeof(NetChunkList),                NEEDS_WORLD },
    { MCMSG_AMMO_UPDATE,             FROM_HOST, sizeof(NetAmmoUpdate),               NEEDS_WORLD },

    // new LAN modes
    { MCMSG_COOP_RESULT,             FROM_HOST, sizeof(NetCoopResult),               false },
    { MCMSG_OBJECTIVES,              FROM_HOST, sizeof(NetObjectives),               false },
    { MCMSG_FOG,                     FROM_HOST, sizeof(NetFogRows),                  false },
    { MCMSG_RUN,                     FROM_HOST, sizeof(NetRunState),                 false },
    { MCMSG_RUN_MOD,                 TO_HOST,   sizeof(NetRunMod),                   false },
    { MCMSG_VERSUS,                  FROM_HOST, sizeof(NetVersus),                   false },
    { MCMSG_RESUPPLY,                FROM_HOST, sizeof(NetResupply),                 false },
};

const Message* Find(unsigned char type)
{
    for (const Message& m : kMessages)
        if (m.type == type)
            return &m;
    return nullptr;
}

bool Accepts(unsigned char type, int size, bool iAmHost, bool waitingForWorld)
{
    const Message* m = Find(type);
    if (!m || (size < m->minSize) || (m->direction == (iAmHost ? FROM_HOST : TO_HOST)))
        return false;
    return iAmHost || !waitingForWorld || !m->needsWorld;
}

} // namespace netmsg
