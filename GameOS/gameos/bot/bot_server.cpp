// SPDX-License-Identifier: GPL-3.0-only
#include "bot_server.h"
#include "bot_proto.h"
#include "gos_bot.h"

#include <chrono>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
static const sock_t kNoSock = INVALID_SOCKET;
static void close_sock(sock_t s) { closesocket(s); }
static bool would_block() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static void set_nonblocking(sock_t s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
static const sock_t kNoSock = -1;
static void close_sock(sock_t s) { close(s); }
static bool would_block() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
static void set_nonblocking(sock_t s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#endif

namespace {

void (*g_info_fn)(gosBotGameInfo*) = nullptr;
void (*g_observe_fn)(const gosBotObserveRequest&, gosBotObservation*) = nullptr;
std::string (*g_order_fn)(int, const gosBotOrder&) = nullptr;

struct State {
    sock_t listener = kNoSock;
    sock_t client = kNoSock;
    std::vector<uint8_t> in;
    std::string version;
    uint32_t step_us = 0;
    bool lockstep = false;
    uint32_t budget = 0;
    uint32_t step_id = 0;   // id of the Step being run
    bool quit = false;
    bool ending = false;    // the game wants to quit; holdExit keeps the client answered
    std::chrono::steady_clock::time_point last_request;
};
State& g = *new State; // never destroyed: the main loop may poll during exit

gosBotGameInfo game_info() {
    gosBotGameInfo gi = {0.0f, "", false, 0, 0};
    if (g_info_fn)
        g_info_fn(&gi);
    if (!gi.mission)
        gi.mission = "";
    return gi;
}

void drop_client(const char* why) {
    if (g.client == kNoSock)
        return;
    close_sock(g.client);
    g.client = kNoSock;
    g.in.clear();
    g.budget = 0;
    if (g.lockstep)
        fprintf(stderr, "[bot] client gone (%s): the game logic runs on its own again\n", why);
    else
        fprintf(stderr, "[bot] client gone (%s)\n", why);
    g.lockstep = false;
}

void send_response(const bot_proto::Response& r) {
    if (g.client == kNoSock)
        return;
    const std::vector<uint8_t> out = bot_proto::frame(bot_proto::encodeResponse(r));
    size_t sent = 0;
    int stalls = 0;
    while (sent < out.size()) {
        const int n = (int)send(g.client, (const char*)out.data() + sent, (int)(out.size() - sent), 0);
        if (n > 0) {
            sent += (size_t)n;
        } else if (n < 0 && would_block() && ++stalls < 100000) {
            continue; // small messages: the buffer frees up at once
        } else {
            drop_client("send failed");
            return;
        }
    }
}

void handle(const bot_proto::Request& req, uint64_t tick) {
    bot_proto::Response r;
    r.id = req.id;
    g.last_request = std::chrono::steady_clock::now();
    switch (req.kind) {
    case bot_proto::Kind::Ping:
        r.kind = bot_proto::RKind::Pong;
        break;
    case bot_proto::Kind::GetInfo: {
        const gosBotGameInfo gi = game_info();
        r.kind = bot_proto::RKind::Info;
        r.info.version = g.version;
        r.info.tick = tick;
        r.info.scenario_time = gi.scenario_time;
        r.info.mission = gi.mission;
        r.info.in_mission = gi.in_mission;
        r.info.lockstep = g.lockstep;
        r.info.step_ms = (g.step_us + 500) / 1000;
        r.info.mission_result = gi.mission_result;
        break;
    }
    case bot_proto::Kind::Step:
        if (g.ending) {
            r.error = "the game has ended";
            break;
        }
        if (!g.lockstep)
            fprintf(stderr, "[bot] lockstep: the game logic waits for Step requests\n");
        g.lockstep = true;
        g.budget = req.step_count ? req.step_count : 1;
        g.step_id = req.id;
        return; // answered by stepRan
    case bot_proto::Kind::Resume:
        if (g.lockstep)
            fprintf(stderr, "[bot] resumed: the game logic runs on its own again\n");
        g.lockstep = false;
        r.kind = bot_proto::RKind::Ok;
        break;
    case bot_proto::Kind::GetObservation: {
        gosBotObserveRequest oreq;
        oreq.team = (int)req.view_team - 1;
        oreq.all = req.all;
        oreq.grid = req.grid < bot_proto::kMaxGrid ? req.grid : bot_proto::kMaxGrid;
        r.kind = bot_proto::RKind::Observation;
        r.tick = tick;
        if (g_observe_fn && game_info().in_mission)
            g_observe_fn(oreq, &r.obs);
        else
            r.obs.scenario_time = game_info().scenario_time; // no mission: nothing to see
        break;
    }
    case bot_proto::Kind::SendOrders: {
        r.kind = bot_proto::RKind::OrdersDone;
        const bool playing = game_info().in_mission;
        for (const gosBotOrder& o : req.orders)
            r.errors.push_back(!playing ? "no mission" : g_order_fn ? g_order_fn((int)req.view_team - 1, o) : "no orders");
        break;
    }
    case bot_proto::Kind::Quit:
        fprintf(stderr, "[bot] quit requested\n");
        g.quit = true;
        r.kind = bot_proto::RKind::Ok;
        break;
    default:
        r.error = "unknown request";
        break;
    }
    send_response(r);
}

} // namespace

void gos_BotSetGameInfo(void (*fn)(gosBotGameInfo* info)) { g_info_fn = fn; }
void gos_BotMissionEnded() {
    if (g.lockstep && g.budget > 1)
        g.budget = 1; // the step running now answers the Step
}
void gos_BotSetOrderHandler(std::string (*fn)(int, const gosBotOrder&)) { g_order_fn = fn; }
void gos_BotSetObserver(void (*fn)(const gosBotObserveRequest&, gosBotObservation*)) { g_observe_fn = fn; }

namespace bot_server {

bool start(uint16_t port, const char* version, uint32_t step_us) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "[bot] WSAStartup failed\n");
        return false;
    }
#endif
    g.version = version ? version : "";
    g.step_us = step_us;
    g.listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g.listener == kNoSock) {
        fprintf(stderr, "[bot] cannot create a socket\n");
        return false;
    }
    int on = 1;
    setsockopt(g.listener, SOL_SOCKET, SO_REUSEADDR, (const char*)&on, sizeof(on));
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // never reachable from other machines
    if (bind(g.listener, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(g.listener, 1) != 0) {
        fprintf(stderr, "[bot] cannot listen on 127.0.0.1:%u\n", port);
        close_sock(g.listener);
        g.listener = kNoSock;
        return false;
    }
    set_nonblocking(g.listener);
    // the bot has the game from its first step: runs repeat exactly
    g.lockstep = true;
    fprintf(stderr, "[bot] listening on 127.0.0.1:%u (api %u); the game logic waits for Step requests\n", port,
            bot_proto::kApiVersion);
    return true;
}

void stop() {
    drop_client("game ends");
    if (g.listener != kNoSock) {
        close_sock(g.listener);
        g.listener = kNoSock;
    }
}

bool running() { return g.listener != kNoSock; }

void poll(uint64_t tick) {
    if (g.listener == kNoSock)
        return;
    if (g.client == kNoSock) {
        const sock_t c = accept(g.listener, nullptr, nullptr);
        if (c == kNoSock)
            return;
        set_nonblocking(c);
        int on = 1;
        setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char*)&on, sizeof(on));
        g.client = c;
        fprintf(stderr, "[bot] client connected\n");
    }
    for (;;) {
        char buf[4096];
        const int n = (int)recv(g.client, buf, sizeof(buf), 0);
        if (n > 0) {
            g.in.insert(g.in.end(), (uint8_t*)buf, (uint8_t*)buf + n);
            continue;
        }
        if (n == 0) {
            drop_client("closed");
            return;
        }
        if (!would_block()) {
            drop_client("receive failed");
            return;
        }
        break;
    }
    // one Step at a time: the rest waits until its steps have run
    while (g.client != kNoSock && g.budget == 0 && !g.quit) {
        std::vector<uint8_t> msg;
        const int got = bot_proto::takeFrame(g.in, msg);
        if (got < 0) {
            drop_client("message too long");
            return;
        }
        if (got == 0)
            return;
        bot_proto::Request req;
        if (!bot_proto::decodeRequest(msg.data(), msg.size(), req)) {
            bot_proto::Response r;
            r.error = "malformed request";
            send_response(r);
            continue;
        }
        handle(req, tick);
    }
}

bool lockstep() { return g.lockstep; }
uint32_t stepBudget() { return g.lockstep ? g.budget : 0; }

void stepRan(uint64_t tick) {
    if (!g.lockstep || g.budget == 0)
        return;
    if (--g.budget)
        return;
    bot_proto::Response r;
    r.id = g.step_id;
    r.kind = bot_proto::RKind::StepDone;
    r.tick = tick;
    const gosBotGameInfo gi = game_info();
    r.scenario_time = gi.scenario_time;
    r.state_hash = gi.state_hash;
    send_response(r);
}

bool quitRequested() { return g.quit; }

bool holdExit(uint64_t tick) {
    if (g.client == kNoSock || !g.lockstep || g.quit)
        return false;
    const auto now = std::chrono::steady_clock::now();
    if (!g.ending) {
        g.ending = true;
        g.last_request = now;
        fprintf(stderr, "[bot] the game ends: answering the client until it leaves\n");
    }
    if (now - g.last_request > std::chrono::seconds(30))
        return false;
    poll(tick);
    return g.client != kNoSock && !g.quit;
}

} // namespace bot_server
