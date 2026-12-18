// SPDX-License-Identifier: GPL-3.0-only
#ifndef GOS_BOT_H
#define GOS_BOT_H

// Bot interface (M8 A3, proto/mc2api.proto): the game tells GameOS what an
// outside program may read about the running game. GameOS owns the socket
// and the lockstep; the game only fills in this struct when asked.

struct gosBotGameInfo {
    float scenario_time;   // seconds of the current mission
    const char* mission;   // file name of the current mission, or ""
    bool in_mission;       // a mission is being played
};

// fn is called on the main thread between game logic steps
void gos_BotSetGameInfo(void (*fn)(gosBotGameInfo* info));

#endif
