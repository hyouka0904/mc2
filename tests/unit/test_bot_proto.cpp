// SPDX-License-Identifier: GPL-3.0-only
// Tests for the hand-written protobuf codec of the bot interface
// (proto/mc2api.proto, GameOS/gameos/bot/bot_proto.*). The expected bytes
// are what protoc-generated code produces for the same messages.

#include "mc2test.h"

#include "bot/bot_proto.h"

#include <vector>

using namespace bot_proto;

static std::vector<uint8_t> bytes(std::initializer_list<int> b) {
    std::vector<uint8_t> v;
    for (int x : b)
        v.push_back((uint8_t)x);
    return v;
}

TEST(bot_proto_varint)
{
    std::vector<uint8_t> out;
    putVarint(out, 150);
    CHECK(out == bytes({0x96, 0x01}));
    out.clear();
    putVarint(out, 0xffffffffffffffffull);
    CHECK_EQ(out.size(), (size_t)10);
    const uint8_t* p = out.data();
    uint64_t v = 0;
    CHECK(getVarint(p, out.data() + out.size(), v));
    CHECK(v == 0xffffffffffffffffull);
    // truncated
    const uint8_t cut[] = {0x96};
    p = cut;
    CHECK(!getVarint(p, cut + 1, v));
}

TEST(bot_proto_request_bytes)
{
    Request r;
    r.id = 150;
    r.kind = Kind::Step;
    r.step_count = 30;
    // id = 150, step { count = 30 }
    CHECK(encodeRequest(r) == bytes({0x08, 0x96, 0x01, 0x22, 0x02, 0x08, 0x1e}));
    Request ping;
    ping.id = 1;
    ping.kind = Kind::Ping;
    CHECK(encodeRequest(ping) == bytes({0x08, 0x01, 0x12, 0x00}));
}

TEST(bot_proto_request_round_trip_and_unknown_fields)
{
    // id = 7, an unknown varint field 15, an unknown string field 16,
    // step { count = 5, unknown fixed32 field 9 }
    const std::vector<uint8_t> in = bytes({0x08, 0x07, 0x78, 0x2a, 0x82, 0x01, 0x02, 'h', 'i',
                                           0x22, 0x07, 0x08, 0x05, 0x4d, 1, 2, 3, 4});
    Request r;
    CHECK(decodeRequest(in.data(), in.size(), r));
    CHECK_EQ(r.id, 7u);
    CHECK(r.kind == Kind::Step);
    CHECK_EQ(r.step_count, 5u);

    for (Kind k : {Kind::GetInfo, Kind::Resume, Kind::Quit}) {
        Request q;
        q.id = 99;
        q.kind = k;
        const std::vector<uint8_t> b = encodeRequest(q);
        Request back;
        CHECK(decodeRequest(b.data(), b.size(), back));
        CHECK(back.kind == k);
        CHECK_EQ(back.id, 99u);
    }
}

TEST(bot_proto_malformed)
{
    Request r;
    const std::vector<uint8_t> short_len = bytes({0x08, 0x01, 0x22, 0x05, 0x08});
    CHECK(!decodeRequest(short_len.data(), short_len.size(), r));
    const std::vector<uint8_t> group = bytes({0x0b});
    CHECK(!decodeRequest(group.data(), group.size(), r));
    const std::vector<uint8_t> zero_field = bytes({0x00, 0x01});
    CHECK(!decodeRequest(zero_field.data(), zero_field.size(), r));
}

TEST(bot_proto_response_round_trip)
{
    Response r;
    r.id = 3;
    r.kind = RKind::Info;
    r.info.version = "0.1.2";
    r.info.tick = 1234567;
    r.info.scenario_time = 12.5f;
    r.info.mission = "mc2_01";
    r.info.in_mission = true;
    r.info.lockstep = true;
    r.info.step_ms = 33;
    const std::vector<uint8_t> b = encodeResponse(r);
    Response back;
    CHECK(decodeResponse(b.data(), b.size(), back));
    CHECK(back.kind == RKind::Info);
    CHECK_EQ(back.id, 3u);
    CHECK(back.info.version == "0.1.2");
    CHECK_EQ(back.info.api_version, kApiVersion);
    CHECK(back.info.tick == 1234567);
    CHECK(back.info.scenario_time == 12.5f);
    CHECK(back.info.mission == "mc2_01");
    CHECK(back.info.in_mission);
    CHECK(back.info.lockstep);
    CHECK_EQ(back.info.step_ms, 33u);

    Response done;
    done.id = 4;
    done.kind = RKind::StepDone;
    done.tick = 30;
    done.scenario_time = 1.0f;
    // id = 4, step_done { tick = 30, scenario_time = 1.0f }
    CHECK(encodeResponse(done) == bytes({0x08, 0x04, 0x2a, 0x07, 0x08, 0x1e, 0x15, 0x00, 0x00, 0x80, 0x3f}));

    Response err;
    err.id = 5;
    err.error = "no";
    const std::vector<uint8_t> e = encodeResponse(err);
    CHECK(e == bytes({0x08, 0x05, 0x12, 0x02, 'n', 'o'}));
    CHECK(decodeResponse(e.data(), e.size(), back));
    CHECK(back.error == "no");
    CHECK(back.kind == RKind::None);
}

TEST(bot_proto_framing)
{
    std::vector<uint8_t> buf = frame(bytes({1, 2, 3}));
    CHECK(buf == bytes({3, 0, 0, 0, 1, 2, 3}));
    std::vector<uint8_t> two = frame(bytes({9}));
    buf.insert(buf.end(), two.begin(), two.end() - 1); // second frame not complete yet
    std::vector<uint8_t> msg;
    CHECK_EQ(takeFrame(buf, msg), 1);
    CHECK(msg == bytes({1, 2, 3}));
    CHECK_EQ(takeFrame(buf, msg), 0);
    buf.push_back(9);
    CHECK_EQ(takeFrame(buf, msg), 1);
    CHECK(msg == bytes({9}));
    CHECK(buf.empty());
    std::vector<uint8_t> huge = bytes({0, 0, 0, 0x7f});
    CHECK_EQ(takeFrame(huge, msg), -1);
}

