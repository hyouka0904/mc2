// SPDX-License-Identifier: GPL-3.0-only
// Animations (F16); see mk_anim.h.

#include "mk_anim.h"
#include "mk_assimp.h"
#include "mk_gltf.h"
#include "mk_parts.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

namespace mc2mk {

static const uint32_t kAnimVersion = 0xBADDECAF;
static const size_t kNodeId = 25;

float AglAnimation::seconds() const
{
    return frames() > 1 && frameRate() != 0 ? float(frames() - 1) / std::fabs(frameRate()) : 0.0f;
}

int AglAnimation::findTrack(const std::string& id) const
{
    const std::string l = lower(id);
    for (size_t i = 0; i < tracks.size(); ++i)
        if (lower(tracks[i].id) == l)
            return int(i);
    return -1;
}

bool readAgl(const Bytes& data, AglAnimation* out, std::string* error)
{
    auto bad = [&](const char* why) {
        if (error)
            *error = std::string(".agl: ") + why;
        return false;
    };
    *out = AglAnimation();
    Reader r(data);
    if (r.u32() != kAnimVersion)
        return bad("not an animation file");
    const uint32_t count = r.u32();
    if (!r.ok || count > 4096)
        return bad("bad track count");
    for (uint32_t i = 0; i < count; ++i) {
        AglTrack t;
        char id[kNodeId + 1] = {0};
        r.read(id, kNodeId);
        t.id = id;
        t.shape_id = r.u32();
        t.frames = r.u32();
        t.frame_rate = r.f32();
        t.tick_rate = r.f32();
        const uint32_t rb = r.u32(), pb = r.u32();
        if (!r.ok || t.frames > 100000 || (rb && rb != t.frames * 16) || (pb && pb != t.frames * 12) ||
            size_t(rb) + pb > r.left())
            return bad("damaged track");
        t.rot.resize(rb / 16);
        t.pos.resize(pb / 12);
        if (rb)
            r.read(t.rot.data(), rb);
        if (pb)
            r.read(t.pos.data(), pb);
        out->tracks.push_back(t);
    }
    return r.ok ? true : bad("file is cut short");
}

Bytes writeAgl(const AglAnimation& anim)
{
    Writer w;
    w.u32(kAnimVersion);
    w.u32(uint32_t(anim.tracks.size()));
    for (const AglTrack& t : anim.tracks) {
        char id[kNodeId] = {0};
        memcpy(id, t.id.data(), std::min(t.id.size(), kNodeId - 1));
        w.put(id, kNodeId);
        w.u32(t.shape_id);
        w.u32(t.frames);
        w.f32(t.frame_rate);
        w.f32(t.tick_rate);
        w.u32(uint32_t(t.rot.size() * 16));
        w.u32(uint32_t(t.pos.size() * 12));
        w.put(t.rot.data(), t.rot.size() * 16);
        w.put(t.pos.data(), t.pos.size() * 12);
    }
    return w.data;
}

std::vector<std::string> missingParts(const TglModel& model, const AglAnimation& anim)
{
    std::vector<std::string> out;
    for (const AglTrack& t : anim.tracks)
        if (model.findNode(t.id) < 0)
            out.push_back(t.id);
    return out;
}

// ---------------------------------------------------------------- pose

namespace {

struct Quat {
    double x = 0, y = 0, z = 0, w = 1;
    Quat operator*(const Quat& b) const
    {
        return Quat{w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                    w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    Quat conj() const { return Quat{-x, -y, -z, w}; }
    double dot(const Quat& b) const { return x * b.x + y * b.y + z * b.z + w * b.w; }
    void normalize()
    {
        const double l = std::sqrt(dot(*this));
        if (l > 0) {
            x /= l;
            y /= l;
            z /= l;
            w /= l;
        } else {
            *this = Quat();
        }
    }
    void rotate(const double* v, double* out) const
    {
        const Quat r = *this * Quat{v[0], v[1], v[2], 0} * conj();
        out[0] = r.x;
        out[1] = r.y;
        out[2] = r.z;
    }
};

Quat fromArray(const std::array<float, 4>& a)
{
    return Quat{a[0], a[1], a[2], a[3]};
}

// The rotation of a matrix that may also scale; mirrored axes are turned back.
Quat rotationOf(const Mat4& m)
{
    double c[3][3];
    for (int i = 0; i < 3; ++i) {
        double l = 0;
        for (int k = 0; k < 3; ++k)
            l += m.m[i * 4 + k] * m.m[i * 4 + k];
        l = std::sqrt(l);
        for (int k = 0; k < 3; ++k)
            c[i][k] = l > 0 ? m.m[i * 4 + k] / l : (i == k ? 1 : 0);
    }
    const double det = c[0][0] * (c[1][1] * c[2][2] - c[2][1] * c[1][2]) -
                       c[1][0] * (c[0][1] * c[2][2] - c[2][1] * c[0][2]) +
                       c[2][0] * (c[0][1] * c[1][2] - c[1][1] * c[0][2]);
    if (det < 0)
        for (auto& col : c)
            for (double& v : col)
                v = -v;
    // c[column][row]
    const double m00 = c[0][0], m11 = c[1][1], m22 = c[2][2], tr = m00 + m11 + m22;
    Quat q;
    if (tr > 0) {
        const double s = std::sqrt(tr + 1) * 2;
        q = Quat{(c[1][2] - c[2][1]) / s, (c[2][0] - c[0][2]) / s, (c[0][1] - c[1][0]) / s, s / 4};
    } else if (m00 > m11 && m00 > m22) {
        const double s = std::sqrt(1 + m00 - m11 - m22) * 2;
        q = Quat{s / 4, (c[1][0] + c[0][1]) / s, (c[2][0] + c[0][2]) / s, (c[1][2] - c[2][1]) / s};
    } else if (m11 > m22) {
        const double s = std::sqrt(1 + m11 - m00 - m22) * 2;
        q = Quat{(c[1][0] + c[0][1]) / s, s / 4, (c[2][1] + c[1][2]) / s, (c[2][0] - c[0][2]) / s};
    } else {
        const double s = std::sqrt(1 + m22 - m00 - m11) * 2;
        q = Quat{(c[2][0] + c[0][2]) / s, (c[2][1] + c[1][2]) / s, s / 4, (c[0][1] - c[1][0]) / s};
    }
    q.normalize();
    return q;
}

double angleBetween(const Quat& a, const Quat& b)
{
    return 2 * std::acos(std::min(1.0, std::fabs(a.dot(b)))) * 57.29577951308232;
}

Mat4 fromTrs(const double* t, const Quat& q, const double* s)
{
    Mat4 r = Mat4::identity();
    const double x = q.x, y = q.y, z = q.z, w = q.w;
    const double rot[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                           2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                           2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k)
            r.m[c * 4 + k] = rot[c * 3 + k] * s[c];
    for (int k = 0; k < 3; ++k)
        r.m[12 + k] = t[k];
    return r;
}

} // namespace

std::vector<PartPose> poseAt(const TglModel& model, const AglAnimation& anim, uint32_t frame)
{
    const size_t n = model.nodes.size();
    std::vector<Quat> rot(n);
    std::vector<std::array<double, 3> > pos(n);
    std::vector<int> state(n, 0);
    std::function<void(size_t)> solve = [&](size_t i) {
        if (state[i])
            return;
        state[i] = 1;
        const TglNode& node = model.nodes[i];
        int p = model.findNode(node.parent);
        if (p == int(i) || (p >= 0 && state[size_t(p)] == 1))
            p = -1;
        const int t = anim.findTrack(node.id);
        const float* place = p >= 0 ? node.relative : node.center;
        std::array<double, 3> at = {place[0], place[1], place[2]};
        Quat q;
        if (t >= 0) {
            const AglTrack& tr = anim.tracks[size_t(t)];
            if (!tr.rot.empty())
                q = fromArray(tr.rot[std::min<size_t>(frame, tr.rot.size() - 1)]);
            if (!tr.pos.empty()) {
                const auto& v = tr.pos[std::min<size_t>(frame, tr.pos.size() - 1)];
                at = {v[0], v[1], v[2]};
            }
        }
        if (p >= 0) {
            solve(size_t(p));
            double w[3];
            rot[size_t(p)].rotate(at.data(), w);
            for (int k = 0; k < 3; ++k)
                at[size_t(k)] = w[k] + pos[size_t(p)][size_t(k)];
            q = rot[size_t(p)] * q;
        }
        rot[i] = q;
        pos[i] = at;
        state[i] = 2;
    };
    std::vector<PartPose> out(n);
    for (size_t i = 0; i < n; ++i) {
        solve(i);
        const double axes[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (int a = 0; a < 3; ++a) {
            double w[3];
            rot[i].rotate(axes[a], w);
            for (int k = 0; k < 3; ++k)
                out[i].rot[a * 3 + k] = float(w[k]);
        }
        for (int k = 0; k < 3; ++k)
            out[i].center[k] = float(pos[i][size_t(k)]);
    }
    return out;
}

// -------------------------------------------------------------- import

namespace {

struct Channel {
    std::vector<double> times, values;
    int comps = 3;
    int mode = 0; // 0 linear, 1 step, 2 cubic spline

    void sample(double t, double* out) const
    {
        const size_t n = times.size();
        const size_t stride = size_t(comps) * (mode == 2 ? 3 : 1), first = mode == 2 ? size_t(comps) : 0;
        auto value = [&](size_t k) { return &values[k * stride + first]; };
        size_t hi = size_t(std::lower_bound(times.begin(), times.end(), t - 1e-7) - times.begin());
        if (hi == 0 || hi >= n || std::fabs(times[std::min(hi, n - 1)] - t) < 1e-6) {
            memcpy(out, value(hi >= n ? n - 1 : hi), sizeof(double) * size_t(comps));
        } else {
            const size_t lo = hi - 1;
            const double span = times[hi] - times[lo], u = span > 0 ? (t - times[lo]) / span : 0;
            const double *a = value(lo), *b = value(hi);
            if (mode == 1) {
                memcpy(out, a, sizeof(double) * size_t(comps));
            } else if (mode == 2) {
                const double *m0 = &values[lo * stride + size_t(comps) * 2], *m1 = &values[hi * stride];
                const double u2 = u * u, u3 = u2 * u;
                for (int k = 0; k < comps; ++k)
                    out[k] = (2 * u3 - 3 * u2 + 1) * a[k] + (u3 - 2 * u2 + u) * span * m0[k] +
                             (-2 * u3 + 3 * u2) * b[k] + (u3 - u2) * span * m1[k];
            } else if (comps == 4) { // shortest way round
                double d = 0;
                for (int k = 0; k < 4; ++k)
                    d += a[k] * b[k];
                const double sign = d < 0 ? -1 : 1, th = std::acos(std::min(1.0, std::fabs(d)));
                const double wa = th < 1e-5 ? 1 - u : std::sin((1 - u) * th) / std::sin(th);
                const double wb = (th < 1e-5 ? u : std::sin(u * th) / std::sin(th)) * sign;
                for (int k = 0; k < 4; ++k)
                    out[k] = a[k] * wa + b[k] * wb;
            } else {
                for (int k = 0; k < comps; ++k)
                    out[k] = a[k] + (b[k] - a[k]) * u;
            }
        }
    }
};

struct NodeMotion {
    Channel t, r, s;
};

// Bounds of a node's geometry in its own space, after `m`.
bool geometryBounds(const Gltf& g, const Json& node, const Mat4& m, double* mn, double* mx)
{
    bool any = false;
    for (int k = 0; k < 3; ++k) {
        mn[k] = 1e30;
        mx[k] = -1e30;
    }
    if (!node.has("mesh"))
        return false;
    for (const Json& prim : g.j["meshes"][size_t(node["mesh"].integer())]["primitives"].items()) {
        std::vector<double> pos;
        if (!g.accessor(prim["attributes"]["POSITION"].integer(-1), 3, &pos))
            continue;
        for (size_t v = 0; v + 2 < pos.size(); v += 3) {
            double p[3];
            m.dir(&pos[v], p);
            for (int k = 0; k < 3; ++k) {
                mn[k] = std::min(mn[k], p[k]);
                mx[k] = std::max(mx[k], p[k]);
            }
            any = true;
        }
    }
    return any;
}

} // namespace

bool importAnimation(const std::string& path, const TglModel& model, const AglAnimation* original,
                     AnimationImport* out, const ModelImportOptions* options, const std::string& name)
{
    *out = AnimationImport();
    const ModelImportOptions opt = options ? *options : ModelImportOptions();
    Gltf g;
    std::string err;
    if (!loadModelDocument(path, &g, &err)) {
        out->errors.push_back(err);
        return false;
    }
    const Json& gnodes = g.j["nodes"];
    const size_t nn = gnodes.size();
    GltfNodes tree;
    tree.resolve(g);

    // channels
    const Json& anims = g.j["animations"];
    std::vector<size_t> use;
    for (size_t i = 0; i < anims.size(); ++i) {
        const std::string n = anims[i]["name"].str();
        out->names.push_back(n.empty() ? "animation " + std::to_string(i + 1) : n);
        if (name.empty() || lower(out->names.back()) == lower(name))
            use.push_back(i);
    }
    if (use.empty()) {
        std::string have;
        for (const std::string& n : out->names)
            have += (have.empty() ? "" : ", ") + n;
        out->errors.push_back(anims.size() ? "the file has no animation \"" + name + "\" (it has: " + have + ")"
                                           : "the file has no animation");
        return false;
    }
    std::vector<NodeMotion> motion(nn);
    std::string skipped;
    double first = 1e30, last = 0;
    // Blender's FBX files hold every pair "object|action" of a file whose
    // objects have an action each; only an object with its own action counts.
    auto isPair = [&](const std::string& n, const std::string& object, bool own) {
        const size_t bar = n.find('|');
        if (bar == std::string::npos || (!object.empty() && n.substr(0, bar) != object))
            return false;
        const std::string obj = n.substr(0, bar), action = n.substr(bar + 1);
        return !own || (action.compare(0, obj.size(), obj) == 0 &&
                        (action.size() == obj.size() || !isalnum((unsigned char)action[obj.size()]) ||
                         action.compare(obj.size(), 6, "Action") == 0));
    };
    bool pairs = false;
    if (name.empty())
        for (size_t ai : use)
            pairs = pairs || (use.size() > 1 && isPair(anims[ai]["name"].str(), "", true));
    if (pairs)
        use.erase(std::remove_if(use.begin(), use.end(),
                                 [&](size_t ai) { return !isPair(anims[ai]["name"].str(), "", true); }),
                  use.end());
    size_t left_out = 0;
    for (size_t ai : use) {
        const Json& a = anims[ai];
        bool clash = false;
        for (const Json& ch : a["channels"].items()) {
            const size_t node = size_t(ch["target"]["node"].integer(-1));
            const std::string& what = ch["target"]["path"].str();
            if (node < nn && pairs && !isPair(a["name"].str(), gnodes[node]["name"].str(), true))
                continue;
            if (node >= nn || (what != "translation" && what != "rotation" && what != "scale"))
                continue;
            Channel& c = what == "translation" ? motion[node].t : what == "rotation" ? motion[node].r : motion[node].s;
            if (!c.times.empty()) { // one animation for each object is merged, a second one for the same is not
                clash = true;
                continue;
            }
            const Json& s = a["samplers"][size_t(ch["sampler"].integer(-1))];
            Channel in;
            in.comps = what == "rotation" ? 4 : 3;
            in.mode = s["interpolation"].str() == "STEP" ? 1 : s["interpolation"].str() == "CUBICSPLINE" ? 2 : 0;
            if (!g.accessor(s["input"].integer(-1), 1, &in.times) ||
                !g.accessor(s["output"].integer(-1), in.comps, &in.values) || in.times.empty() ||
                in.values.size() < in.times.size() * size_t(in.comps) * (in.mode == 2 ? 3 : 1)) {
                out->errors.push_back("bad animation data for " + gnodes[node]["name"].str());
                continue;
            }
            first = std::min(first, in.times.front());
            last = std::max(last, in.times.back());
            c = in;
        }
        if (clash && ++left_out <= 6)
            skipped += (skipped.empty() ? "" : ", ") + out->names[ai];
    }
    if (!skipped.empty())
        out->warnings.push_back("the file has several animations; left out: " + skipped + (left_out > 6 ? ", ..." : "") +
                                " (choose one by name)");
    if (first > last) {
        out->errors.push_back("the animation moves no part");
        return false;
    }

    // parts
    std::vector<FilePart> files(nn);
    for (size_t i = 0; i < nn; ++i)
        files[i] = FilePart{gnodes[i]["name"].str(), gnodes[i].has("mesh")};
    std::vector<std::string> how;
    const std::vector<int> match = matchParts(files, model, opt, &how, &out->errors);
    std::vector<int> file_of(model.nodes.size(), -1);
    size_t matched = 0;
    for (size_t i = 0; i < nn; ++i)
        if (match[i] >= 0) {
            file_of[size_t(match[i])] = int(i);
            ++matched;
        }
    std::string lost;
    for (size_t i = 0; i < nn; ++i) {
        const bool moves = !motion[i].t.times.empty() || !motion[i].r.times.empty();
        bool above = false; // moving a node above parts moves the parts
        for (size_t k = 0; k < nn && !above; ++k)
            for (int p = match[k] >= 0 ? tree.parent[k] : -1; p >= 0 && !above; p = tree.parent[size_t(p)])
                above = p == int(i);
        if (moves && match[i] < 0 && !above)
            lost += (lost.empty() ? "" : ", ") + files[i].name;
    }
    if (!matched) {
        out->errors.push_back("no part of the file matches the model");
        return false;
    }
    if (!lost.empty())
        out->warnings.push_back("moving parts the model does not have: " + lost);

    // The file's rest shape: how its parts are turned without the animation.
    // An editor may write the pose of the current frame there, or keep the
    // geometry in other axes (Blender's FBX files), so the model itself
    // decides: when one turn onto the axes makes all the geometry fit, that is
    // the rest shape of every part.
    double unit = 1;
    {
        double mc[3] = {0, 0, 0}, fc[3] = {0, 0, 0}, ms = 0, fs = 0;
        for (int pass = 0; pass < 2; ++pass)
            for (size_t o = 0; o < model.nodes.size(); ++o) {
                if (file_of[o] < 0)
                    continue;
                const Mat4& w = tree.world[size_t(file_of[o])];
                const double z[3] = {1, 1, -1};
                for (int k = 0; k < 3; ++k) {
                    const double a = model.nodes[o].center[k] * z[k], b = w.m[12 + k];
                    if (pass == 0) {
                        mc[k] += a / double(matched);
                        fc[k] += b / double(matched);
                    } else {
                        ms += (a - mc[k]) * (a - mc[k]);
                        fs += (b - fc[k]) * (b - fc[k]);
                    }
                }
            }
        const double ratio = fs > 1e-12 && ms > 1e-12 ? std::sqrt(ms / fs) : 1;
        if (ratio > 50 && ratio < 200)
            unit = 100;
        else if (ratio > 1 / 200.0 && ratio < 1 / 50.0)
            unit = 0.01;
        else if (opt.fit && (ratio > 1.02 || ratio < 1 / 1.02))
            unit = ratio;
        else if (ratio > 1.5 || ratio < 1 / 1.5)
            out->warnings.push_back("the parts are " + std::to_string(1 / ratio).substr(0, 5) + " times as far apart "
                                    "as in the model; use the fit option (--fit) to scale the movement");
        if (unit != 1)
            out->warnings.push_back("the movement is scaled by " + std::to_string(unit).substr(0, 6));
    }
    Mat4 place = Mat4::identity();
    {
        const double a = opt.turn * 3.14159265358979323846 / 180;
        place.m[0] = place.m[10] = std::cos(a) * unit;
        place.m[2] = -std::sin(a) * unit;
        place.m[8] = std::sin(a) * unit;
        place.m[5] = unit;
    }
    std::vector<Quat> rest(nn);
    std::vector<Quat> axes; // the 24 ways to turn onto the axes; the first is none
    {
        const double h = std::sqrt(0.5);
        const Quat gen[2] = {Quat{h, 0, 0, h}, Quat{0, h, 0, h}};
        axes.push_back(Quat());
        for (size_t i = 0; i < axes.size(); ++i)
            for (const Quat& r : gen) {
                const Quat q = r * axes[i];
                bool have = false;
                for (const Quat& o : axes)
                    have = have || std::fabs(q.dot(o)) > 0.999;
                if (!have)
                    axes.push_back(q);
            }
    }
    double size_sum = 0, err_file = 0;
    std::vector<double> err_axis(axes.size(), 0.0);
    for (size_t i = 0; i < nn; ++i) {
        const Mat4 w = place * tree.world[i];
        rest[i] = rotationOf(w);
        if (match[i] < 0)
            continue;
        const TglNode& on = model.nodes[size_t(match[i])];
        if (on.triangles.empty())
            continue;
        double omn[3] = {1e30, 1e30, 1e30}, omx[3] = {-1e30, -1e30, -1e30};
        for (const TglTriangle& t : on.triangles)
            for (uint32_t v : t.v)
                for (int k = 0; k < 3; ++k) {
                    const double p = on.vertices[v].pos[k] * (k == 2 ? -1.0 : 1.0);
                    omn[k] = std::min(omn[k], p);
                    omx[k] = std::max(omx[k], p);
                }
        double scale[3];
        for (int k = 0; k < 3; ++k) {
            double l = 0;
            for (int e = 0; e < 3; ++e)
                l += w.m[k * 4 + e] * w.m[k * 4 + e];
            scale[k] = std::sqrt(l);
        }
        auto error = [&](const Mat4& m, double* e) {
            double mn[3], mx[3];
            if (!geometryBounds(g, gnodes[i], m, mn, mx))
                return false;
            for (int k = 0; k < 3; ++k)
                *e += std::fabs(mn[k] - omn[k]) + std::fabs(mx[k] - omx[k]);
            return true;
        };
        if (!error(w, &err_file))
            continue;
        const double zero[3] = {0, 0, 0};
        for (size_t c = 0; c < axes.size(); ++c)
            error(fromTrs(zero, axes[c], scale), &err_axis[c]);
        for (int k = 0; k < 3; ++k)
            size_sum += omx[k] - omn[k];
    }
    if (size_sum > 0) {
        size_t best = 0;
        for (size_t c = 1; c < axes.size(); ++c)
            if (err_axis[c] < err_axis[best] - size_sum * 1e-3)
                best = c;
        if (err_axis[best] <= err_file + size_sum * 1e-3)
            std::fill(rest.begin(), rest.end(), axes[best]);
    }

    // frames
    const float rate = original && original->frames() ? std::fabs(original->frameRate()) : 30.0f;
    double start = 0;
    uint32_t frames = uint32_t(std::max(0L, std::lround(last * rate))) + 1;
    if (first > 0.5 / rate) { // Blender starts at frame 1, others anywhere
        start = first;
        frames = uint32_t(std::max(0L, std::lround((last - first) * rate))) + 1;
        const uint32_t from_zero = uint32_t(std::lround(last * rate)) + 1;
        if (original && from_zero == original->frames()) {
            start = 0;
            frames = from_zero;
        }
    }
    if (original && original->frames()) {
        const int diff = int(frames) - int(original->frames());
        if (diff != 0 && std::abs(diff) <= 1)
            frames = original->frames();
        else if (diff)
            out->warnings.push_back("the animation has " + std::to_string(frames) + " frames, the original " +
                                    std::to_string(original->frames()) +
                                    "; footsteps and other timed events in the model's .ini use frame numbers");
    }
    if (frames > 3000) {
        out->errors.push_back("the animation has " + std::to_string(frames) + " frames; at most 3000");
        return false;
    }

    // every part in every frame, in game space
    const size_t mn = model.nodes.size();
    std::vector<std::vector<Quat> > rot(mn, std::vector<Quat>(frames));
    std::vector<std::vector<std::array<double, 3> > > pos(mn, std::vector<std::array<double, 3> >(frames));
    std::vector<int> mparent(mn, -1);
    for (size_t o = 0; o < mn; ++o) {
        const int p = model.findNode(model.nodes[o].parent);
        mparent[o] = p == int(o) ? -1 : p;
    }
    // parts the file does not have move with their parent
    std::vector<Mat4> world(nn);
    for (uint32_t f = 0; f < frames; ++f) {
        const double t = start + double(f) / rate;
        std::vector<int> done(nn, 0);
        std::function<void(size_t)> solve = [&](size_t i) {
            if (done[i])
                return;
            done[i] = 1;
            const NodeMotion& nm = motion[i];
            Mat4 local = nodeMatrix(gnodes[i]);
            if (!nm.t.times.empty() || !nm.r.times.empty() || !nm.s.times.empty()) {
                double tr[3] = {local.m[12], local.m[13], local.m[14]}, sc[3];
                Quat q = rotationOf(local);
                for (int k = 0; k < 3; ++k) {
                    double l = 0;
                    for (int e = 0; e < 3; ++e)
                        l += local.m[k * 4 + e] * local.m[k * 4 + e];
                    sc[k] = std::sqrt(l);
                }
                if (!nm.t.times.empty())
                    nm.t.sample(t, tr);
                if (!nm.s.times.empty())
                    nm.s.sample(t, sc);
                if (!nm.r.times.empty()) {
                    double v[4];
                    nm.r.sample(t, v);
                    q = Quat{v[0], v[1], v[2], v[3]};
                    q.normalize();
                }
                local = fromTrs(tr, q, sc);
            }
            if (tree.parent[i] >= 0) {
                solve(size_t(tree.parent[i]));
                world[i] = world[size_t(tree.parent[i])] * local;
            } else {
                world[i] = place * local;
            }
        };
        for (size_t o = 0; o < mn; ++o) {
            if (file_of[o] < 0)
                continue;
            const size_t i = size_t(file_of[o]);
            solve(i);
            // the turn since the rest shape; z is mirrored between the spaces
            const Quat q = rotationOf(world[i]) * rest[i].conj();
            rot[o][f] = Quat{-q.x, -q.y, q.z, q.w};
            pos[o][f] = {world[i].m[12], world[i].m[13], -world[i].m[14]};
        }
    }

    // tracks relative to the parents
    double size = 1;
    for (const TglNode& n : model.nodes)
        for (float c : n.center)
            size = std::max(size, std::fabs(double(c)));
    const double same_pos = size * 2e-4, moved = size * 2e-3;
    out->anim = AglAnimation();
    std::vector<size_t> order;
    std::set<size_t> listed;
    if (original)
        for (const AglTrack& t : original->tracks) {
            const int o = model.findNode(t.id);
            if (o >= 0 && listed.insert(size_t(o)).second)
                order.push_back(size_t(o));
        }
    const size_t original_count = order.size();
    for (size_t o = 0; o < mn; ++o)
        if (listed.insert(o).second)
            order.push_back(o);
    std::string kept;
    for (size_t k = 0; k < order.size(); ++k) {
        const size_t o = order[k];
        const TglNode& node = model.nodes[o];
        const int ot = original ? original->findTrack(node.id) : -1;
        const AglTrack* before = ot >= 0 ? &original->tracks[size_t(ot)] : nullptr;
        // the nearest part above it that the file has
        int p = mparent[o];
        AglTrack t;
        t.id = before ? before->id : node.id;
        t.frames = frames;
        t.frame_rate = original && original->frames() ? original->frameRate() : 30.0f;
        t.tick_rate = original && original->frames() ? original->tracks[0].tick_rate : 160.0f;
        if (file_of[o] < 0 || (p >= 0 && file_of[size_t(p)] < 0)) {
            if (before && before->frames == frames) {
                out->anim.tracks.push_back(*before);
                kept += (kept.empty() ? "" : ", ") + node.id;
            }
            continue;
        }
        bool turns = false, moves = false;
        const float* stays = p >= 0 ? node.relative : node.center;
        Quat prev;
        for (uint32_t f = 0; f < frames; ++f) {
            Quat q = rot[o][f];
            double c[3] = {pos[o][f][0], pos[o][f][1], pos[o][f][2]};
            if (p >= 0) {
                const Quat inv = rot[size_t(p)][f].conj();
                for (int e = 0; e < 3; ++e)
                    c[e] -= pos[size_t(p)][f][size_t(e)];
                double r[3];
                inv.rotate(c, r);
                memcpy(c, r, sizeof(c));
                q = inv * q;
            }
            q.normalize();
            if (q.dot(prev) < 0)
                q = Quat{-q.x, -q.y, -q.z, -q.w};
            std::array<float, 4> qa = {float(q.x), float(q.y), float(q.z), float(q.w)};
            std::array<float, 3> ca = {float(c[0]), float(c[1]), float(c[2])};
            if (before && f < before->rot.size() && before->frames == frames &&
                angleBetween(q, fromArray(before->rot[f])) < 0.1) {
                qa = before->rot[f];
                q = fromArray(qa);
            }
            if (before && f < before->pos.size() && before->frames == frames) {
                double d = 0;
                for (size_t e = 0; e < 3; ++e)
                    d = std::max(d, std::fabs(double(before->pos[f][e]) - c[e]));
                if (d < same_pos)
                    ca = before->pos[f];
            }
            prev = q;
            turns = turns || angleBetween(q, Quat()) > 0.1;
            for (int e = 0; e < 3; ++e)
                moves = moves || std::fabs(c[e] - stays[e]) > moved;
            t.rot.push_back(qa);
            t.pos.push_back(ca);
        }
        if (!turns && !(before && !before->rot.empty()))
            t.rot.clear();
        if (!moves && !(before && !before->pos.empty()))
            t.pos.clear();
        if (k < original_count || !t.rot.empty() || !t.pos.empty())
            out->anim.tracks.push_back(t);
    }
    if (!kept.empty())
        out->warnings.push_back("not in the file, kept from the original: " + kept);
    if (out->anim.tracks.empty())
        out->errors.push_back("the animation moves no part of the model");
    return out->errors.empty();
}

} // namespace mc2mk
