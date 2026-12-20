// SPDX-License-Identifier: GPL-3.0-only
#ifndef GAMEOS_BOT_PROTO_H
#define GAMEOS_BOT_PROTO_H

// The messages of proto/mc2api.proto, encoded and decoded by hand (protobuf
// wire format: varints and length-delimited fields). Pure functions, no
// sockets: unit_bot_proto tests them.

#include "gos_bot.h"

#include <stdint.h>
#include <string>
#include <vector>

namespace bot_proto {

const uint32_t kApiVersion = 8;
const uint32_t kMaxGrid = 256;
const uint32_t kMaxMessage = 1 << 20; // longer frames close the connection

enum class Kind : uint32_t {
    None = 0,
    // Request
    Ping = 2, GetInfo = 3, Step = 4, Resume = 5, Quit = 6, GetObservation = 7, SendOrders = 8,
};

struct Request {
    uint32_t id = 0;
    Kind kind = Kind::None;
    uint32_t step_count = 0; // Step
    uint32_t view_team = 0;  // GetObservation, SendOrders: team + 1, 0 = the local player's
    std::vector<gosBotOrder> orders; // SendOrders
    bool all = false;
    uint32_t grid = 0;
};

enum class RKind : uint32_t {
    None = 0, Pong = 3, Info = 4, StepDone = 5, Ok = 6, Observation = 7, OrdersDone = 8,
};

struct Info {
    std::string version;
    uint32_t api_version = kApiVersion;
    uint64_t tick = 0;
    float scenario_time = 0.0f;
    std::string mission;
    bool in_mission = false;
    bool lockstep = false;
    uint32_t step_ms = 0;
    int32_t mission_result = 0; // api 8: outside missions, how the last one ended
};

struct Response {
    uint32_t id = 0;
    std::string error;
    RKind kind = RKind::None;
    Info info;                 // Info
    uint64_t tick = 0;         // StepDone
    float scenario_time = 0;   // StepDone
    uint64_t state_hash = 0;   // StepDone
    gosBotObservation obs;     // Observation (its tick is `tick`)
    std::vector<std::string> errors; // OrdersDone
};

// Low-level wire helpers (exposed for the tests)
void putVarint(std::vector<uint8_t>& out, uint64_t v);
bool getVarint(const uint8_t*& p, const uint8_t* end, uint64_t& v);

bool decodeRequest(const uint8_t* data, size_t size, Request& out);
std::vector<uint8_t> encodeRequest(const Request& r);
bool decodeResponse(const uint8_t* data, size_t size, Response& out);
std::vector<uint8_t> encodeResponse(const Response& r);

// 4-byte little-endian length + message
std::vector<uint8_t> frame(const std::vector<uint8_t>& message);
// Takes one complete frame from the front of buf. Returns 1 and fills msg,
// 0 if more bytes are needed, -1 if the frame is too long.
int takeFrame(std::vector<uint8_t>& buf, std::vector<uint8_t>& msg);

} // namespace bot_proto

#endif
