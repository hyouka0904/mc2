// SPDX-License-Identifier: GPL-3.0-only
// LAN games only start between builds with the same wire stamp
// (NetWireStamp, code/netlayout.h): MC2_NET_PROTOCOL_STAMP plus a hash of
// the sizes of every structure that travels over the network, so a size
// change makes a new stamp by itself. The hash must be the same on every
// platform (Linux, Windows, macOS play together): this test records it once.
// When a structure changed size on purpose, set kCurrent to the hash this
// test prints. Changes inside a field (the bit layout of a chunk, a new enum
// value) do not change sizes: bump MC2_NET_PROTOCOL_STAMP for those by hand.
#include "mc2test.h"
#include "netlayout.h"

#include <cstdio>
#include <cstring>

static const uint32_t kCurrent = 0xa2083afdu;

TEST(net_layout_is_the_same_on_every_platform)
{
    uint32_t h = NetLayoutHash();
    std::printf("net layout: %08x, wire stamp %s\n", (unsigned)h, NetWireStamp());
    CHECK_EQ(h, kCurrent);
}

TEST(wire_stamp_carries_the_layout_and_fits_the_messages)
{
    const char* stamp = NetWireStamp();
    CHECK(std::strlen(stamp) <= 14);	// versionStamp / protocol are char[15]
    CHECK(std::strchr(stamp, '.') != nullptr);
    CHECK(std::strncmp(stamp, "MC2NET-", 7) == 0);
}
