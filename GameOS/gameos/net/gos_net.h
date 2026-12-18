// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// Thin networking layer for LAN multiplayer. The game only talks to this
// header; ENet (thirdparty/enet) is an implementation detail of gos_net.cpp.
//
//  - GosNetSession: one host (server, up to maxPeers clients) or one client
//    connection. Two channels: reliable+ordered and unreliable (sequenced).
//    Peer ids are small integers. On a client the server is always peer 0.
//  - Room discovery uses the game port too: a scanner sends a small query
//    datagram (broadcast on the LAN, or to one address for "direct IP") and
//    every host answers with its discovery payload (an opaque blob the game
//    fills in). No second port is needed.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum { GOS_NET_DEFAULT_PORT = 27015 };

enum gosNetChannel {
    gosNet_Reliable = 0,
    gosNet_Unreliable = 1,
};

enum gosNetEventType {
    gosNetEv_None = 0,
    gosNetEv_Connect,
    gosNetEv_Disconnect, // clean disconnect or timeout
    gosNetEv_Receive,
};

struct gosNetEvent {
    gosNetEventType type = gosNetEv_None;
    int peer = -1;
    std::vector<uint8_t> data;
};

struct gosNetRoom {
    std::string address; // dotted IPv4
    uint16_t port = 0;
    std::vector<uint8_t> payload;
};

// ENet is initialised on first use; this is only needed to free it early.
void gos_NetGlobalShutdown();

// This machine's LAN IPv4 address (the one used for the default route), or
// "127.0.0.1" when there is no network. Sends no packets.
std::string gos_NetLocalAddress();

struct gosNetInterface {
    std::string address;   // dotted IPv4
    std::string broadcast; // subnet broadcast (e.g. 192.168.1.255)
    std::string name;      // adapter name (eth0, Wi-Fi, tailscale0), UTF-8
};

// Every active, non-loopback IPv4 interface. The one carrying the default
// route (gos_NetLocalAddress) comes first. Empty when there is no network.
std::vector<gosNetInterface> gos_NetLocalInterfaces();

// "192.168.1.23, 10.0.0.5" for the UI, or "127.0.0.1" with no network.
std::string gos_NetLocalAddressList();

class GosNetSession {
public:
    GosNetSession();
    ~GosNetSession();
    GosNetSession(const GosNetSession&) = delete;
    GosNetSession& operator=(const GosNetSession&) = delete;

    // Start a server on port (0.0.0.0). maxPeers is the number of clients.
    bool host(uint16_t port, int maxPeers);
    // Begin connecting to a server; completion arrives as gosNetEv_Connect
    // (peer 0) or gosNetEv_Disconnect on failure. host may be a name or IP.
    bool join(const char* host, uint16_t port);
    // Pump the connection; returns true and fills ev while events are pending.
    // timeoutMs > 0 waits for the first event up to that long.
    bool poll(gosNetEvent* ev, uint32_t timeoutMs = 0);

    bool send(int peer, const void* data, size_t len, gosNetChannel ch);
    // To every connected peer except exceptPeer (-1: none).
    void broadcast(const void* data, size_t len, gosNetChannel ch, int exceptPeer = -1);
    void flush();
    // Graceful disconnect of one peer (server) or of the server (client).
    void disconnect(int peer);
    // Disconnect everyone, flush, and free the socket.
    void shutdown();

    bool active() const { return host_ != nullptr; }
    bool isServer() const { return server_; }
    bool connected(int peer) const;
    int maxPeers() const;
    int connectedCount() const;
    std::string peerAddress(int peer) const;
    uint32_t peerRoundTripMs(int peer) const;
    // Bytes this machine put on the wire (ENet headers and resends
    // included); a 32-bit counter that wraps, so use differences.
    uint32_t totalSentBytes() const;
    // Seconds without traffic before a peer counts as gone (default 10).
    void setTimeout(uint32_t ms);

    // Server only: reply payload for discovery queries.
    void setDiscoveryPayload(const void* data, size_t len);

    // Test aid: hold every message this session sends for lagMs and drop
    // lossPercent of the datagrams it receives (ENet resends the reliable
    // ones), as a slow, lossy network would. The default comes from
    // MC2_NET_SIM_LAG_MS and MC2_NET_SIM_LOSS.
    void setSimulation(uint32_t lagMs, uint32_t lossPercent);

    // Used internally by the ENet intercept callback.
    int handleRawPacket(void* host);

private:
    struct Delayed {
        uint32_t due;
        int peer;
        gosNetChannel ch;
        std::vector<uint8_t> data;
    };
    bool sendNow(int peer, const void* data, size_t len, gosNetChannel ch);
    void releaseDelayed(bool all);

    void* host_ = nullptr; // ENetHost*
    bool server_ = false;
    uint32_t timeoutMs_ = 10000;
    std::vector<uint8_t> discovery_;
    uint32_t lagMs_ = 0;
    uint32_t lossPercent_ = 0;
    uint32_t lossRng_ = 0x2545f491u;
    std::vector<Delayed> delayed_; // in sending order
};

class GosNetScanner {
public:
    GosNetScanner();
    ~GosNetScanner();
    GosNetScanner(const GosNetScanner&) = delete;
    GosNetScanner& operator=(const GosNetScanner&) = delete;

    bool open();
    void close();
    // address == nullptr: LAN broadcast (255.255.255.255 and every
    // interface's subnet broadcast) plus loopback; otherwise that host.
    void query(const char* address, uint16_t port = GOS_NET_DEFAULT_PORT);
    // Returns true while answers are pending.
    bool poll(gosNetRoom* room);

private:
    intptr_t socket_ = -1;
};

// Discovery datagrams start with these 4 bytes (query / answer).
extern const uint8_t gosNetQueryMagic[4];
extern const uint8_t gosNetAnswerMagic[4];
