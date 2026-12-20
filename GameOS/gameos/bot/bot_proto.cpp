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

void putInt(std::vector<uint8_t>& out, uint32_t field, int32_t v) {
    if (!v)
        return;
    putTag(out, field, kVarint);
    putVarint(out, uint64_t(int64_t(v))); // proto int32: negative numbers take 10 bytes
}

void putFixed64(std::vector<uint8_t>& out, uint32_t field, uint64_t v) {
    if (!v)
        return;
    putTag(out, field, kFixed64);
    for (int i = 0; i < 8; ++i)
        out.push_back(uint8_t(v >> (8 * i)));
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

std::string asString(const Field& f) { return f.wire == kLen ? std::string((const char*)f.data, f.size) : std::string(); }
float fieldFloat(const Field& f) { return f.wire == kFixed32 ? asFloat(f.value) : 0.0f; }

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

std::vector<uint8_t> encodeWeapon(const gosBotWeapon& w) {
    std::vector<uint8_t> o;
    putBytes(o, 1, w.name.data(), w.name.size());
    putUint(o, 2, w.ready);
    putInt(o, 3, w.ammo);
    putFloat(o, 4, w.range);
    return o;
}

std::vector<uint8_t> encodeUnit(const gosBotUnit& u) {
    std::vector<uint8_t> o;
    putUint(o, 1, u.id);
    putInt(o, 2, u.team);
    putInt(o, 3, u.commander);
    putBytes(o, 4, u.name.data(), u.name.size());
    putUint(o, 5, u.kind);
    putFloat(o, 6, u.x);
    putFloat(o, 7, u.y);
    putFloat(o, 8, u.z);
    putFloat(o, 9, u.heading);
    putFloat(o, 10, u.armor);
    putFloat(o, 11, u.armor_max);
    putFloat(o, 12, u.internal);
    putFloat(o, 13, u.internal_max);
    putUint(o, 14, u.destroyed);
    putUint(o, 15, u.disabled);
    putUint(o, 16, u.contact);
    for (const gosBotWeapon& w : u.weapons)
        putMessage(o, 17, encodeWeapon(w));
    return o;
}

std::vector<uint8_t> encodeObjective(const gosBotObjective& b) {
    std::vector<uint8_t> o;
    putBytes(o, 1, b.title.data(), b.title.size());
    putUint(o, 2, b.primary);
    putUint(o, 3, b.status);
    putUint(o, 4, b.has_marker);
    putFloat(o, 5, b.marker_x);
    putFloat(o, 6, b.marker_y);
    for (uint32_t t : b.targets)
        putUint(o, 7, t);
    return o;
}

std::vector<uint8_t> encodeBuilding(const gosBotBuilding& g) {
    std::vector<uint8_t> o;
    putUint(o, 1, g.id);
    putInt(o, 2, g.team);
    putBytes(o, 3, g.name.data(), g.name.size());
    putUint(o, 4, g.kind);
    putFloat(o, 5, g.x);
    putFloat(o, 6, g.y);
    putUint(o, 7, g.destroyed);
    putUint(o, 8, g.capturable);
    return o;
}

std::vector<uint8_t> encodeOrder(const gosBotOrder& r) {
    std::vector<uint8_t> o;
    if (!r.units.empty()) {
        std::vector<uint8_t> packed;
        for (uint32_t id : r.units)
            putVarint(packed, id);
        putBytes(o, 1, packed.data(), packed.size());
    }
    putUint(o, 2, r.kind);
    putFloat(o, 3, r.x);
    putFloat(o, 4, r.y);
    putUint(o, 5, r.target);
    putUint(o, 6, r.walk);
    return o;
}

bool decodeOrder(const Field& f, gosBotOrder& r) {
    r = gosBotOrder();
    return forFields(f.data, f.size, [&](const Field& s) {
        switch (s.number) {
        case 1:
            if (s.wire == kLen) { // packed
                const uint8_t* p = s.data;
                const uint8_t* end = s.data + s.size;
                while (p < end) {
                    uint64_t v;
                    if (!getVarint(p, end, v))
                        return false;
                    r.units.push_back(uint32_t(v));
                }
            } else if (s.wire == kVarint) {
                r.units.push_back(uint32_t(s.value));
            }
            break;
        case 2: r.kind = uint32_t(s.value); break;
        case 3: r.x = fieldFloat(s); break;
        case 4: r.y = fieldFloat(s); break;
        case 5: r.target = uint32_t(s.value); break;
        case 6: r.walk = s.value != 0; break;
        }
        return true;
    });
}

void encodeObservation(std::vector<uint8_t>& o, uint64_t tick, const gosBotObservation& b) {
    putUint(o, 1, tick);
    putFloat(o, 2, b.scenario_time);
    putInt(o, 3, b.team);
    putFloat(o, 4, b.map_x0);
    putFloat(o, 5, b.map_y0);
    putFloat(o, 6, b.map_size);
    putUint(o, 7, b.grid);
    if (!b.heights.empty()) {
        std::vector<uint8_t> packed;
        packed.reserve(b.heights.size() * 4);
        for (float h : b.heights) {
            uint32_t u;
            memcpy(&u, &h, 4);
            for (int i = 0; i < 4; ++i)
                packed.push_back(uint8_t(u >> (8 * i)));
        }
        putBytes(o, 8, packed.data(), packed.size());
    }
    for (const gosBotUnit& u : b.units)
        putMessage(o, 9, encodeUnit(u));
    for (const gosBotObjective& j : b.objectives)
        putMessage(o, 10, encodeObjective(j));
    for (const gosBotBuilding& g : b.buildings)
        putMessage(o, 11, encodeBuilding(g));
    putInt(o, 12, b.explored);
    for (const gosBotCapturePoint& c : b.points) {
        std::vector<uint8_t> m;
        putFloat(m, 1, c.x);
        putFloat(m, 2, c.y);
        putInt(m, 3, c.base);
        putInt(m, 4, c.owner);
        putInt(m, 5, c.capturer);
        putUint(m, 6, c.progress_ms);
        putMessage(o, 13, m);
    }
    for (uint32_t bar : b.bars) {
        putVarint(o, (14u << 3) | 0); // unpacked: a zero bar is sent too
        putVarint(o, bar);
    }
    putUint(o, 15, b.versus_mode);
    putUint(o, 16, b.bar_target);
}

bool decodeObservation(const Field& f, uint64_t& tick, gosBotObservation& b) {
    b = gosBotObservation();
    b.explored = 0; // proto3: an absent field is 0 (-1 is sent)
    b.team = 0;
    return forFields(f.data, f.size, [&](const Field& s) {
        switch (s.number) {
        case 1: tick = s.value; break;
        case 2: b.scenario_time = fieldFloat(s); break;
        case 3: b.team = int32_t(s.value); break;
        case 4: b.map_x0 = fieldFloat(s); break;
        case 5: b.map_y0 = fieldFloat(s); break;
        case 6: b.map_size = fieldFloat(s); break;
        case 7: b.grid = uint32_t(s.value); break;
        case 12: b.explored = int32_t(s.value); break;
        case 14: b.bars.push_back(uint32_t(s.value)); break;
        case 15: b.versus_mode = uint32_t(s.value); break;
        case 16: b.bar_target = uint32_t(s.value); break;
        case 13: {
            if (s.wire != kLen)
                break;
            gosBotCapturePoint c;
            c.base = c.owner = c.capturer = 0; // proto3: an absent field is 0
            if (!forFields(s.data, s.size, [&](const Field& k) {
                    switch (k.number) {
                    case 1: c.x = fieldFloat(k); break;
                    case 2: c.y = fieldFloat(k); break;
                    case 3: c.base = int32_t(k.value); break;
                    case 4: c.owner = int32_t(k.value); break;
                    case 5: c.capturer = int32_t(k.value); break;
                    case 6: c.progress_ms = uint32_t(k.value); break;
                    }
                    return true;
                }))
                return false;
            b.points.push_back(c);
            break;
        }
        case 8:
            if (s.wire == kLen && s.size % 4 == 0) {
                for (size_t i = 0; i < s.size; i += 4) {
                    const uint32_t u = uint32_t(s.data[i]) | uint32_t(s.data[i + 1]) << 8 |
                                       uint32_t(s.data[i + 2]) << 16 | uint32_t(s.data[i + 3]) << 24;
                    b.heights.push_back(asFloat(u));
                }
            } else if (s.wire == kFixed32) {
                b.heights.push_back(asFloat(s.value));
            }
            break;
        case 9: {
            if (s.wire != kLen)
                break;
            gosBotUnit u;
            u.team = u.commander = 0; // proto3: an absent field is 0
            if (!forFields(s.data, s.size, [&](const Field& g) {
                    switch (g.number) {
                    case 1: u.id = uint32_t(g.value); break;
                    case 2: u.team = int32_t(g.value); break;
                    case 3: u.commander = int32_t(g.value); break;
                    case 4: u.name = asString(g); break;
                    case 5: u.kind = uint32_t(g.value); break;
                    case 6: u.x = fieldFloat(g); break;
                    case 7: u.y = fieldFloat(g); break;
                    case 8: u.z = fieldFloat(g); break;
                    case 9: u.heading = fieldFloat(g); break;
                    case 10: u.armor = fieldFloat(g); break;
                    case 11: u.armor_max = fieldFloat(g); break;
                    case 12: u.internal = fieldFloat(g); break;
                    case 13: u.internal_max = fieldFloat(g); break;
                    case 14: u.destroyed = g.value != 0; break;
                    case 15: u.disabled = g.value != 0; break;
                    case 16: u.contact = uint32_t(g.value); break;
                    case 17: {
                        if (g.wire != kLen)
                            break;
                        gosBotWeapon w;
                        w.ammo = 0; // proto3: an absent field is 0
                        if (!forFields(g.data, g.size, [&](const Field& k) {
                                switch (k.number) {
                                case 1: w.name = asString(k); break;
                                case 2: w.ready = k.value != 0; break;
                                case 3: w.ammo = int32_t(k.value); break;
                                case 4: w.range = fieldFloat(k); break;
                                }
                                return true;
                            }))
                            return false;
                        u.weapons.push_back(w);
                        break;
                    }
                    }
                    return true;
                }))
                return false;
            b.units.push_back(u);
            break;
        }
        case 11: {
            if (s.wire != kLen)
                break;
            gosBotBuilding g;
            g.team = 0; // proto3: an absent field is 0
            g.kind = 0;
            if (!forFields(s.data, s.size, [&](const Field& k) {
                    switch (k.number) {
                    case 1: g.id = uint32_t(k.value); break;
                    case 2: g.team = int32_t(k.value); break;
                    case 3: g.name = asString(k); break;
                    case 4: g.kind = uint32_t(k.value); break;
                    case 5: g.x = fieldFloat(k); break;
                    case 6: g.y = fieldFloat(k); break;
                    case 7: g.destroyed = k.value != 0; break;
                    case 8: g.capturable = k.value != 0; break;
                    }
                    return true;
                }))
                return false;
            b.buildings.push_back(g);
            break;
        }
        case 10: {
            if (s.wire != kLen)
                break;
            gosBotObjective j;
            if (!forFields(s.data, s.size, [&](const Field& g) {
                    switch (g.number) {
                    case 1: j.title = asString(g); break;
                    case 2: j.primary = g.value != 0; break;
                    case 3: j.status = uint32_t(g.value); break;
                    case 4: j.has_marker = g.value != 0; break;
                    case 5: j.marker_x = fieldFloat(g); break;
                    case 6: j.marker_y = fieldFloat(g); break;
                    case 7: j.targets.push_back(uint32_t(g.value)); break;
                    }
                    return true;
                }))
                return false;
            b.objectives.push_back(j);
            break;
        }
        }
        return true;
    });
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
        } else if (f.number >= 2 && f.number <= 8 && f.wire == kLen) {
            out.kind = Kind(f.number); // the last oneof member wins
            if (out.kind == Kind::Step) {
                out.step_count = 0;
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.number == 1 && s.wire == kVarint)
                        out.step_count = uint32_t(s.value);
                    return true;
                });
            }
            if (out.kind == Kind::SendOrders) {
                out.orders.clear();
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.number == 1 && s.wire == kVarint)
                        out.view_team = uint32_t(s.value);
                    else if (s.number == 2 && s.wire == kLen) {
                        gosBotOrder o;
                        if (!decodeOrder(s, o))
                            return false;
                        out.orders.push_back(o);
                    }
                    return true;
                });
            }
            if (out.kind == Kind::GetObservation) {
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.wire != kVarint)
                        return true;
                    if (s.number == 1)
                        out.view_team = uint32_t(s.value);
                    else if (s.number == 2)
                        out.all = s.value != 0;
                    else if (s.number == 3)
                        out.grid = uint32_t(s.value);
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
        if (r.kind == Kind::SendOrders) {
            putUint(sub, 1, r.view_team);
            for (const gosBotOrder& o : r.orders)
                putMessage(sub, 2, encodeOrder(o));
        }
        if (r.kind == Kind::GetObservation) {
            putUint(sub, 1, r.view_team);
            putUint(sub, 2, r.all);
            putUint(sub, 3, r.grid);
        }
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
        } else if (f.number >= 3 && f.number <= 8 && f.wire == kLen) {
            out.kind = RKind(f.number);
            if (out.kind == RKind::OrdersDone) {
                out.errors.clear();
                return forFields(f.data, f.size, [&](const Field& s) {
                    if (s.number == 1 && s.wire == kLen)
                        out.errors.push_back(asString(s));
                    return true;
                });
            }
            if (out.kind == RKind::Observation)
                return decodeObservation(f, out.tick, out.obs);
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
                    case 9: in.mission_result = int32_t(s.value); break;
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
                    else if (s.number == 3 && s.wire == kFixed64)
                        out.state_hash = s.value;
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
        putInt(sub, 9, in.mission_result);
        break;
    }
    case RKind::StepDone:
        putUint(sub, 1, r.tick);
        putFloat(sub, 2, r.scenario_time);
        putFixed64(sub, 3, r.state_hash);
        break;
    case RKind::Observation:
        encodeObservation(sub, r.tick, r.obs);
        break;
    case RKind::OrdersDone:
        for (const std::string& e : r.errors)
            putBytes(sub, 1, e.data(), e.size(), true); // repeated: empty strings count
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
