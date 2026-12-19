// SPDX-License-Identifier: GPL-3.0-only
// Fog of war grid (M4 G9): marking, rows sent to clients, counts.
#include "mc2test.h"
#include "foggrid.h"

using coop::FogGrid;

TEST(foggrid_mark_disc)
{
    FogGrid g;
    g.reset(120);
    CHECK_EQ(g.count(), 0);
    const int added = g.markDisc(60, 60, 5);
    CHECK_EQ(added, g.count());
    CHECK(g.get(60, 60) && g.get(65, 60) && g.get(60, 55));
    CHECK(!g.get(66, 60) && !g.get(64, 64));  // 4*4+4*4 > 25
    CHECK_EQ(g.markDisc(60, 60, 5), 0);       // nothing new
    CHECK(g.rowDirty(55) && g.rowDirty(65) && !g.rowDirty(54));
    // the edge clips
    g.reset(120);
    g.markDisc(0, 0, 3);
    CHECK(g.get(0, 0) && g.get(3, 0) && !g.get(119, 119));
}

TEST(foggrid_rows_round_trip)
{
    FogGrid host, client;
    host.reset(120);
    client.reset(120);
    host.markDisc(10, 20, 7);
    host.markDisc(100, 90, 12);
    uint8_t row[32];
    for (int y = 0; y < host.side(); y++) {
        if (!host.rowDirty(y))
            continue;
        host.packRow(y, row);
        CHECK(client.unpackRow(y, row));
        CHECK(!client.unpackRow(y, row));  // same row again: no change
        host.clearDirty(y);
    }
    CHECK_EQ(client.count(), host.count());
    for (int y = 0; y < 120; y++)
        for (int x = 0; x < 120; x++)
            CHECK_EQ(client.get(x, y), host.get(x, y));
    CHECK_EQ(client.permille(), host.permille());
    CHECK(host.permille() > 0 && host.permille() < 1000);
}

TEST(foggrid_full_and_clear)
{
    FogGrid g;
    g.reset(16);
    g.markDisc(8, 8, 40);
    CHECK_EQ(g.count(), 256);
    CHECK_EQ(g.permille(), 1000);
    g.clear();
    CHECK_EQ(g.count(), 0);
    CHECK(!g.rowDirty(3));
}
