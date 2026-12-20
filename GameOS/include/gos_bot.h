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
    uint64_t state_hash;   // hash of the simulation state (M8 A2), 0 outside missions
    int mission_result;    // outside missions: the last mission's end, 1 won, -1 lost, 0 none or draw
};

// fn is called on the main thread between game logic steps
void gos_BotSetGameInfo(void (*fn)(gosBotGameInfo* info));

// The game calls this when a mission ends: a Step in progress ends with
// this game logic step, so the bot sees the end (the mission is gone at
// once, and a game started with -mission quits on the next step).
void gos_BotMissionEnded();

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

struct gosBotBuilding {
    uint32_t id = 0;       // object id for ATTACK and CAPTURE orders
    int32_t team = -1;     // -1: nobody's
    std::string name;
    uint32_t kind = 1;     // 1 building, 2 turret
    float x = 0, y = 0;
    bool destroyed = false;
    bool capturable = false; // the observing team can capture it now
};

struct gosBotObjective {
    std::string title;     // English text
    bool primary = false;
    uint32_t status = 0;   // 0 open, 1 succeeded, 2 failed
    bool has_marker = false;
    float marker_x = 0, marker_y = 0;
    std::vector<uint32_t> targets; // api 5: ids of the units / buildings its conditions are about
};

struct gosBotCapturePoint {
    float x = 0, y = 0;
    int32_t base = -1;     // the side whose base it is, -1 neutral
    int32_t owner = -1;
    int32_t capturer = -1;
    uint32_t progress_ms = 0;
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
    std::vector<gosBotBuilding> buildings; // turrets, owned and capturable buildings
    int32_t explored = -1;             // api 6: share of the map the team explored, in thousandths; -1 no fog of war
    std::vector<gosBotCapturePoint> points; // api 7: versus maps (M7)
    std::vector<uint32_t> bars;        // api 7: victory bar per side, units x 1000
    uint32_t versus_mode = 0;          // api 7: 0 none, 1 capture, 2 annihilate
    uint32_t bar_target = 0;           // api 7: victory units to win, x 1000
};

void gos_BotSetObserver(void (*fn)(const gosBotObserveRequest& req, gosBotObservation* out));

// ---- Orders (M8 A5) ----

enum gosBotOrderKind {
    GOS_BOT_ORDER_MOVE = 0,         // to (x, y); several units spread around it
    GOS_BOT_ORDER_ATTACK = 1,       // the unit or building `target`
    GOS_BOT_ORDER_ATTACK_POINT = 2, // fire at (x, y)
    GOS_BOT_ORDER_STOP = 3,
    GOS_BOT_ORDER_JUMP = 4,         // jump jets to (x, y)
    GOS_BOT_ORDER_CAPTURE = 5,      // walk into the building `target` to capture it
};

struct gosBotOrder {
    std::vector<uint32_t> units;    // unit ids (gosBotUnit::id)
    uint32_t kind = GOS_BOT_ORDER_MOVE;
    float x = 0, y = 0;
    uint32_t target = 0;            // object id: a unit id, or a building's
    bool walk = false;              // walk instead of run
};

// Gives the order to the units, as the player's clicks do; returns "" or
// why it was refused. team: the team the bot plays (-1: the local player's).
void gos_BotSetOrderHandler(std::string (*fn)(int team, const gosBotOrder& order));

#endif
