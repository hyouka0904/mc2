// SPDX-License-Identifier: GPL-3.0-only
#include "mk_fxsim.h"
#include "mk_fxtext.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace mc2mk {

namespace {

struct Vec {
    float x = 0, y = 0, z = 0;
};
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a)
{
    const float l = length(a);
    return l > 1e-8f ? a * (1 / l) : a;
}

// Rows are the axes, row vectors times matrix, as Stuff::LinearMatrix4D
struct Mat {
    Vec r[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec t;
    Vec turn(Vec v) const { return r[0] * v.x + r[1] * v.y + r[2] * v.z; }
    Vec turnBack(Vec v) const { return {dot(v, r[0]), dot(v, r[1]), dot(v, r[2])}; }
    Vec point(Vec v) const { return turn(v) + t; }
    Vec pointBack(Vec v) const { return turnBack(v - t); }
};
Mat operator*(const Mat& a, const Mat& b) // a, then b
{
    Mat m;
    for (int i = 0; i < 3; ++i)
        m.r[i] = b.turn(a.r[i]);
    m.t = b.point(a.t);
    return m;
}
Mat invert(const Mat& a)
{
    Mat m;
    m.r[0] = {a.r[0].x, a.r[1].x, a.r[2].x};
    m.r[1] = {a.r[0].y, a.r[1].y, a.r[2].y};
    m.r[2] = {a.r[0].z, a.r[1].z, a.r[2].z};
    m.t = m.turn(a.t) * -1;
    return m;
}

// `v` as a turn of that many radians around it (UnitQuaternion = Vector3D)
Mat turnBy(Vec v)
{
    Mat m;
    const float angle = length(v);
    if (angle < 1e-5f)
        return m;
    const Vec a = v * (1 / angle);
    const float c = std::cos(angle), s = std::sin(angle), k = 1 - c;
    m.r[0] = {c + a.x * a.x * k, a.x * a.y * k + a.z * s, a.x * a.z * k - a.y * s};
    m.r[1] = {a.x * a.y * k - a.z * s, c + a.y * a.y * k, a.y * a.z * k + a.x * s};
    m.r[2] = {a.x * a.z * k + a.y * s, a.y * a.z * k - a.x * s, c + a.z * a.z * k};
    return m;
}
void tidy(Mat* m)
{
    m->r[0] = unit(m->r[0]);
    m->r[1] = unit(m->r[1] - m->r[0] * dot(m->r[0], m->r[1]));
    m->r[2] = cross(m->r[0], m->r[1]);
}

// LinearMatrix4D::AlignLocalAxisToWorldVector; `free` = the pointing axis
// follows `target` exactly, otherwise only around the rotating axis
void align(Mat* m, Vec target, int pointing, int rotating, bool free)
{
    if (dot(target, target) < 1e-8f)
        return;
    const int minor = 3 - pointing - rotating;
    Vec rot = m->r[rotating], point, side = cross(rot, target);
    const bool next = (rotating + 1) % 3 == pointing;
    if (!free) {
        if (dot(side, side) < 1e-8f)
            return;
        side = unit(side);
        if (next) {
            point = cross(side, rot);
        } else {
            side = side * -1;
            point = cross(rot, side);
        }
    } else if (dot(side, side) < 1e-8f) {
        const float s = dot(target, rot) > 0 ? 1.0f : -1.0f;
        point = rot * s;
        rot = m->r[pointing] * -s;
        side = m->r[minor];
    } else {
        point = unit(target);
        side = unit(side);
        if (next) {
            rot = cross(point, side);
        } else {
            side = side * -1;
            rot = cross(side, point);
        }
    }
    m->r[pointing] = point;
    m->r[rotating] = rot;
    m->r[minor] = side;
}

enum { X, Y, Z };
enum { Local = 0, DynamicWorld = 4, StaticWorld = 8, AsParent = 12, ModeMask = 12 };

// Settings by name, looked up once per effect
struct Spec {
    const FxEffect* e = nullptr;
    std::map<std::string, const FxField*> fields;
    float at(const char* name, float t, float random) const
    {
        auto it = fields.find(name);
        return it == fields.end() ? 0 : it->second->at(t, random);
    }
    uint32_t number(const char* name) const
    {
        auto it = fields.find(name);
        return it == fields.end() ? 0 : it->second->i;
    }
};

struct Particle {
    bool alive = false;
    float age = 1, rate = 1, seed = 0, scale = 1;
    Vec velocity, spin;
    Mat place; // in the effect's space
    float half_x = 0, half_y = 0, size = 0, angle = 0;
    std::shared_ptr<FxPlayer::Node> effect;
};
struct Section {
    float age = 0, rate = 1, seed = 0;
    Mat world;
    Vec direction;
};

float clamp01(float v) { return std::min(std::max(v, 0.0f), 1.0f); }

} // namespace

struct FxPlayer::World {
    std::vector<Spec> specs;
    uint32_t random = 1;
    float fraction()
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return float(random >> 8) / float(1 << 24);
    }
};

struct FxPlayer::Node {
    World* w;
    const Spec* spec;
    int mode;
    Mat place, world; // in the parent; in the world
    double last = 0;
    float age = 0, rate = 1, seed = 0, births = 0;
    bool running = true;
    size_t next_event = 0;
    std::vector<std::unique_ptr<Node> > children;
    std::vector<Particle> particles;
    std::vector<Section> sections; // newest first
    float half_x = 0, half_y = 0;

    Node(World* world_, uint32_t effect, int mode_) : w(world_), spec(&world_->specs[effect]), mode(mode_) {}
    FxKind kind() const { return spec->e->kind; }
    bool cloud() const
    {
        const FxKind k = kind();
        return k >= FxKind::ParticleCloud && k <= FxKind::Effects;
    }
    float childSeed()
    {
        const float lo = spec->e->seed_min.at(age), range = spec->e->seed_max.at(age) - lo;
        return clamp01(w->fraction() * range + lo);
    }
    float at(const char* name) const { return spec->at(name, age, seed); }

    void begin(double now, const Mat& parent, float seed_, float age_ = -1, float rate_ = 0)
    {
        last = now;
        seed = seed_ < 0 ? w->fraction() : seed_;
        age = std::max(age_, 0.0f);
        rate = age_ < 0 ? 1 / std::max(spec->e->life.at(seed), 0.033333f) : rate_;
        world = place * parent;
        if (cloud())
            births += std::max(at("start_count"), 0.0f);
        if (kind() == FxKind::Tube)
            births = 1;
        if (kind() == FxKind::Card) {
            half_y = at("half_height");
            half_x = half_y * at("aspect");
        }
        if (kind() == FxKind::Debris)
            blast();
    }

    void blast()
    {
        const std::vector<FxPiece>& pieces = spec->e->pieces;
        float lo = 1e30f, hi = -1e30f;
        for (const FxPiece& p : pieces) {
            lo = std::min(lo, p.radius);
            hi = std::max(hi, p.radius);
        }
        const float* c = spec->fields.at("blast_center")->f;
        for (const FxPiece& p : pieces) {
            Particle q;
            q.alive = true;
            q.age = 0;
            q.seed = hi > lo ? (p.radius - lo) / (hi - lo) : 0.5f;
            q.rate = 1 / std::max(spec->at("particle_life", 0, q.seed), 0.0333333f);
            q.place.t = {p.position[0], p.position[1], p.position[2]};
            const Vec v = q.place.t - Vec{c[0], c[1], c[2]};
            const float lo_dev = spec->at("spread_min", 0, q.seed), hi_dev = spec->at("spread_max", 0, q.seed);
            const float f = lo_dev + (hi_dev - lo_dev) * w->fraction();
            q.velocity = unit(Vec{0, 1, 0} * (1 - f) + v * f) * spec->at("speed", 0, q.seed);
            const float s = spec->at("spin", 0, q.seed);
            q.spin.x = s * (2 * w->fraction() - 1);
            q.spin.y = s * (2 * w->fraction() - 1);
            q.spin.z = s * (2 * w->fraction() - 1);
            particles.push_back(q);
        }
    }

    Vec polar(float yaw, float pitch, float range)
    {
        const float flat = range * std::cos(pitch);
        return {flat * std::sin(yaw), -range * std::sin(pitch), flat * std::cos(yaw)};
    }

    void create(Particle* p)
    {
        const float pi = 3.14159265f;
        *p = Particle();
        p->alive = true;
        p->age = 0;
        const float s = p->seed = childSeed();
        p->rate = 1 / std::max(spec->at("particle_life", age, s), 0.0333333f);
        const float yaw = w->fraction() * 2 * pi, pitch = w->fraction() * pi - pi / 2;
        const Vec v = polar(yaw, pitch, w->fraction());
        p->place.t = {v.x * spec->at("emitter_x", age, s), v.y * spec->at("emitter_y", age, s),
                      v.z * spec->at("emitter_z", age, s)};
        const float lo = spec->at("spread_min", age, s), range = std::max(spec->at("spread_max", age, s) - lo, 0.0f);
        const float tilt = lo + range * w->fraction() - pi / 2;
        p->velocity = polar(w->fraction() * 2 * pi, tilt, spec->at("speed", age, s));
        if (kind() == FxKind::Points || kind() == FxKind::ParticleCloud)
            return;
        p->spin.x = p->spin.y = p->spin.z = spec->at("spin", age, s);
        if (spec->number("along_motion")) {
            alongMotion(p);
        } else if (spec->number("random_start_turn")) {
            const Vec start = p->place.t;
            const float a = 2 * pi * w->fraction(), b = pi * w->fraction(), c = 2 * pi * w->fraction();
            p->place = turnBy({a, 0, 0}) * turnBy({0, b, 0}) * turnBy({0, 0, c});
            p->place.t = start;
        }
        if (kind() == FxKind::Cards) {
            p->half_y = spec->at("half_height", age, s);
            p->half_x = p->half_y * spec->at("aspect", age, s);
        } else if (kind() == FxKind::Shards) {
            p->size = spec->at("size", age, s);
            p->angle = std::sin(spec->at("angularity", age, s));
        } else if (kind() == FxKind::Effects) {
            const uint32_t e = spec->number("effect");
            if (e < w->specs.size()) {
                p->effect = std::make_shared<Node>(w, e, DynamicWorld);
                p->effect->place = p->place;
                p->effect->begin(last, world, s, p->age, p->rate);
            }
        }
    }

    void alongMotion(Particle* p)
    {
        const Vec at_ = p->place.t;
        p->place = Mat();
        align(&p->place, p->velocity, Y, X, true);
        p->place.t = at_;
    }

    // Moves a particle to `now`; false when it dies. `to_local` is the new
    // world to effect matrix for particles that stay in the world.
    bool animate(Particle* p, const Mat& to_local, double now)
    {
        const bool debris = kind() == FxKind::Debris;
        if (kind() == FxKind::Effects)
            p->age = std::min(p->age, 0.9999f);
        if (p->age >= 1)
            return false;
        const float a = p->age, s = p->seed, dt = float(now - last);
        const bool in_world = !debris && mode == DynamicWorld;
        Mat m = p->place;
        Vec v = p->velocity;
        if (in_world) {
            m = m * world;
            v = world.turn(v);
        }
        const float drag = std::min(-spec->at("drag", a, s), 0.0f);
        Vec wind = {spec->at("wind_x", a, s), spec->at("wind_y", a, s), spec->at("wind_z", a, s)};
        Vec accel = {spec->at("accel_x", a, s), spec->at("accel_y", a, s), spec->at("accel_z", a, s)};
        if (debris || mode == StaticWorld) {
            wind = world.turnBack(wind);
            accel = world.turnBack(accel);
        }
        accel = accel + (v - wind) * drag;
        v = v + accel * dt;
        const Vec where = m.t + v * dt;
        if (!spec->number("along_motion")) {
            m.t = Vec();
            m = m * turnBy(p->spin * dt);
            tidy(&m);
        }
        m.t = where;
        if (in_world) {
            m = m * to_local;
            v = to_local.turn(v);
        }
        p->place = m;
        p->velocity = v;
        if (spec->number("along_motion"))
            alongMotion(p);
        p->scale = debris || kind() == FxKind::Points ? 1 : spec->at("scale", a, s);
        if (kind() == FxKind::Effects) {
            if (!p->effect)
                return false;
            p->effect->place = p->place;
            return p->effect->run(now, world);
        }
        return true;
    }

    void runParticles(double now, const Mat& to_local)
    {
        const float dt = float(now - last), before = age;
        age += dt * rate;
        births = age >= 1 ? 0 : births + dt * std::max(at("per_second"), 0.0f);
        const size_t most = kind() == FxKind::Debris ? particles.size() : spec->number("max_count");
        for (size_t i = 0; i < most; ++i) {
            if (i == particles.size()) {
                if (births < 1)
                    break;
                particles.emplace_back();
            }
            Particle& p = particles[i];
            if (p.alive) {
                p.age += dt * p.rate;
                p.alive = animate(&p, to_local, now);
            }
            if (!p.alive && births >= 1 && kind() != FxKind::Debris) {
                create(&p);
                p.alive = animate(&p, to_local, now);
                births -= 1;
            }
        }
        births -= std::floor(births);
        age = before;
    }

    void runTube(double now, const Mat& here)
    {
        const float dt = float(now - last), before = age;
        age += dt * rate;
        if (age >= 1) {
            births = 0;
        } else {
            births += dt * std::max(at("per_second"), 0.0f);
            const size_t most = spec->number("max_count");
            if (births >= 1 && sections.size() < most) {
                auto add = [&] {
                    Section s;
                    s.seed = childSeed();
                    s.rate = 1 / std::max(spec->at("particle_life", age, s.seed), 0.0333333f);
                    s.world = here;
                    const float lo = spec->at("spread_min", age, s.seed);
                    const float range = std::max(spec->at("spread_max", age, s.seed) - lo, 0.0f);
                    const float angle = lo + w->fraction() * range;
                    s.direction = {w->fraction() >= 0.5f ? std::sin(angle) : -std::sin(angle), 0, std::cos(angle)};
                    sections.insert(sections.begin(), s);
                };
                if (sections.empty())
                    add();
                else
                    sections[0].world = here;
                add();
                births -= std::floor(births);
            } else if (!sections.empty()) {
                sections[0].world = here;
            }
        }
        for (size_t i = 0; i < sections.size(); ++i) {
            sections[i].age += dt * sections[i].rate;
            if (sections[i].age >= 1) { // the older ones go with it
                sections.resize(i);
                break;
            }
        }
        age = before;
    }

    bool alive() const
    {
        for (const Particle& p : particles)
            if (p.alive)
                return true;
        return sections.size() > 1 || !children.empty();
    }

    // Effect::Execute
    bool run(double now, const Mat& parent)
    {
        const Mat here = place * parent;
        if (cloud() || kind() == FxKind::Debris)
            runParticles(now, invert(here));
        if (kind() == FxKind::Tube)
            runTube(now, here);
        const float new_age = age + float(now - last) * rate;
        world = here;
        const std::vector<FxEvent>& events = spec->e->events;
        for (; next_event < events.size() && events[next_event].time <= age; ++next_event) {
            const FxEvent& v = events[next_event];
            if (v.effect >= w->specs.size())
                continue;
            const int m = int(v.flags & ModeMask);
            std::unique_ptr<Node> child(new Node(w, v.effect, m == AsParent ? mode : m));
            for (int r = 0; r < 3; ++r)
                child->place.r[r] = {v.matrix[r], v.matrix[4 + r], v.matrix[8 + r]};
            child->place.t = {v.matrix[3], v.matrix[7], v.matrix[11]};
            child->begin(now, world, childSeed());
            children.push_back(std::move(child));
        }
        for (size_t i = 0; i < children.size();)
            if (children[i]->run(now, world))
                ++i;
            else
                children.erase(children.begin() + std::ptrdiff_t(i));
        last = now;
        age = new_age;
        if (age >= 1 && !alive())
            running = false;
        return running;
    }

    // --------------------------------------------------------------- drawing

    static void combined(const FxLook& base, const FxLook* over, FxTriangle* t)
    {
        uint32_t render = base.w[0] & base.w[1], process = base.w[3] & base.w[4];
        const FxLook* tex = &base;
        if (over) {
            const uint32_t d = over->w[1] & base.w[2], p = over->w[4] & base.w[5];
            render = (render & ~d) | (over->w[0] & d);
            process = (process & ~p) | (over->w[3] & p);
            if (d & 0x3FFF)
                tex = over;
        }
        t->texture = tex->textured() ? tex->texture : std::string();
        t->blend = int(render >> 14 & 7);
        t->priority = int(process & 15);
    }

    void colour(float a, float s, float* c) const
    {
        static const char* const names[] = {"red", "green", "blue", "alpha"};
        for (int k = 0; k < 4; ++k)
            c[k] = spec->at(names[k], a, s);
    }

    static void put(const Mat& m, Vec p, float* out)
    {
        const Vec v = m.point(p);
        out[0] = v.x;
        out[1] = v.y;
        out[2] = v.z;
    }

    void face(Mat* m, Vec camera) const // both in one space
    {
        const bool x = spec->number("face_camera_x") != 0, y = spec->number("face_camera_y") != 0;
        if (x)
            align(m, camera - m->t, Z, y ? Y : X, y);
        else if (y)
            align(m, camera - m->t, Z, Y, false);
    }

    void frame(float a, float s, float* uv4) const // u, v, u2, v2
    {
        uv4[0] = spec->at("frame_u", a, s);
        uv4[1] = spec->at("frame_v", a, s);
        const float du = spec->at("frame_width", a, s), dv = spec->at("frame_height", a, s);
        if (spec->number("animated")) {
            const float first = spec->at("frame_width", 0, 0);
            const int columns = std::max(first > 0 ? int(std::min(1 / first, 255.0f)) : 1, 1);
            const int i = int(std::min(std::max(spec->at("frame", a, s), 0.0f), 255.0f));
            uv4[0] += du * float(i % columns);
            uv4[1] += dv * float(i / columns);
        }
        uv4[2] = uv4[0] + du;
        uv4[3] = uv4[1] + dv;
    }

    void card(const Mat& m, float hx, float hy, float a, float s, std::vector<FxTriangle>* out) const
    {
        const Vec v[4] = {{hx, -hy, 0}, {-hx, -hy, 0}, {-hx, hy, 0}, {hx, hy, 0}};
        float f[4], c[4];
        frame(a, s, f);
        colour(a, s, c);
        const float uv[4][2] = {{f[0], f[3]}, {f[2], f[3]}, {f[2], f[1]}, {f[0], f[1]}};
        static const int order[2][3] = {{0, 1, 2}, {0, 2, 3}};
        for (const int* o : order) {
            FxTriangle t;
            combined(spec->e->look, nullptr, &t);
            for (int k = 0; k < 3; ++k) {
                put(m, v[o[k]], t.pos[k]);
                memcpy(t.uv[k], uv[o[k]], sizeof(t.uv[k]));
                memcpy(t.rgba[k], c, sizeof(c));
            }
            out->push_back(t);
        }
    }

    void shape(const FxPiece& piece, const Mat& m, float scale, const float* c, std::vector<FxTriangle>* out) const
    {
        for (const FxMesh& mesh : piece.meshes) {
            FxTriangle t;
            combined(spec->e->look, &mesh.look, &t);
            for (size_t i = 0; i + 2 < mesh.index.size(); i += 3) {
                for (int k = 0; k < 3; ++k) {
                    const size_t v = mesh.index[i + size_t(k)];
                    put(m, Vec{mesh.pos[v * 3], mesh.pos[v * 3 + 1], mesh.pos[v * 3 + 2]} * scale, t.pos[k]);
                    memcpy(t.uv[k], &mesh.uv[v * 2], sizeof(t.uv[k]));
                    memcpy(t.rgba[k], c, sizeof(t.rgba[k]));
                }
                out->push_back(t);
            }
        }
    }

    void tube(Vec camera, std::vector<FxTriangle>* out) const
    {
        static const std::vector<Vec> shapes[] = {
            {{1, 0, 0}, {-1, 0, 0}},
            {{1, 0, 0}, {-1, 0, 0}},
            {{0, 0, 1}, {-0.866f, 0, -0.5f}, {0.866f, 0, -0.5f}, {0, 0, 1}},
            {{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}, {0, 0, 1}},
            {{0, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}},
            {{0, 0, 1}, {-0.951f, 0, 0.309f}, {-0.588f, 0, -0.809f}, {0.588f, 0, -0.809f}, {0.951f, 0, 0.309f}, {0, 0, 1}},
            {{0, 0, 1}, {-0.866f, 0, 0.5f}, {-0.866f, 0, -0.5f}, {0, 0, -1}, {0.866f, 0, -0.5f}, {0.866f, 0, 0.5f}, {0, 0, 1}},
            {{0, 0, -1}, {0, 0, 1}},
        };
        const uint32_t type = std::min<uint32_t>(spec->number("profile"), 7);
        const std::vector<Vec>& corners = shapes[type];
        const size_t n = corners.size();
        struct Corner {
            float pos[3], uv[2], rgba[4];
        };
        std::vector<Corner> all;
        for (size_t i = 0; i < sections.size(); ++i) {
            const Section& s = sections[i];
            const float scale = spec->at("scale", s.age, s.seed);
            const Vec offset = s.direction * spec->at("displacement", s.age, s.seed);
            Mat m;
            if (type == 1)
                align(&m, s.world.pointBack(camera) - offset, Z, Y, false);
            m.t = offset;
            m = m * s.world;
            Corner c;
            colour(s.age, s.seed, c.rgba);
            const float u = spec->at("texture_u", s.age, s.seed) + spec->at("texture_width", s.age, s.seed) * float(i);
            const float v = spec->at("texture_v", s.age, s.seed), dv = spec->at("texture_height", s.age, s.seed);
            for (size_t k = 0; k < n; ++k) {
                put(m, corners[k] * scale, c.pos);
                c.uv[0] = u;
                c.uv[1] = v + dv * (type == 4 ? (k ? 1.0f : 0.0f) : float(k) / float(n - 1));
                all.push_back(c);
            }
        }
        for (size_t i = 0; i + 1 < sections.size(); ++i)
            for (size_t k = 0; k + 1 < n; ++k) {
                const size_t a = i * n + (type == 4 ? 0 : k), b = i * n + k + 1;
                const size_t quad[2][3] = {{a, b, b + n}, {b + n, a + n, a}};
                for (const size_t* q : quad) {
                    FxTriangle t;
                    combined(spec->e->look, nullptr, &t);
                    for (int c = 0; c < 3; ++c) {
                        memcpy(t.pos[c], all[q[c]].pos, sizeof(t.pos[c]));
                        memcpy(t.uv[c], all[q[c]].uv, sizeof(t.uv[c]));
                        memcpy(t.rgba[c], all[q[c]].rgba, sizeof(t.rgba[c]));
                    }
                    out->push_back(t);
                }
            }
    }

    void draw(Vec camera, std::vector<FxTriangle>* out) const
    {
        const FxKind k = kind();
        if (k == FxKind::Card || k == FxKind::Shape) {
            Mat m = world;
            face(&m, camera);
            const float scale = at("scale");
            if (k == FxKind::Card) {
                card(m, half_x * scale, half_y * scale, age, seed, out);
            } else if (!spec->e->pieces.empty()) {
                float c[4];
                colour(age, seed, c);
                shape(spec->e->pieces[0], m, scale, c, out);
            }
        }
        if (k == FxKind::Tube)
            tube(camera, out);
        const Vec local_camera = world.pointBack(camera);
        for (size_t i = 0; i < particles.size(); ++i) {
            const Particle& p = particles[i];
            if (!p.alive || p.age >= 1)
                continue;
            if (p.effect) {
                p.effect->draw(camera, out);
                continue;
            }
            Mat m = p.place;
            face(&m, local_camera);
            m = m * world;
            float c[4];
            colour(p.age, p.seed, c);
            if (k == FxKind::Cards) {
                card(m, p.half_x * p.scale, p.half_y * p.scale, p.age, p.seed, out);
            } else if (k == FxKind::Shards) {
                const float h = p.scale * p.size, x = h * p.angle;
                FxTriangle t;
                combined(spec->e->look, nullptr, &t);
                put(m, {0, -h / 2, 0}, t.pos[0]);
                put(m, {x, h / 2, 0}, t.pos[1]);
                put(m, {-x, h / 2, 0}, t.pos[2]);
                memset(t.uv, 0, sizeof(t.uv));
                for (int j = 0; j < 3; ++j)
                    memcpy(t.rgba[j], c, sizeof(c));
                out->push_back(t);
            } else if (k == FxKind::Shapes && !spec->e->pieces.empty()) {
                shape(spec->e->pieces[0], m, p.scale, c, out);
            } else if (k == FxKind::Debris) {
                const float white[4] = {1, 1, 1, spec->at("alpha", p.age, p.seed)};
                shape(spec->e->pieces[i], m, 1, white, out);
            } else if (k == FxKind::Points) {
                FxTriangle t;
                combined(spec->e->look, nullptr, &t);
                t.point = true;
                for (int j = 0; j < 3; ++j) {
                    put(m, Vec(), t.pos[j]);
                    memcpy(t.rgba[j], c, sizeof(c));
                }
                memset(t.uv, 0, sizeof(t.uv));
                out->push_back(t);
            }
        }
        for (const std::unique_ptr<Node>& c : children)
            c->draw(camera, out);
    }
};

FxPlayer::FxPlayer() {}
FxPlayer::~FxPlayer() {}

void FxPlayer::start(const FxLibrary& lib, uint32_t random_seed, float speed)
{
    root_.reset();
    world_.reset(new World);
    lib_ = lib;
    time_ = rest_ = 0;
    speed_ = speed;
    std::string loop;
    if (lib_.effects.empty() || fxHasCycle(lib_, &loop))
        return;
    world_->random = random_seed * 2654435761u + 1;
    for (const FxEffect& e : lib_.effects) {
        Spec s;
        s.e = &e;
        const std::vector<FxFieldDef>& defs = fxFields(e.kind);
        for (size_t i = 0; i < defs.size(); ++i)
            s.fields[defs[i].name] = &e.fields[i];
        world_->specs.push_back(s);
    }
    root_.reset(new Node(world_.get(), 0, Local));
    root_->begin(0, Mat(), -1);
}

bool FxPlayer::finished() const
{
    return !root_ || !root_->running;
}

void FxPlayer::advance(double seconds)
{
    const double step = 1.0 / 60;
    for (rest_ += seconds; rest_ >= step * 0.999; rest_ -= step) {
        time_ += step;
        if (finished())
            continue;
        Mat m;
        m.t.z = float(time_) * speed_;
        root_->run(time_, m);
    }
}

void FxPlayer::draw(const float camera[3], std::vector<FxTriangle>* out) const
{
    out->clear();
    if (finished())
        return;
    const float z = float(time_) * speed_;
    root_->draw({camera[0], camera[1], camera[2] + z}, out);
    for (FxTriangle& t : *out)
        for (int k = 0; k < 3; ++k)
            t.pos[k][2] -= z;
}

} // namespace mc2mk
