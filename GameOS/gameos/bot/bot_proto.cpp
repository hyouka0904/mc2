// SPDX-License-Identifier: GPL-3.0-only
#include "bot_proto.h"

#include <string.h>

namespace bot_proto {

namespace {

enum Wire { kVarint = 0, kFixed64 = 1, kLen = 2, kFixed32 = 5 };

void putTag(std::vector<uint8_t>& out, uint32_t field, Wire w) { putVarint(out, (uint64_t(field) << 3) | w); }

void putUint(std::vector<uint8_t>& out, uint32_t field, uint64_t v) {
    if (!v)
        return; // proto3: defaults are not sent
    putTag(out, field, kVarint);
    putVarint(out, v);
}

void putBytes(std::vector<uint8_t>& out, uint32_t field, const void* data, size_t size, bool always = false) {
    if (!size && !always)
        return;
    putTag(out, field, kLen);
    putVarint(out, size);
    const uint8_t* b = (const uint8_t*)data;
    out.insert(out.end(), b, b + size);
}

void putMessage(std::vector<uint8_t>& out, uint32_t field, const std::vector<uint8_t>& sub) {
    putBytes(out, field, sub.data(), sub.size(), true); // a oneof member is sent even when empty
}

void putFloat(std::vector<uint8_t>& out, uint32_t field, float f) {
    if (f == 0.0f)
        return;
    uint32_t u;
    memcpy(&u, &f, 4);
    putTag(out, field, kFixed32);
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(u >> (8 * i)));
}

// One field of a message: number, wire type and its value
struct Field {
    uint32_t number = 0;
    Wire wire = kVarint;
    uint64_t value = 0;              // varint, fixed32, fixed64
    const uint8_t* data = nullptr;   // length-delimited
    size_t size = 0;
};

bool nextField(const uint8_t*& p, const uint8_t* end, Field& f) {
    uint64_t tag;
    if (!getVarint(p, end, tag) || (tag >> 3) == 0 || (tag >> 3) > 0x1fffffff)
        return false;
    f.number = uint32_t(tag >> 3);
    f.wire = Wire(tag & 7);
    switch (f.wire) {
    case kVarint:
        return getVarint(p, end, f.value);
    case kFixed64:
    case kFixed32: {
        const size_t n = f.wire == kFixed64 ? 8 : 4;
        if (size_t(end - p) < n)
            return false;
        f.value = 0;
        for (size_t i = 0; i < n; ++i)
            f.value |= uint64_t(p[i]) << (8 * i);
        p += n;
        return true;
    }
    case kLen: {
        uint64_t n;
        if (!getVarint(p, end, n) || n > uint64_t(end - p))
            return false;
        f.data = p;
        f.size = size_t(n);
        p += n;
        return true;
    }
    default:
        return false; // groups (3, 4) are not used
    }
}

float asFloat(uint64_t v) {
    const uint32_t u = uint32_t(v);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

// Calls fn(field) for every field; false on malformed input
template <typename Fn> bool forFields(const uint8_t* data, size_t size, Fn fn) {
    const uint8_t* p = data;
    const uint8_t* end = data + size;
    while (p < end) {
        Field f;
        if (!nextField(p, end, f))
            return false;
        if (!fn(f))
            return false;
    }
    return true;
}

} // namespace

void putVarint(std::vector<uint8_t>& out, uint64_t v) {
    while (v >= 0x80) {
        out.push_back(uint8_t(v) | 0x80);
        v >>= 7;
    }
    out.push_back(uint8_t(v));
}

bool getVarint(const uint8_t*& p, const uint8_t* end, uint64_t& v) {
    v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
        if (p >= end)
            return false;
        const uint8_t b = *p++;
        v |= uint64_t(b & 0x7f) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

bool decodeRequest(const uint8_t* data, size_t size, Request& out) {
    out = Request();
    return forFields(data, size, [&](const Field& f) {
        if (f.number == 1 && f.wire == kVarint) {
            out.id = uint32_t(f.value);
        } else if (f.number >= 2 && f.number <= 6 && f.wire == kLen) {
            out.kind = Kind(f.number); // the last oneof member wins
            if (out.kind == Kind::Step) {
                out.step_count = 0;
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.number == 1 && s.wire == kVarint)
                        out.step_count = uint32_t(s.value);
                    return true;
                });
            }
        }
        return true; // unknown fields are skipped
    });
}

std::vector<uint8_t> encodeRequest(const Request& r) {
    std::vector<uint8_t> out;
    putUint(out, 1, r.id);
    if (r.kind != Kind::None) {
        std::vector<uint8_t> sub;
        if (r.kind == Kind::Step)
            putUint(sub, 1, r.step_count);
        putMessage(out, uint32_t(r.kind), sub);
    }
    return out;
}

bool decodeResponse(const uint8_t* data, size_t size, Response& out) {
    out = Response();
    return forFields(data, size, [&](const Field& f) {
        if (f.number == 1 && f.wire == kVarint) {
            out.id = uint32_t(f.value);
        } else if (f.number == 2 && f.wire == kLen) {
            out.error.assign((const char*)f.data, f.size);
        } else if (f.number >= 3 && f.number <= 6 && f.wire == kLen) {
            out.kind = RKind(f.number);
            if (out.kind == RKind::Info) {
                Info& in = out.info;
                in = Info();
                in.api_version = 0;
                return forFields(f.data, f.size, [&](const Field& s) {
                    switch (s.number) {
                    case 1: if (s.wire == kLen) in.version.assign((const char*)s.data, s.size); break;
                    case 2: in.api_version = uint32_t(s.value); break;
                    case 3: in.tick = s.value; break;
                    case 4: if (s.wire == kFixed32) in.scenario_time = asFloat(s.value); break;
                    case 5: if (s.wire == kLen) in.mission.assign((const char*)s.data, s.size); break;
                    case 6: in.in_mission = s.value != 0; break;
                    case 7: in.lockstep = s.value != 0; break;
                    case 8: in.step_ms = uint32_t(s.value); break;
                    }
                    return true;
                });
            }
            if (out.kind == RKind::StepDone) {
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.number == 1 && s.wire == kVarint)
                        out.tick = s.value;
                    else if (s.number == 2 && s.wire == kFixed32)
                        out.scenario_time = asFloat(s.value);
                    return true;
                });
            }
        }
        return true;
    });
}

std::vector<uint8_t> encodeResponse(const Response& r) {
    std::vector<uint8_t> out;
    putUint(out, 1, r.id);
    putBytes(out, 2, r.error.data(), r.error.size());
    std::vector<uint8_t> sub;
    switch (r.kind) {
    case RKind::None:
        return out;
    case RKind::Info: {
        const Info& in = r.info;
        putBytes(sub, 1, in.version.data(), in.version.size());
        putUint(sub, 2, in.api_version);
        putUint(sub, 3, in.tick);
        putFloat(sub, 4, in.scenario_time);
        putBytes(sub, 5, in.mission.data(), in.mission.size());
        putUint(sub, 6, in.in_mission);
        putUint(sub, 7, in.lockstep);
        putUint(sub, 8, in.step_ms);
        break;
    }
    case RKind::StepDone:
        putUint(sub, 1, r.tick);
        putFloat(sub, 2, r.scenario_time);
        break;
    default:
        break;
    }
    putMessage(out, uint32_t(r.kind), sub);
    return out;
}

std::vector<uint8_t> frame(const std::vector<uint8_t>& message) {
    std::vector<uint8_t> out;
    out.reserve(message.size() + 4);
    const uint32_t n = uint32_t(message.size());
    for (int i = 0; i < 4; ++i)
        out.push_back(uint8_t(n >> (8 * i)));
    out.insert(out.end(), message.begin(), message.end());
    return out;
}

int takeFrame(std::vector<uint8_t>& buf, std::vector<uint8_t>& msg) {
    if (buf.size() < 4)
        return 0;
    const uint32_t n = uint32_t(buf[0]) | uint32_t(buf[1]) << 8 | uint32_t(buf[2]) << 16 | uint32_t(buf[3]) << 24;
    if (n > kMaxMessage)
        return -1;
    if (buf.size() < 4 + size_t(n))
        return 0;
    msg.assign(buf.begin() + 4, buf.begin() + 4 + n);
    buf.erase(buf.begin(), buf.begin() + 4 + n);
    return 1;
}

} // namespace bot_proto
