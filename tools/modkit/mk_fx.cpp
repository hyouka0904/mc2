// SPDX-License-Identifier: GPL-3.0-only
#include "mk_fx.h"
#include "mk_fxtext.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mc2mk {

static const uint32_t kGfxMagic = 0x47465823; // 'GFX#'
static const uint32_t kMlrMagic = 0x4D4C5223; // 'MLR#'
static const uint32_t kGfxVersion = 17, kMlrVersion = 9;
static const uint32_t kFirstFxClass = 1312, kTMeshClass = 102;
static const uint32_t kMaxEffects = 100000;

static bool fail(std::string* error, const std::string& text)
{
    if (error)
        *error = text;
    return false;
}

// ----------------------------------------------------------------- settings

const char* fxKindName(FxKind k)
{
    static const char* const names[] = {"group", "particles", "points", "spinning", "shards", "perts", "cards", "shapes",
                                        "effects", "single", "card", "shape", "trail", "debris", "light"};
    return k < FxKind::Count ? names[int(k)] : "?";
}

bool fxKindFromName(const std::string& s, FxKind* k)
{
    for (int i = 0; i < int(FxKind::Count); ++i)
        if (lower(s) == fxKindName(FxKind(i))) {
            *k = FxKind(i);
            return true;
        }
    return false;
}

const std::vector<FxFieldDef>& fxFields(FxKind kind)
{
    static const std::vector<FxFieldDef> particle = {
        {"start_count", 'C', 0, "particles at the start"},
        {"per_second", 'X', 0, "new particles per second"},
        {"emitter_x", 'L', 0, "half size of the space particles start in"},
        {"emitter_y", 'L', 0, "half size of the space particles start in (up)"},
        {"emitter_z", 'L', 0, "half size of the space particles start in"},
        {"spread_min", 'C', 0, "smallest angle from the start direction"},
        {"spread_max", 'S', 0, "largest angle from the start direction"},
        {"speed", 'X', 'X', "start speed"},
        {"particle_life", 'X', 'S', "seconds a particle lives"},
        {"wind_x", 'C', 'L', "air speed"},
        {"wind_y", 'C', 'L', "air speed (up)"},
        {"wind_z", 'C', 'L', "air speed"},
        {"accel_x", 'S', 'L', "acceleration"},
        {"accel_y", 'S', 'L', "acceleration (up; negative falls)"},
        {"accel_z", 'S', 'L', "acceleration"},
        {"drag", 'X', 'X', "how fast a particle takes the air's speed"},
        {"red", 'X', 'L', "colour over a particle's life, 0 to 1"},
        {"green", 'X', 'L', "colour over a particle's life, 0 to 1"},
        {"blue", 'X', 'L', "colour over a particle's life, 0 to 1"},
        {"alpha", 'X', 'L', "opacity over a particle's life, 0 to 1"},
        {"max_count", 'I', 0, "most particles at one time"},
    };
    static const std::vector<FxFieldDef> spinning = {
        {"spin", 'C', 'L', "turning speed, radians per second"},
        {"scale", 'X', 'X', "size over a particle's life"},
        {"random_start_turn", 'B', 0, "start at a random angle"},
        {"face_camera_x", 'B', 0, "turn to the camera around the x axis"},
        {"face_camera_y", 'B', 0, "turn to the camera around the y axis"},
        {"along_motion", 'B', 0, "stand along the direction of flight"},
    };
    static const std::vector<FxFieldDef> cards = {
        {"half_height", 'X', 'X', "half the height of a card"},
        {"aspect", 'X', 'X', "width / height"},
        {"frame", 'X', 'S', "picture of the texture's grid over the life, from 0"},
        {"frame_u", 'C', 0, "left edge in the texture, 0 to 1"},
        {"frame_v", 'C', 0, "top edge in the texture, 0 to 1"},
        {"frame_width", 'C', 0, "width of one picture, 1 = the whole texture"},
        {"frame_height", 'C', 0, "height of one picture, 1 = the whole texture"},
        {"animated", 'B', 0, "use the frame setting"},
    };
    static const std::vector<FxFieldDef> single = {
        {"red", 'X', 'L', "colour over the life, 0 to 1"},
        {"green", 'X', 'L', "colour over the life, 0 to 1"},
        {"blue", 'X', 'L', "colour over the life, 0 to 1"},
        {"alpha", 'X', 'L', "opacity over the life, 0 to 1"},
        {"scale", 'X', 'X', "size over the life"},
        {"face_camera_x", 'B', 0, "turn to the camera around the x axis"},
        {"face_camera_y", 'B', 0, "turn to the camera around the y axis"},
    };
    static const std::vector<FxFieldDef> card = {
        {"half_height", 'C', 'X', "half the height of the card"},
        {"aspect", 'C', 'X', "width / height"},
    };
    static const std::vector<FxFieldDef> shape = {
        {"shape", 'G', 0, "model file (.glb or any the tool can read)"},
        {"radius", 'F', 0, "size of the shape around its centre"},
    };
    static const std::vector<std::vector<FxFieldDef> > all = [] {
        std::vector<std::vector<FxFieldDef> > v;
        v.resize(size_t(FxKind::Count));
        auto join = [](std::vector<FxFieldDef> a, const std::vector<FxFieldDef>& b) {
            a.insert(a.end(), b.begin(), b.end());
            return a;
        };
        const std::vector<FxFieldDef> spin = join(particle, spinning);
        v[int(FxKind::ParticleCloud)] = v[int(FxKind::Points)] = particle;
        v[int(FxKind::SpinningCloud)] = spin;
        v[int(FxKind::Shards)] = join(spin, {{"size", 'X', 'S', "size of a shard"},
                                             {"angularity", 'C', 'S', "how pointed a shard is"}});
        v[int(FxKind::Perts)] = join(spin, {{"size", 'X', 'S', "size of a piece"},
                                            {"perturbation", 'C', 'S', "how uneven its edge is"},
                                            {"center_red", 'X', 'L', "colour in the middle, 0 to 1"},
                                            {"center_green", 'X', 'L', "colour in the middle, 0 to 1"},
                                            {"center_blue", 'X', 'L', "colour in the middle, 0 to 1"},
                                            {"center_alpha", 'X', 'L', "opacity in the middle, 0 to 1"},
                                            {"corners", 'I', 0, "corners of a piece"}});
        v[int(FxKind::Cards)] = join(spin, cards);
        v[int(FxKind::Shapes)] = join(spin, shape);
        v[int(FxKind::Effects)] = join(spin, {{"effect", 'E', 0, "the effect each particle is"}});
        v[int(FxKind::Singleton)] = single;
        v[int(FxKind::Card)] = join(join(single, card), {cards.begin() + 2, cards.end()});
        v[int(FxKind::Shape)] = join(single, shape);
        v[int(FxKind::Tube)] = {
            {"per_second", 'C', 0, "new trail sections per second"},
            {"particle_life", 'C', 0, "seconds a section stays"},
            {"emitter_x", 'L', 0, "half size of the space sections start in"},
            {"emitter_y", 'L', 0, "half size of the space sections start in"},
            {"emitter_z", 'L', 0, "half size of the space sections start in"},
            {"spread_min", 'C', 0, "smallest angle from the start direction"},
            {"spread_max", 'X', 0, "largest angle from the start direction"},
            {"displacement", 'X', 'S', "distance a section drifts over its life"},
            {"scale", 'X', 'S', "thickness over a section's life"},
            {"red", 'X', 'L', "colour over a section's life, 0 to 1"},
            {"green", 'X', 'L', "colour over a section's life, 0 to 1"},
            {"blue", 'X', 'L', "colour over a section's life, 0 to 1"},
            {"alpha", 'X', 'L', "opacity over a section's life, 0 to 1"},
            {"texture_u", 'X', 'S', "place in the texture along the trail"},
            {"texture_v", 'X', 'S', "place in the texture across the trail"},
            {"texture_width", 'S', 'S', "part of the texture from one section to the next"},
            {"texture_height", 'S', 'S', "repeats of the texture across the trail"},
            {"max_count", 'I', 0, "most sections at one time"},
            {"profile", 'I', 0, "cross section: 0 ribbon, 1 ribbon to the camera, 2 triangle, 3 square, 4 cross, "
                                "5 pentagon, 6 hexagon, 7 upright ribbon"},
            {"inside_out", 'B', 0, "draw the inner side"},
        };
        v[int(FxKind::Debris)] = {
            {"spread_min", 'C', 0, "smallest angle from the blast direction"},
            {"spread_max", 'S', 0, "largest angle from the blast direction"},
            {"speed", 'X', 'X', "start speed"},
            {"particle_life", 'X', 'S', "seconds a piece lives"},
            {"wind_y", 'C', 'L', "air speed (up)"},
            {"accel_y", 'S', 'L', "acceleration (up; negative falls)"},
            {"drag", 'X', 'X', "how fast a piece takes the air's speed"},
            {"alpha", 'X', 'L', "opacity over a piece's life, 0 to 1"},
            {"spin", 'C', 'L', "turning speed, radians per second"},
            {"blast_center", 'V', 0, "point the pieces fly away from"},
            {"shape", 'D', 0, "model file, one part per piece"},
        };
        v[int(FxKind::Light)] = {
            {"red", 'X', 0, "colour over the life, 0 to 1"},
            {"green", 'X', 0, "colour over the life, 0 to 1"},
            {"blue", 'X', 0, "colour over the life, 0 to 1"},
            {"intensity", 'X', 0, "brightness over the life"},
            {"inner_radius", 'S', 0, "full brightness up to here"},
            {"outer_radius", 'S', 0, "dark from here"},
            {"light_map", 'T', 0, "light picture"},
            {"two_sided", 'B', 0, "lights both sides"},
        };
        return v;
    }();
    static const std::vector<FxFieldDef> none;
    return kind < FxKind::Count ? all[int(kind)] : none;
}

static bool isCurve(char type) { return type == 'C' || type == 'L' || type == 'S' || type == 'X'; }

FxCurve constantCurve1(char type, float v)
{
    FxCurve c;
    c.type = type;
    if (type == 'X')
        c.v = {0, 0, v};
    else
        c.v.assign(type == 'C' ? 1 : type == 'L' ? 2 : 4, 0.0f);
    if (type != 'X')
        c.v[0] = v;
    return c;
}

FxEffect::FxEffect(FxKind k) : kind(k)
{
    life = constantCurve1('C', 1);
    seed_min = constantCurve1('S', 0);
    seed_max = constantCurve1('S', 1);
    static const char* const ones[] = {"red", "green", "blue", "alpha", "scale", "aspect", "half_height", "frame_width",
                                       "frame_height", "particle_life", "size", "per_second", "center_red",
                                       "center_green", "center_blue", "center_alpha", "texture_width",
                                       "texture_height", "intensity"};
    for (const FxFieldDef& d : fxFields(k)) {
        FxField f;
        float v = 0;
        for (const char* o : ones)
            if (!strcmp(d.name, o))
                v = 1;
        if (isCurve(d.type))
            f.age = constantCurve1(d.type, v);
        if (d.seed)
            f.seed = constantCurve1(d.seed, 1);
        if (!strcmp(d.name, "max_count"))
            f.i = 8;
        if (!strcmp(d.name, "corners"))
            f.i = 5;
        if (d.type == 'E')
            f.i = 0xFFFFFFFF;
        fields.push_back(f);
    }
}

const FxField* FxEffect::field(const char* name) const
{
    const std::vector<FxFieldDef>& defs = fxFields(kind);
    for (size_t i = 0; i < defs.size() && i < fields.size(); ++i)
        if (!strcmp(defs[i].name, name))
            return &fields[i];
    return nullptr;
}

std::vector<uint32_t> FxEffect::children() const
{
    std::vector<uint32_t> r;
    for (const FxEvent& e : events)
        r.push_back(e.effect);
    if (const FxField* f = field("effect"))
        r.push_back(f->i);
    return r;
}

float FxCurve::at(float t) const
{
    switch (type) {
    case 'C': return v.empty() ? 0 : v[0];
    case 'L': return v.size() < 2 ? 0 : v[0] + v[1] * t;
    case 'S': return v.size() < 4 ? 0 : ((v[3] * t + v[2]) * t + v[1]) * t + v[0];
    default: {
        const size_t n = v.size() / 3;
        if (!n)
            return 0;
        size_t i = 0;
        while (i + 1 < n && v[(i + 1) * 3] <= t)
            ++i;
        return v[i * 3 + 2] + v[i * 3 + 1] * (t - v[i * 3]);
    }
    }
}

int FxLibrary::find(const std::string& name) const
{
    const std::string n = lower(name);
    for (size_t i = 0; i < effects.size(); ++i)
        if (lower(effects[i].name) == n)
            return int(i);
    return -1;
}

std::vector<int> FxLibrary::parents() const
{
    std::vector<int> p(effects.size(), -1);
    for (size_t i = 0; i < effects.size(); ++i)
        for (uint32_t c : effects[i].children())
            if (c < effects.size() && c != i && p[c] < 0)
                p[c] = int(i);
    return p;
}

// An effect that starts itself, directly or through others, never ends.
bool fxHasCycle(const FxLibrary& lib, std::string* name)
{
    std::vector<int> state(lib.effects.size(), 0);
    std::vector<std::pair<uint32_t, size_t> > stack;
    for (size_t s = 0; s < lib.effects.size(); ++s) {
        if (state[s])
            continue;
        stack.push_back({uint32_t(s), 0});
        state[s] = 1;
        while (!stack.empty()) {
            const uint32_t e = stack.back().first;
            const std::vector<uint32_t> ch = lib.effects[e].children();
            if (stack.back().second >= ch.size()) {
                state[e] = 2;
                stack.pop_back();
                continue;
            }
            const uint32_t c = ch[stack.back().second++];
            if (c >= lib.effects.size() || state[c] == 2)
                continue;
            if (state[c] == 1) {
                *name = lib.effects[c].name;
                return true;
            }
            state[c] = 1;
            stack.push_back({c, 0});
        }
    }
    return false;
}

// ------------------------------------------------------------------- binary

namespace {

struct FxReader {
    Reader r;
    std::string error;
    explicit FxReader(const Bytes& b) : r(b) {}

    bool bad(const std::string& what)
    {
        if (error.empty())
            error = what + " at byte " + std::to_string(r.pos);
        return false;
    }
    bool ok() { return error.empty() && (r.ok || bad("effect file ends too early")); }
    uint32_t count(size_t size_each, const char* what)
    {
        const uint32_t n = r.u32();
        if (!r.ok || uint64_t(n) * size_each > r.left()) {
            bad(std::string("bad number of ") + what);
            return 0;
        }
        return n;
    }
    std::string str()
    {
        const uint32_t n = r.u32();
        if (!n || !r.ok)
            return std::string();
        if (uint64_t(n) + 1 > r.left()) {
            bad("bad text length");
            return std::string();
        }
        std::string s(n, 0);
        r.read(&s[0], n);
        r.u8();
        return s;
    }
    void curve(char type, FxCurve* c)
    {
        c->type = type;
        size_t n = 1;
        if (type == 'L')
            n = 2;
        else if (type == 'S')
            n = 4;
        else if (type == 'X')
            n = size_t(count(12, "curve points")) * 3;
        if (!n)
            bad("empty curve");
        c->v.resize(n);
        if (n)
            r.read(c->v.data(), n * 4);
    }
    bool mlr()
    {
        const uint32_t magic = r.u32(), version = r.u32();
        return (magic == kMlrMagic && version == kMlrVersion) || bad("unknown drawing data version");
    }
    void look(FxLook* l)
    {
        for (uint32_t& w : l->w)
            w = r.u32();
        if (l->textured()) {
            l->texture = str();
            l->instance = r.u32();
        }
    }
    void meshes(std::vector<FxMesh>* out)
    {
        const uint32_t n = count(40, "meshes");
        for (uint32_t i = 0; i < n && ok(); ++i) {
            FxMesh m;
            if (r.u32() != kTMeshClass) {
                bad("unknown kind of mesh");
                return;
            }
            m.pos.resize(size_t(count(12, "corners")) * 3);
            r.read(m.pos.data(), m.pos.size() * 4);
            m.uv.resize(size_t(count(8, "texture coordinates")) * 2);
            r.read(m.uv.data(), m.uv.size() * 4);
            if (r.u32() || r.u32() != 1) {
                bad("unknown mesh layout");
                return;
            }
            look(&m.look);
            m.index.resize(count(2, "triangle corners"));
            r.read(m.index.data(), m.index.size() * 2);
            m.argb.resize(count(4, "colours"));
            r.read(m.argb.data(), m.argb.size() * 4);
            m.normal.resize(size_t(count(12, "normals")) * 3);
            r.read(m.normal.data(), m.normal.size() * 4);
            if (!ok())
                return;
            const size_t nv = m.pos.size() / 3;
            if (m.uv.size() != nv * 2 || m.argb.size() != nv || m.normal.size() != nv * 3 || m.index.size() % 3) {
                bad("mesh with uneven data");
                return;
            }
            for (uint16_t v : m.index)
                if (v >= nv) {
                    bad("mesh with a wrong corner number");
                    return;
                }
            out->push_back(std::move(m));
        }
    }
    void effect(FxEffect* e)
    {
        const uint32_t cls = r.u32() - kFirstFxClass;
        if (!r.ok || cls >= uint32_t(FxKind::Count)) {
            bad("unknown kind of effect");
            return;
        }
        *e = FxEffect(FxKind(cls));
        e->name = str();
        const uint32_t events = count(60, "events");
        for (uint32_t i = 0; i < events && ok(); ++i) {
            FxEvent v;
            v.time = r.f32();
            v.flags = r.u32();
            v.effect = r.u32();
            r.read(v.matrix, sizeof(v.matrix));
            e->events.push_back(v);
        }
        curve('C', &e->life);
        curve('S', &e->seed_min);
        curve('S', &e->seed_max);
        if (!ok() || !mlr())
            return;
        look(&e->look);
        const std::vector<FxFieldDef>& defs = fxFields(e->kind);
        for (size_t i = 0; i < defs.size() && ok(); ++i) {
            FxField& f = e->fields[i];
            if (isCurve(defs[i].type)) {
                curve(defs[i].type, &f.age);
                if (defs[i].seed) {
                    curve(defs[i].seed, &f.seed);
                    f.seeded = r.u8();
                }
                continue;
            }
            switch (defs[i].type) {
            case 'B': f.i = r.u8(); break;
            case 'I':
            case 'E': f.i = r.u32(); break;
            case 'F': f.f[0] = r.f32(); break;
            case 'V': r.read(f.f, 12); break;
            case 'T': f.s = str(); break;
            case 'G':
                e->pieces.resize(1);
                if (mlr())
                    meshes(&e->pieces[0].meshes);
                break;
            case 'D': {
                if (!mlr())
                    break;
                const uint32_t n = count(32, "pieces");
                for (uint32_t k = 0; k < n && ok(); ++k) {
                    e->pieces.emplace_back();
                    FxPiece& p = e->pieces.back();
                    r.read(p.position, 12);
                    r.read(p.center, 12);
                    p.radius = r.f32();
                    meshes(&p.meshes);
                }
                break;
            }
            }
        }
    }
};

struct FxWriter {
    Writer w;
    void str(const std::string& s)
    {
        w.u32(uint32_t(s.size()));
        if (!s.empty())
            w.put(s.c_str(), s.size() + 1);
    }
    void curve(const FxCurve& c)
    {
        if (c.type == 'X')
            w.u32(uint32_t(c.v.size() / 3));
        w.put(c.v.data(), c.v.size() * 4);
    }
    void mlr()
    {
        w.u32(kMlrMagic);
        w.u32(kMlrVersion);
    }
    void look(const FxLook& l)
    {
        for (uint32_t v : l.w)
            w.u32(v);
        if (l.textured()) {
            str(l.texture);
            w.u32(l.instance);
        }
    }
    template <class T> void array(const std::vector<T>& v, size_t per)
    {
        w.u32(uint32_t(v.size() / per));
        w.put(v.data(), v.size() * sizeof(T));
    }
    void meshes(const std::vector<FxMesh>& list)
    {
        w.u32(uint32_t(list.size()));
        for (const FxMesh& m : list) {
            w.u32(kTMeshClass);
            array(m.pos, 3);
            array(m.uv, 2);
            w.u32(0);
            w.u32(1);
            look(m.look);
            array(m.index, 1);
            array(m.argb, 1);
            array(m.normal, 3);
        }
    }
    void effect(const FxEffect& e)
    {
        w.u32(kFirstFxClass + uint32_t(e.kind));
        str(e.name);
        w.u32(uint32_t(e.events.size()));
        for (const FxEvent& v : e.events) {
            w.f32(v.time);
            w.u32(v.flags);
            w.u32(v.effect);
            w.put(v.matrix, sizeof(v.matrix));
        }
        curve(e.life);
        curve(e.seed_min);
        curve(e.seed_max);
        mlr();
        look(e.look);
        const std::vector<FxFieldDef>& defs = fxFields(e.kind);
        for (size_t i = 0; i < defs.size(); ++i) {
            const FxField& f = e.fields[i];
            if (isCurve(defs[i].type)) {
                curve(f.age);
                if (defs[i].seed) {
                    curve(f.seed);
                    w.u8(f.seeded);
                }
                continue;
            }
            switch (defs[i].type) {
            case 'B': w.u8(uint8_t(f.i)); break;
            case 'I':
            case 'E': w.u32(f.i); break;
            case 'F': w.f32(f.f[0]); break;
            case 'V': w.put(f.f, 12); break;
            case 'T': str(f.s); break;
            case 'G':
                mlr();
                meshes(e.pieces.empty() ? std::vector<FxMesh>() : e.pieces[0].meshes);
                break;
            case 'D':
                mlr();
                w.u32(uint32_t(e.pieces.size()));
                for (const FxPiece& p : e.pieces) {
                    w.put(p.position, 12);
                    w.put(p.center, 12);
                    w.f32(p.radius);
                    meshes(p.meshes);
                }
                break;
            }
        }
    }
};

} // namespace

bool readFx(const Bytes& data, FxLibrary* out, std::string* error)
{
    FxReader r(data);
    out->effects.clear();
    if (r.r.u32() != kGfxMagic)
        return fail(error, "not an effect file");
    if (r.r.u32() != kGfxVersion)
        return fail(error, "this version of effect files is not supported");
    const uint32_t n = r.count(60, "effects");
    for (uint32_t i = 0; i < n && r.ok(); ++i) {
        out->effects.emplace_back();
        r.effect(&out->effects.back());
    }
    if (!r.ok())
        return fail(error, "effect " + std::to_string(out->effects.empty() ? 0 : out->effects.size() - 1) + ": " + r.error);
    if (r.r.left())
        return fail(error, "extra data after the effects");
    return true;
}

Bytes writeFx(const FxLibrary& lib)
{
    FxWriter w;
    w.w.u32(kGfxMagic);
    w.w.u32(kGfxVersion);
    w.w.u32(uint32_t(lib.effects.size()));
    for (const FxEffect& e : lib.effects)
        w.effect(e);
    return w.w.data;
}

void fxRenumber(FxEffect* e, const std::map<uint32_t, uint32_t>& to)
{
    auto one = [&](uint32_t* v) {
        auto it = to.find(*v);
        if (it != to.end())
            *v = it->second;
    };
    for (FxEvent& v : e->events)
        one(&v.effect);
    if (FxField* f = e->field("effect"))
        one(&f->i);
}

FxLibrary fxSubtree(const FxLibrary& lib, int index)
{
    FxLibrary r;
    if (index < 0 || size_t(index) >= lib.effects.size())
        return r;
    std::vector<uint32_t> order = {uint32_t(index)};
    std::map<uint32_t, uint32_t> to = {{uint32_t(index), 0}};
    for (size_t i = 0; i < order.size(); ++i)
        for (uint32_t c : lib.effects[order[i]].children())
            if (c < lib.effects.size() && !to.count(c)) {
                to[c] = uint32_t(order.size());
                order.push_back(c);
            }
    for (uint32_t i : order) {
        r.effects.push_back(lib.effects[i]);
        fxRenumber(&r.effects.back(), to);
    }
    return r;
}

// -------------------------------------------------------------- text values

static bool sameBits(float a, float b) { return !memcmp(&a, &b, 4); }

std::string fxNumber(float v)
{
    char buf[40];
    if (!std::isfinite(v)) {
        uint32_t u;
        memcpy(&u, &v, 4);
        snprintf(buf, sizeof(buf), "bits%08x", u);
        return buf;
    }
    if (v == std::floor(v) && std::fabs(v) < 1e7f) {
        snprintf(buf, sizeof(buf), "%.0f", double(v)); // 10, not 1e+01
        return buf;
    }
    for (int p = 1; p <= 9; ++p) {
        snprintf(buf, sizeof(buf), "%.*g", p, double(v));
        if (sameBits(strtof(buf, nullptr), v))
            break;
    }
    return buf;
}

bool fxParseNumber(const std::string& text, float* out)
{
    const std::string s = trim(text);
    if (s.size() == 12 && s.compare(0, 4, "bits") == 0) {
        const uint32_t u = uint32_t(strtoul(s.c_str() + 4, nullptr, 16));
        memcpy(out, &u, 4);
        return true;
    }
    char* end = nullptr;
    *out = strtof(s.c_str(), &end);
    return !s.empty() && end && !*end && std::isfinite(*out);
}

bool fxParseUint(const std::string& text, uint32_t* out)
{
    const std::string s = trim(text);
    char* end = nullptr;
    const unsigned long long v = strtoull(s.c_str(), &end, 0);
    *out = uint32_t(v);
    return !s.empty() && isdigit((unsigned char)s[0]) && end && !*end && v <= 0xFFFFFFFFull;
}

std::vector<std::string> fxWords(const std::string& s)
{
    std::vector<std::string> r;
    for (size_t i = 0; i < s.size();) {
        if (isspace((unsigned char)s[i])) {
            ++i;
            continue;
        }
        size_t e = i;
        if (s[i] == '"') { // "a name with spaces"
            e = s.find('"', i + 1);
            if (e == std::string::npos)
                e = s.size();
            r.push_back(s.substr(i + 1, e - i - 1));
            i = e + 1;
            continue;
        }
        while (e < s.size() && !isspace((unsigned char)s[e]))
            ++e;
        r.push_back(s.substr(i, e - i));
        i = e;
    }
    return r;
}

std::string fxQuoted(const std::string& s)
{
    return s.find_first_of(" \t") == std::string::npos ? s : "\"" + s + "\"";
}

// "a>b" when it gives the same slope
static bool lineText(float a, float slope, std::string* out)
{
    const float b = a + slope;
    if (!std::isfinite(b) || !sameBits(b - a, slope))
        return false;
    *out = fxNumber(a) + ">" + fxNumber(b);
    return true;
}

// The slope a key gets when none is written: straight to the next key.
static float slopeTo(float t0, float v0, float t1, float v1)
{
    return (v1 - v0) / (t1 - t0);
}

std::string fxCurveText(const FxCurve& c)
{
    std::string s;
    const float zero = 0;
    if (c.type == 'C')
        return fxNumber(c.v[0]);
    if (c.type == 'L') {
        if (sameBits(c.v[1], zero))
            return fxNumber(c.v[0]);
        return lineText(c.v[0], c.v[1], &s) ? s : "poly " + fxNumber(c.v[0]) + " " + fxNumber(c.v[1]);
    }
    if (c.type == 'S') {
        if (sameBits(c.v[2], zero) && sameBits(c.v[3], zero)) {
            if (sameBits(c.v[1], zero))
                return fxNumber(c.v[0]);
            if (lineText(c.v[0], c.v[1], &s))
                return s;
        }
        return "poly " + fxNumber(c.v[0]) + " " + fxNumber(c.v[1]) + " " + fxNumber(c.v[2]) + " " + fxNumber(c.v[3]);
    }
    const size_t n = c.v.size() / 3;
    if (n == 1 && sameBits(c.v[0], zero)) {
        if (sameBits(c.v[1], zero))
            return fxNumber(c.v[2]);
        if (lineText(c.v[2], c.v[1], &s))
            return s;
    }
    s = "keys";
    for (size_t i = 0; i < n; ++i) {
        const float t = c.v[i * 3], slope = c.v[i * 3 + 1], v = c.v[i * 3 + 2];
        s += " " + fxNumber(t) + ":" + fxNumber(v);
        if (i + 1 < n) {
            if (!sameBits(slope, slopeTo(t, v, c.v[i * 3 + 3], c.v[i * 3 + 5])))
                s += "/" + fxNumber(slope);
        } else if (!sameBits(slope, zero)) {
            const float end = v + slope * (1 - t);
            if (std::isfinite(end) && sameBits(slope, slopeTo(t, v, 1, end)))
                s += " end:" + fxNumber(end);
            else
                s += "/" + fxNumber(slope);
        }
    }
    return s;
}

bool parseFxCurve(const std::string& text, char type, FxCurve* out, std::string* error)
{
    const std::string s = trim(text);
    out->type = type;
    std::vector<float> poly; // value, slope, square, cube
    float a, b;
    const size_t gt = s.find('>');
    const std::vector<std::string> w = fxWords(s);
    if (fxParseNumber(s, &a)) {
        poly = {a};
    } else if (gt != std::string::npos && fxParseNumber(s.substr(0, gt), &a) && fxParseNumber(s.substr(gt + 1), &b)) {
        poly = {a, b - a};
    } else if (!w.empty() && w[0] == "poly") {
        for (size_t i = 1; i < w.size(); ++i) {
            if (!fxParseNumber(w[i], &a) || poly.size() == 4)
                return fail(error, "bad number \"" + w[i] + "\"");
            poly.push_back(a);
        }
        if (poly.empty())
            return fail(error, "poly needs numbers");
    } else if (!w.empty() && w[0] == "keys") {
        std::vector<float> t, v, sl;
        std::vector<bool> own;
        bool ended = false;
        for (size_t i = 1; i < w.size(); ++i) {
            const size_t colon = w[i].find(':'), slash = w[i].find('/');
            const std::string ts = w[i].substr(0, colon);
            float kt = 1, kv = 0, ks = 0;
            if (colon == std::string::npos || ended || (ts != "end" && !fxParseNumber(ts, &kt)) ||
                !fxParseNumber(w[i].substr(colon + 1, slash == std::string::npos ? slash : slash - colon - 1), &kv) ||
                (slash != std::string::npos && !fxParseNumber(w[i].substr(slash + 1), &ks)))
                return fail(error, "bad point \"" + w[i] + "\" (write time:value)");
            if (ts == "end") {
                if (t.empty() || t.back() >= 1)
                    return fail(error, "end: needs a point before it");
                if (!own.back())
                    sl.back() = slopeTo(t.back(), v.back(), 1, kv);
                ended = true;
                continue;
            }
            if (kt < 0 || kt > 1 || (!t.empty() && kt <= t.back()))
                return fail(error, "point times go up from 0 to 1");
            if (!t.empty() && !own.back())
                sl.back() = slopeTo(t.back(), v.back(), kt, kv);
            t.push_back(kt);
            v.push_back(kv);
            sl.push_back(ks);
            own.push_back(slash != std::string::npos);
        }
        if (t.empty())
            return fail(error, "keys needs points");
        if (type == 'X') {
            out->v.clear();
            for (size_t i = 0; i < t.size(); ++i) {
                out->v.push_back(t[i]);
                out->v.push_back(sl[i]);
                out->v.push_back(v[i]);
            }
            if (t[0] > 0) // the value before the first point
                out->v.insert(out->v.begin(), {0, 0, v[0]});
            return true;
        }
        // two points at the start and end make a line
        if (t.size() == 1 || (t.size() == 2 && t[0] == 0 && t[1] == 1))
            poly = {v[0], sl[0]};
        else
            return fail(error, "this setting takes one number, start>end or poly, not points");
    } else {
        return fail(error, "\"" + s + "\" is not a value (5, 1>0, keys 0:1 0.5:2 end:0)");
    }
    while (poly.size() > 1 && poly.back() == 0 && !std::signbit(poly.back()))
        poly.pop_back();
    if (type == 'X') {
        if (poly.size() > 2) {
            // a curve as straight pieces
            FxCurve cubic;
            cubic.type = 'S';
            cubic.v = poly;
            cubic.v.resize(4, 0.0f);
            out->v.clear();
            const int pieces = 16;
            for (int i = 0; i < pieces; ++i) {
                const float t0 = float(i) / pieces, t1 = float(i + 1) / pieces;
                out->v.push_back(t0);
                out->v.push_back(slopeTo(t0, cubic.at(t0), t1, cubic.at(t1)));
                out->v.push_back(cubic.at(t0));
            }
            return true;
        }
        poly.resize(2, 0.0f);
        out->v = {0, poly[1], poly[0]};
        return true;
    }
    const size_t want = type == 'C' ? 1 : type == 'L' ? 2 : 4;
    if (poly.size() > want)
        return fail(error, want == 1 ? "this setting takes one number that does not change"
                                     : "this setting takes one number or start>end");
    poly.resize(want, 0.0f);
    out->v = poly;
    return true;
}

std::string fxFieldText(const FxFieldDef& d, const FxField& f)
{
    std::string s = fxCurveText(f.age);
    if (d.seed) {
        const std::string r = fxCurveText(f.seed);
        if (f.seeded)
            s += " rand " + r;
        else if (r != "1")
            s += " norand " + r;
    }
    return s;
}

bool fxParseField(const std::string& text, const FxFieldDef& d, FxField* f, std::string* error)
{
    std::string age = text, seed;
    size_t at = text.find(" rand ");
    const size_t off = text.find(" norand ");
    f->seeded = at != std::string::npos;
    if (!f->seeded)
        at = off;
    if (at != std::string::npos) {
        age = text.substr(0, at);
        seed = text.substr(at + (f->seeded ? 6 : 8));
        if (!d.seed)
            return fail(error, "this setting has no random part");
    }
    if (!parseFxCurve(age, d.type, &f->age, error))
        return false;
    if (d.seed && at != std::string::npos)
        return parseFxCurve(seed, d.seed, &f->seed, error);
    if (d.seed)
        f->seed = constantCurve1(d.seed, 1);
    return true;
}

// --------------------------------------------------------------------- look

struct LookField {
    const char* name;
    int word, bit, bits; // word 0 render, 3 process
};
static const LookField kLook[] = {
    {"blend", 0, 14, 3}, {"filter", 0, 17, 2},     {"fog", 0, 19, 2},    {"clamp", 0, 21, 1},
    {"dither", 0, 22, 1}, {"perspective", 0, 23, 1}, {"wire", 0, 24, 2},   {"zwrite", 0, 26, 1},
    {"ztest", 0, 27, 1}, {"specular", 0, 28, 1},   {"flat", 0, 29, 1},   {"priority", 3, 0, 4},
    {"cull", 3, 4, 1},   {"light", 3, 5, 5},       {"multi", 3, 10, 4},  {"now", 3, 14, 1},
};
static const char* const kBlend[] = {"off", "add", "alphaadd", "addkeep", "alpha", "premultiplied"};
static const char* const kFilter[] = {"none", "linear", "mip"};

std::string fxLookText(const FxLook& l)
{
    std::string s;
    char buf[64];
    if (l.textured()) {
        s = "texture:" + (l.texture.empty() ? "none" : l.texture);
        if (l.instance)
            s += " instance:" + std::to_string(l.instance);
        if ((l.w[0] & 0x3FFF) != 1)
            s += " slot:" + std::to_string(l.w[0] & 0x3FFF);
    } else if ((l.w[1] & 0x3FFF) == 0x3FFF) {
        s = "texture:off";
    }
    uint32_t implied[2] = {(l.w[1] & 0x3FFF) == 0x3FFF || l.textured() ? 0x3FFFu : 0u, 0};
    uint32_t known[2] = {0x3FFF, 0};
    for (const LookField& f : kLook) {
        const uint32_t mask = ((1u << f.bits) - 1) << f.bit, v = (l.w[f.word] & mask) >> f.bit;
        known[f.word / 3] |= mask;
        if (!v && (l.w[f.word + 1] & mask) != mask)
            continue;
        implied[f.word / 3] |= mask;
        s += std::string(s.empty() ? "" : " ") + f.name + ":";
        if (!strcmp(f.name, "blend") && v < 6)
            s += kBlend[v];
        else if (!strcmp(f.name, "filter") && v < 3)
            s += kFilter[v];
        else if (f.bits == 1)
            s += v ? "on" : "off";
        else
            s += std::to_string(v);
    }
    // what the names cannot say
    const uint32_t rest[2] = {l.w[0] & ~known[0], l.w[3] & ~known[1]};
    if (rest[0] || rest[1]) {
        snprintf(buf, sizeof(buf), " extra:0x%x,0x%x", rest[0], rest[1]);
        s += buf;
    }
    if (l.w[1] != implied[0] || l.w[4] != implied[1]) {
        snprintf(buf, sizeof(buf), " sets:0x%x,0x%x", l.w[1], l.w[4]);
        s += buf;
    }
    if (l.w[2] != 0xFFFFFFFF || l.w[5] != 0xFFFFFFFF) {
        snprintf(buf, sizeof(buf), " lets:0x%x,0x%x", l.w[2], l.w[5]);
        s += buf;
    }
    return trim(s);
}

bool parseFxLook(const std::string& text, FxLook* l, std::string* error)
{
    const std::vector<std::string> tokens = fxWords(text);
    *l = FxLook();
    bool sets = false;
    uint32_t set[2] = {0, 0}, implied[2] = {0, 0};
    for (size_t i = 0; i < tokens.size(); ++i) {
        const size_t colon = tokens[i].find(':');
        const std::string k = tokens[i].substr(0, colon), v = colon == std::string::npos ? "" : tokens[i].substr(colon + 1);
        uint32_t n = 0;
        if (v.empty())
            return fail(error, "\"" + tokens[i] + "\": write name:value");
        if (k == "texture") {
            implied[0] |= 0x3FFF;
            if (v != "off") {
                l->texture = v == "none" ? std::string() : v;
                l->w[0] |= 1;
            }
        } else if (k == "instance") {
            if (!fxParseUint(v, &l->instance))
                return fail(error, "bad number in " + tokens[i]);
        } else if (k == "slot") {
            if (!fxParseUint(v, &n) || !n || n > 0x3FFF || (n & 7) != 1)
                return fail(error, "bad number in " + tokens[i]);
            l->w[0] = (l->w[0] & ~0x3FFFu) | n;
        } else if (k == "sets" || k == "lets" || k == "extra") {
            const std::vector<std::string> p = split(v, ',');
            uint32_t two[2];
            if (p.size() != 2 || !fxParseUint(p[0], &two[0]) || !fxParseUint(p[1], &two[1]))
                return fail(error, "bad number in " + tokens[i]);
            if (k == "sets") {
                sets = true;
                set[0] = two[0];
                set[1] = two[1];
            } else if (k == "lets") {
                l->w[2] = two[0];
                l->w[5] = two[1];
            } else {
                l->w[0] |= two[0];
                l->w[3] |= two[1];
            }
        } else {
            const LookField* f = nullptr;
            for (const LookField& c : kLook)
                if (k == c.name)
                    f = &c;
            if (!f)
                return fail(error, "unknown drawing setting \"" + k + "\"");
            bool ok = false;
            if (k == "blend")
                for (uint32_t b = 0; b < 6; ++b)
                    if (v == kBlend[b]) {
                        n = b;
                        ok = true;
                    }
            if (k == "filter")
                for (uint32_t b = 0; b < 3; ++b)
                    if (v == kFilter[b]) {
                        n = b;
                        ok = true;
                    }
            if (f->bits == 1 && (v == "on" || v == "off")) {
                n = v == "on";
                ok = true;
            }
            if (!ok && (!fxParseUint(v, &n) || n >= (1u << f->bits)))
                return fail(error, "bad value in " + tokens[i]);
            l->w[f->word] |= n << f->bit;
            implied[f->word / 3] |= ((1u << f->bits) - 1) << f->bit;
        }
    }
    l->w[1] = sets ? set[0] : implied[0];
    l->w[4] = sets ? set[1] : implied[1];
    return true;
}

} // namespace mc2mk
