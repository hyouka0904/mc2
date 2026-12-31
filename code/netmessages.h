// SPDX-License-Identifier: GPL-3.0-only
// The LAN messages the game handles, as one table: who may send each, its
// smallest size and whether it needs a running world. A new message is a
// line there, a case in MultiPlayer::processNetMessage and its structure in
// code/netlayout.cpp.
#pragma once

namespace netmsg {

enum Direction {
    FROM_HOST,      // clients take it, the host ignores it
    TO_HOST,        // the host takes it, clients ignore it
    BOTH_WAYS,
};

struct Message {
    unsigned char type;     // MCMSG_*
    Direction direction;
    int minSize;            // shorter ones are dropped; handlers may read this much
    bool needsWorld;        // no use to a client that waits for its rejoin snapshot (F14)
};

// Null for a type nobody handles.
const Message* Find(unsigned char type);

// Whether this machine handles a message of that type and size now.
bool Accepts(unsigned char type, int size, bool iAmHost, bool waitingForWorld);

} // namespace netmsg
