// SPDX-License-Identifier: GPL-3.0-only
#ifndef GOS_BOT_H
#define GOS_BOT_H

// Bot interface (M8, proto/mc2api.proto): the game tells GameOS what an
// outside program may read about the running game. GameOS owns the socket,
// the encoding and the lockstep; the game fills in these structs when asked
// (code/botapi.cpp), on the main thread between game logic steps. Filling
// them must not change the game: no random numbers, no evaluations that
// update state.

#include <stdint.h>
#include <string>
#include <vector>

// std::string first defined under a #pragma pack gets a smaller alignment
// and a different layout in some files (see gameos.hpp)
static_assert(alignof(std::string) == alignof(void*), "std::string defined under #pragma pack");

struct gosBotGameInfo {
    float scenario_time;   // seconds of the current mission
    const char* mission;   // file name of the current mission, or ""
    bool in_mission;       // a mission is being played
};

// fn is called on the main thread between game logic steps
void gos_BotSetGameInfo(void (*fn)(gosBotGameInfo* info));

// ---- Observation (M8 A4) ----

struct gosBotObserveRequest {
    int team = -1;        // the team whose view is wanted; -1: the local player's team
    bool all = false;     // every unit, whatever the team can see (training, tests)
    uint32_t grid = 0;    // terrain height grid of grid x grid samples (0: none)
};

enum gosBotContact {
    GOS_BOT_CONTACT_NONE = 0,   // only with all: the team cannot see it
    GOS_BOT_CONTACT_SENSOR = 1, // on sensors: position only
    GOS_BOT_CONTACT_VISUAL = 2, // in sight: what the player's screen shows
    GOS_BOT_CONTACT_OWN = 3,    // the team's own or an allied unit
};

struct gosBotWeapon {
    std::string name;     // master component name (English)
    bool ready = false;   // not recycling and not destroyed
    int32_t ammo = -1;    // shots left; -1 unlimited
    float range = 0.0f;   // longest range in world units (like x, y; 5 units = 1 metre)
};

struct gosBotUnit {
    uint32_t id = 0;       // stable for the mission (watch id)
    int32_t team = -1;
    int32_t commander = -1;
    std::string name;      // type name, e.g. "Bushwacker" (empty for sensor contacts)
    uint32_t kind = 0;     // 1 mech, 2 vehicle, 3 other mover
    float x = 0, y = 0, z = 0;
    float heading = 0;     // degrees
    float armor = 0, armor_max = 0;
    float internal = 0, internal_max = 0;
    bool destroyed = false;
    bool disabled = false;
    uint32_t contact = GOS_BOT_CONTACT_NONE;
    std::vector<gosBotWeapon> weapons; // own units only
};

struct gosBotObjective {
    std::string title;     // English text
    bool primary = false;
    uint32_t status = 0;   // 0 open, 1 succeeded, 2 failed
    bool has_marker = false;
    float marker_x = 0, marker_y = 0;
};

struct gosBotObservation {
    float scenario_time = 0;
    int32_t team = -1;                 // the team the view belongs to
    float map_x0 = 0, map_y0 = 0;      // world position of the map's top left corner
    float map_size = 0;                // world units across the (square) map
    uint32_t grid = 0;
    std::vector<float> heights;        // grid*grid, row by row from the top left (north west)
    std::vector<gosBotUnit> units;
    std::vector<gosBotObjective> objectives;
};

void gos_BotSetObserver(void (*fn)(const gosBotObserveRequest& req, gosBotObservation* out));

#endif
