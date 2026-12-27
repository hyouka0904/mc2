// SPDX-License-Identifier: GPL-3.0-only
#include "mk_model.h"
#include "mk_anim.h"
#include "mk_gltf.h"
#include "mk_parts.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>

namespace fs = std::filesystem;

namespace mc2mk {

static const uint32_t kShapeVersion = 0xBAFDECAF;
static const size_t kNodeId = 25;
static const size_t kTexName = 256;

// ------------------------------------------------------------------ TGL

std::string TglTexture::fileName() const
{
    return lower(baseName(name));
}

int TglModel::findNode(const std::string& id) const
{
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].id == id)
            return int(i);
    const std::string l = lower(id);
    for (size_t i = 0; i < nodes.size(); ++i)
        if (lower(nodes[i].id) == l)
            return int(i);
    return -1;
}

size_t TglModel::triangleCount() const
{
    size_t n = 0;
    for (const TglNode& node : nodes)
        n += node.triangles.size();
    return n;
}

size_t TglModel::vertexCount() const
{
    size_t n = 0;
    for (const TglNode& node : nodes)
        n += node.vertices.size();
    return n;
}

static std::string fixedString(Reader& r, size_t n)
{
    std::string s(n, '\0');
    r.read(&s[0], n);
    s.resize(strnlen(s.c_str(), n));
    return s;
}

static void putFixed(Writer& w, const std::string& s, size_t n)
{
    std::string b(n, '\0');
    memcpy(&b[0], s.data(), std::min(s.size(), n - 1));
    w.put(b.data(), n);
}

bool readTgl(const Bytes& data, TglModel* out, std::string* error)
{
    auto fail = [&](const std::string& why) {
        if (error)
            *error = "TGL: " + why;
        return false;
    };
    Reader r(data);
    if (r.u32() != kShapeVersion)
        return fail("not a shape file (or an unsupported version)");
    const uint32_t nodes = r.u32(), textures = r.u32();
    if (nodes > 100000 || textures > 4096)
        return fail("bad header");
    *out = TglModel();
    for (uint32_t i = 0; i < textures; ++i) {
        TglTexture t;
        t.name = fixedString(r, kTexName);
        t.node_index = r.u32();
        t.handle = r.u32();
        t.alpha = r.u8();
        uint8_t pad[3];
        r.read(pad, 3);
        out->textures.push_back(t);
    }
    for (uint32_t i = 0; i < nodes && r.ok; ++i) {
        TglNode n;
        const uint32_t kind = r.u32();
        if (kind > 1)
            return fail("unknown node kind " + std::to_string(kind));
        n.shape = kind == 1;
        if (n.shape) {
            const uint32_t nv = r.u32();
            if (nv > r.left() / 28)
                return fail("vertex count past the end");
            n.vertices.resize(nv);
            for (TglVertex& v : n.vertices) {
                for (float& f : v.pos)
                    f = r.f32();
                for (float& f : v.normal)
                    f = r.f32();
                v.argb = r.u32();
            }
            const uint32_t nt = r.u32();
            if (nt > r.left() / 56)
                return fail("triangle count past the end");
            n.triangles.resize(nt);
            for (TglTriangle& t : n.triangles) {
                for (uint32_t& v : t.v)
                    v = r.u32();
                t.texture = r.u32();
                t.flags = r.u32();
                for (float& f : t.uv)
                    f = r.f32();
                for (float& f : t.normal)
                    f = r.f32();
            }
            const uint32_t nx = r.u32();
            if (nx > r.left() / 12)
                return fail("texture count past the end");
            n.textures.resize(nx);
            for (TglTinyTexture& t : n.textures) {
                t.node_index = r.u32();
                t.handle = r.u32();
                t.alpha = r.u8();
                uint8_t pad[3];
                r.read(pad, 3);
            }
        }
        for (float& f : n.center)
            f = r.f32();
        for (float& f : n.relative)
            f = r.f32();
        n.id = fixedString(r, kNodeId);
        n.parent = fixedString(r, kNodeId);
        out->nodes.push_back(std::move(n));
    }
    if (!r.ok)
        return fail("file is truncated");
    for (const TglNode& n : out->nodes)
        for (const TglTriangle& t : n.triangles)
            for (uint32_t v : t.v)
                if (v >= n.vertices.size())
                    return fail("node " + n.id + " has a triangle with a bad vertex number");
    return true;
}

Bytes writeTgl(const TglModel& m)
{
    Writer w;
    w.u32(kShapeVersion);
    w.u32((uint32_t)m.nodes.size());
    w.u32((uint32_t)m.textures.size());
    const uint8_t pad[3] = {0, 0, 0};
    for (const TglTexture& t : m.textures) {
        putFixed(w, t.name, kTexName);
        w.u32(t.node_index);
        w.u32(t.handle);
        w.u8(t.alpha);
        w.put(pad, 3);
    }
    for (const TglNode& n : m.nodes) {
        w.u32(n.shape ? 1 : 0);
        if (n.shape) {
            w.u32((uint32_t)n.vertices.size());
            for (const TglVertex& v : n.vertices) {
                for (float f : v.pos)
                    w.f32(f);
                for (float f : v.normal)
                    w.f32(f);
                w.u32(v.argb);
            }
            w.u32((uint32_t)n.triangles.size());
            for (const TglTriangle& t : n.triangles) {
                for (uint32_t v : t.v)
                    w.u32(v);
                w.u32(t.texture);
                w.u32(t.flags);
                for (float f : t.uv)
                    w.f32(f);
                for (float f : t.normal)
                    w.f32(f);
            }
            w.u32((uint32_t)n.textures.size());
            for (const TglTinyTexture& t : n.textures) {
                w.u32(t.node_index);
                w.u32(t.handle);
                w.u8(t.alpha);
                w.put(pad, 3);
            }
        }
        for (float f : n.center)
            w.f32(f);
        for (float f : n.relative)
            w.f32(f);
        putFixed(w, n.id, kNodeId);
        putFixed(w, n.parent, kNodeId);
    }
    return w.data;
}

// ----------------------------------------------------------- glTF export

namespace {

Json vec3(const float* v)
{
    Json a = Json::array();
    for (int i = 0; i < 3; ++i)
        a.push(double(v[i]));
    return a;
}

// Game space <-> glTF space: negate z.
inline void toGltf(const float* in, float* out)
{
    out[0] = in[0];
    out[1] = in[1];
    out[2] = -in[2];
}


} // namespace

const char* const kModelRootName = "mc2_root";

// Builds the document; `files` gets the PNG textures by name.
static Json buildGltf(const TglModel& model, const std::string& name, const TextureSource& textures, BinBuilder* builder,
                      std::map<std::string, Bytes>* files, const std::vector<NamedAnimation>& animations)
{
    BinBuilder& bb = *builder;
    Json root = Json::object();
    Json asset = Json::object();
    asset.set("version", "2.0");
    asset.set("generator", "MechCommander 2 mod studio");
    root.set("asset", asset);

    Json images = Json::array(), gltex = Json::array(), materials = Json::array();
    for (size_t i = 0; i < model.textures.size(); ++i) {
        const TglTexture& t = model.textures[i];
        const std::string file = t.fileName();
        Json mat = Json::object();
        mat.set("name", file);
        Json pbr = Json::object();
        pbr.set("metallicFactor", 0.0);
        pbr.set("roughnessFactor", 1.0);
        Image img;
        if (textures && textures(file, &img)) {
            const std::string png = stem(file) + ".png";
            (*files)[png] = encodePng(img);
            Json im = Json::object();
            im.set("uri", png);
            im.set("name", file);
            images.push(im);
            Json tx = Json::object();
            tx.set("source", images.size() - 1);
            gltex.push(tx);
            Json ref = Json::object();
            ref.set("index", gltex.size() - 1);
            pbr.set("baseColorTexture", ref);
        }
        mat.set("pbrMetallicRoughness", pbr);
        if (t.alpha) {
            mat.set("alphaMode", "MASK");
            mat.set("alphaCutoff", 0.5);
        }
        Json ex = Json::object(), mc2 = Json::object();
        mc2.set("name", t.name);
        mc2.set("alpha", int(t.alpha));
        ex.set("mc2", mc2);
        mat.set("extras", ex);
        materials.push(mat);
    }

    // parents
    std::vector<int> parent(model.nodes.size(), -1);
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const int p = model.findNode(model.nodes[i].parent);
        parent[i] = (p == int(i)) ? -1 : p;
    }
    // break cycles
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        std::set<int> seen;
        int c = int(i);
        while (c >= 0 && !seen.count(c)) {
            seen.insert(c);
            c = parent[c];
        }
        if (c >= 0)
            parent[i] = -1;
    }

    Json nodes = Json::array(), meshes = Json::array();
    std::vector<std::vector<int> > children(model.nodes.size());
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (parent[i] >= 0)
            children[size_t(parent[i])].push_back(int(i));
    for (size_t i = 0; i < model.nodes.size(); ++i) {
        const TglNode& n = model.nodes[i];
        Json gn = Json::object();
        gn.set("name", n.id);
        if (!children[i].empty()) {
            Json ch = Json::array();
            for (int c : children[i])
                ch.push(c);
            gn.set("children", ch);
        }
        float c[3], pc[3] = {0, 0, 0}, t[3];
        toGltf(n.center, c);
        if (parent[i] >= 0)
            toGltf(model.nodes[parent[i]].center, pc);
        for (int k = 0; k < 3; ++k)
            t[k] = c[k] - pc[k];
        if (t[0] || t[1] || t[2])
            gn.set("translation", vec3(t));
        Json ex = Json::object(), mc2 = Json::object();
        mc2.set("center", vec3(n.center));
        mc2.set("relative", vec3(n.relative));
        mc2.set("parent", n.parent);
        mc2.set("shape", n.shape);
        if (n.shape) {
            Json tiny = Json::array();
            for (const TglTinyTexture& tt : n.textures) {
                Json e = Json::array();
                e.push(double(tt.node_index));
                e.push(double(tt.handle));
                e.push(int(tt.alpha));
                tiny.push(e);
            }
            mc2.set("textures", tiny);
        }

        if (n.shape && !n.triangles.empty()) {
            bool uniform = true;
            for (const TglVertex& v : n.vertices)
                uniform = uniform && v.argb == n.vertices[0].argb;
            if (uniform && !n.vertices.empty())
                mc2.set("argb", double(n.vertices[0].argb));

            Json mesh = Json::object();
            mesh.set("name", n.id);
            Json prims = Json::array();
            std::vector<uint32_t> texs;
            for (const TglTriangle& tr : n.triangles)
                if (std::find(texs.begin(), texs.end(), tr.texture) == texs.end())
                    texs.push_back(tr.texture);
            for (uint32_t tex : texs) {
                std::vector<float> pos, nrm, uv, vid, col;
                std::vector<uint32_t> idx, tri_ids, flags;
                std::vector<float> fnorm;
                std::map<std::pair<uint32_t, std::pair<float, float> >, uint32_t> corner;
                float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
                bool any_flags = false;
                for (size_t ti = 0; ti < n.triangles.size(); ++ti) {
                    const TglTriangle& tr = n.triangles[ti];
                    if (tr.texture != tex)
                        continue;
                    uint32_t out_idx[3];
                    for (int k = 0; k < 3; ++k) {
                        const auto key = std::make_pair(tr.v[k], std::make_pair(tr.uv[k * 2], tr.uv[k * 2 + 1]));
                        auto it = corner.find(key);
                        if (it == corner.end()) {
                            const TglVertex& v = n.vertices[tr.v[k]];
                            float p[3], q[3];
                            toGltf(v.pos, p);
                            toGltf(v.normal, q);
                            for (int a = 0; a < 3; ++a) {
                                pos.push_back(p[a]);
                                nrm.push_back(q[a]);
                                mn[a] = std::min(mn[a], p[a]);
                                mx[a] = std::max(mx[a], p[a]);
                            }
                            uv.push_back(tr.uv[k * 2]);
                            uv.push_back(tr.uv[k * 2 + 1]);
                            vid.push_back(float(tr.v[k]));
                            col.push_back(((v.argb >> 16) & 255) / 255.0f);
                            col.push_back(((v.argb >> 8) & 255) / 255.0f);
                            col.push_back((v.argb & 255) / 255.0f);
                            col.push_back(((v.argb >> 24) & 255) / 255.0f);
                            it = corner.insert(std::make_pair(key, uint32_t(vid.size() - 1))).first;
                        }
                        out_idx[k] = it->second;
                    }
                    // reversed winding
                    idx.push_back(out_idx[0]);
                    idx.push_back(out_idx[2]);
                    idx.push_back(out_idx[1]);
                    tri_ids.push_back(uint32_t(ti));
                    flags.push_back(tr.flags);
                    any_flags = any_flags || tr.flags;
                    float fn[3];
                    toGltf(tr.normal, fn);
                    fnorm.insert(fnorm.end(), fn, fn + 3);
                }
                const size_t nv = vid.size();
                Json attrs = Json::object();
                attrs.set("POSITION", bb.add(pos.data(), pos.size() * 4, 5126, nv, "VEC3", 34962, mn, mx, 3));
                attrs.set("NORMAL", bb.add(nrm.data(), nrm.size() * 4, 5126, nv, "VEC3", 34962));
                attrs.set("TEXCOORD_0", bb.add(uv.data(), uv.size() * 4, 5126, nv, "VEC2", 34962));
                if (!uniform)
                    attrs.set("COLOR_0", bb.add(col.data(), col.size() * 4, 5126, nv, "VEC4", 34962));
                attrs.set("_MC2_VERTEX", bb.add(vid.data(), vid.size() * 4, 5126, nv, "SCALAR", 34962));
                Json prim = Json::object();
                prim.set("attributes", attrs);
                prim.set("indices", bb.add(idx.data(), idx.size() * 4, 5125, idx.size(), "SCALAR", 34963));
                if (tex < model.textures.size())
                    prim.set("material", tex);
                Json pex = Json::object(), pm = Json::object();
                pm.set("texture", double(tex));
                Json ids = Json::array(), fl = Json::array(), fnj = Json::array();
                for (uint32_t v : tri_ids)
                    ids.push(double(v));
                pm.set("triangles", ids);
                if (any_flags) {
                    for (uint32_t v : flags)
                        fl.push(double(v));
                    pm.set("flags", fl);
                }
                for (float v : fnorm)
                    fnj.push(double(v));
                pm.set("faceNormals", fnj);
                pex.set("mc2", pm);
                prim.set("extras", pex);
                prims.push(prim);
            }
            // vertices no triangle uses (kept so the numbering survives)
            std::vector<bool> used_v(n.vertices.size(), false);
            for (const TglTriangle& tr : n.triangles)
                for (uint32_t v : tr.v)
                    used_v[v] = true;
            Json spare = Json::array();
            for (size_t v = 0; v < n.vertices.size(); ++v)
                if (!used_v[v]) {
                    const TglVertex& tv = n.vertices[v];
                    Json e = Json::array();
                    e.push(v);
                    for (float f : tv.pos)
                        e.push(double(f));
                    for (float f : tv.normal)
                        e.push(double(f));
                    e.push(double(tv.argb));
                    spare.push(e);
                }
            if (spare.size())
                mc2.set("spareVertices", spare);
            mesh.set("primitives", prims);
            meshes.push(mesh);
            gn.set("mesh", meshes.size() - 1);
        }
        ex.set("mc2", mc2);
        gn.set("extras", ex);
        nodes.push(gn);
    }
    Json scene_nodes = Json::array();
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (parent[i] < 0)
            scene_nodes.push(int(i));
    Json scene = Json::object();
    scene.set("name", name);
    scene.set("nodes", scene_nodes);
    Json scenes = Json::array();
    scenes.push(scene);
    root.set("scene", 0);
    root.set("scenes", scenes);
    root.set("nodes", nodes);
    if (meshes.size())
        root.set("meshes", meshes);
    if (materials.size())
        root.set("materials", materials);
    if (gltex.size()) {
        root.set("textures", gltex);
        root.set("images", images);
        Json samplers = Json::array();
        Json s = Json::object();
        s.set("magFilter", 9729);
        s.set("minFilter", 9987);
        samplers.push(s);
        root.set("samplers", samplers);
        Json tx = Json::array();
        for (size_t i = 0; i < gltex.size(); ++i) {
            Json t = gltex[i];
            t.set("sampler", 0);
            tx.push(t);
        }
        root.set("textures", tx);
    }
    Json jas = Json::array();
    for (const NamedAnimation& na : animations) {
        Json ja = Json::object(), channels = Json::array(), samplers = Json::array();
        ja.set("name", na.name);
        std::map<std::pair<uint32_t, float>, int> clocks;
        for (const AglTrack& t : na.anim->tracks) {
            const int node = model.findNode(t.id);
            if (node < 0 || !t.frames)
                continue;
            const float fps = t.frame_rate != 0 ? std::fabs(t.frame_rate) : 30.0f;
            const auto key = std::make_pair(t.frames, fps);
            if (!clocks.count(key)) {
                std::vector<float> times;
                for (uint32_t f = 0; f < t.frames; ++f)
                    times.push_back(float(f) / fps);
                clocks[key] = bb.add(times.data(), times.size() * 4, 5126, times.size(), "SCALAR", 0, &times.front(),
                                     &times.back(), 1);
            }
            auto channel = [&](const char* what, int values) {
                Json s = Json::object(), c = Json::object(), target = Json::object();
                s.set("input", clocks[key]);
                s.set("output", values);
                s.set("interpolation", "LINEAR");
                samplers.push(s);
                target.set("node", node);
                target.set("path", what);
                c.set("sampler", samplers.size() - 1);
                c.set("target", target);
                channels.push(c);
            };
            if (!t.rot.empty()) {
                std::vector<float> v;
                float last[4] = {0, 0, 0, 0};
                for (const auto& q : t.rot) { // z mirrored; no jumps between q and -q
                    float g[4] = {-q[0], -q[1], q[2], q[3]};
                    if (g[0] * last[0] + g[1] * last[1] + g[2] * last[2] + g[3] * last[3] < 0)
                        for (float& x : g)
                            x = -x;
                    memcpy(last, g, sizeof(g));
                    v.insert(v.end(), g, g + 4);
                }
                channel("rotation", bb.add(v.data(), v.size() * 4, 5126, t.rot.size(), "VEC4", 0));
            }
            if (!t.pos.empty()) {
                std::vector<float> v;
                for (const auto& p : t.pos)
                    v.insert(v.end(), {p[0], p[1], -p[2]});
                channel("translation", bb.add(v.data(), v.size() * 4, 5126, t.pos.size(), "VEC3", 0));
            }
        }
        ja.set("channels", channels);
        ja.set("samplers", samplers);
        if (channels.size())
            jas.push(ja);
    }
    if (jas.size())
        root.set("animations", jas);
    Json ex = Json::object(), mc2 = Json::object();
    mc2.set("format", "tgl");
    mc2.set("note", "Exported for modding. Keep node names; see doc/en/modding.md.");
    ex.set("mc2", mc2);
    root.set("extras", ex);
    return root;
}

static void setBuffers(Json* root, const BinBuilder& bb, const std::string& uri)
{
    if (!bb.views.size())
        return;
    Json buffers = Json::array();
    Json b = Json::object();
    if (!uri.empty())
        b.set("uri", uri);
    b.set("byteLength", bb.bin.size());
    buffers.push(b);
    root->set("buffers", buffers);
    root->set("bufferViews", bb.views);
    if (bb.accessors.size())
        root->set("accessors", bb.accessors);
}

bool exportGltf(const TglModel& model, const std::string& out_dir, const std::string& name,
                const TextureSource& textures, std::string* error, const std::vector<NamedAnimation>& animations)
{
    BinBuilder bb;
    std::map<std::string, Bytes> files;
    Json root = buildGltf(model, name, textures, &bb, &files, animations);
    setBuffers(&root, bb, name + ".bin");
    for (const auto& f : files)
        if (!writeFile(joinPath(out_dir, f.first), f.second, error))
            return false;
    if (bb.views.size() && !writeFile(joinPath(out_dir, name + ".bin"), bb.bin, error))
        return false;
    return writeText(joinPath(out_dir, name + ".gltf"), root.dump(true) + "\n", error);
}

bool exportGlb(const TglModel& model, const std::string& out_path, const TextureSource& textures,
               std::string* error, const std::vector<NamedAnimation>& animations)
{
    BinBuilder bb;
    std::map<std::string, Bytes> files;
    Json root = buildGltf(model, stem(out_path), textures, &bb, &files, animations);
    Json images = Json::array();
    for (const Json& im : root["images"].items()) {
        const Bytes& png = files[im["uri"].str()];
        while (bb.bin.size() % 4)
            bb.bin.push_back(0);
        Json view = Json::object();
        view.set("buffer", 0);
        view.set("byteOffset", bb.bin.size());
        view.set("byteLength", png.size());
        bb.views.push(view);
        bb.bin.insert(bb.bin.end(), png.begin(), png.end());
        Json e = Json::object();
        e.set("name", im["name"]);
        e.set("mimeType", "image/png");
        e.set("bufferView", bb.views.size() - 1);
        images.push(e);
    }
    if (images.size())
        root.set("images", images);
    while (bb.bin.size() % 4)
        bb.bin.push_back(0);
    setBuffers(&root, bb, std::string());
    std::string text = root.dump();
    while (text.size() % 4)
        text += ' ';
    Writer w;
    w.put("glTF", 4);
    w.u32(2);
    w.u32(uint32_t(12 + 8 + text.size() + (bb.bin.empty() ? 0 : 8 + bb.bin.size())));
    w.u32(uint32_t(text.size()));
    w.u32(0x4E4F534A);
    w.put(text.data(), text.size());
    if (!bb.bin.empty()) {
        w.u32(uint32_t(bb.bin.size()));
        w.u32(0x004E4942);
        w.put(bb.bin.data(), bb.bin.size());
    }
    return writeFile(out_path, w.data, error);
}

// ----------------------------------------------------------- glTF import

namespace {

std::string joinNames(const std::vector<std::string>& v)
{
    std::string s;
    for (size_t i = 0; i < v.size() && i < 8; ++i)
        s += (i ? ", " : "") + v[i];
    if (v.size() > 8)
        s += " and " + std::to_string(v.size() - 8) + " more";
    return s;
}

// The texture most of a part's triangles use.
uint32_t mainTexture(const TglNode& n)
{
    std::map<uint32_t, size_t> count;
    for (const TglTriangle& t : n.triangles)
        ++count[t.texture];
    uint32_t best = 0;
    size_t most = 0;
    for (const auto& kv : count)
        if (kv.second > most) {
            best = kv.first;
            most = kv.second;
        }
    return best;
}

// Vertex normals for files without them: the average of the triangles at a
// vertex, by area.
void smoothNormals(TglNode* n)
{
    std::vector<double> sum(n->vertices.size() * 3, 0.0);
    for (const TglTriangle& t : n->triangles) {
        const float *a = n->vertices[t.v[0]].pos, *b = n->vertices[t.v[1]].pos, *c = n->vertices[t.v[2]].pos;
        const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const double f[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        for (uint32_t i : t.v)
            for (int k = 0; k < 3; ++k)
                sum[size_t(i) * 3 + size_t(k)] += f[k];
    }
    for (size_t i = 0; i < n->vertices.size(); ++i) {
        const double* s = &sum[i * 3];
        const double len = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
        for (int k = 0; k < 3; ++k)
            n->vertices[i].normal[k] = len > 0 ? float(s[k] / len) : (k == 1 ? 1.0f : 0.0f);
    }
}

bool near3(const float* a, const double* b, double tol)
{
    for (int i = 0; i < 3; ++i)
        if (std::fabs(a[i] - b[i]) > tol)
            return false;
    return true;
}

} // namespace

// Bounds in game space: of the original's own geometry, and of the file's.
struct Bounds {
    double mn[3] = {1e30, 1e30, 1e30}, mx[3] = {-1e30, -1e30, -1e30};
    void add(const double* p)
    {
        for (int k = 0; k < 3; ++k) {
            mn[k] = std::min(mn[k], p[k]);
            mx[k] = std::max(mx[k], p[k]);
        }
    }
    bool empty() const { return mn[0] > mx[0]; }
    double size(int k) const { return mx[k] - mn[k]; }
    double mid(int k) const { return (mn[k] + mx[k]) / 2; }
};

// Applies --turn and --fit to the world matrices and warns when a model does
// not look like it stands where the original does.
static void fitToOriginal(const Gltf& g, const TglModel* original, const ModelImportOptions& opt,
                          const std::vector<bool>& dropped, const std::vector<int>& match, std::vector<Mat4>* world,
                          GltfImport* out)
{
    const Json& gnodes = g.j["nodes"];
    const size_t nn = gnodes.size();
    const int turn = ((opt.turn % 360) + 360) % 360;
    if (turn) {
        const double a = turn * 3.14159265358979323846 / 180;
        double c = std::cos(a), s = std::sin(a);
        if (turn % 90 == 0) { // exact quarter turns
            c = std::round(c);
            s = std::round(s);
        }
        Mat4 t = Mat4::identity();
        t.m[0] = c;
        t.m[2] = -s;
        t.m[8] = s;
        t.m[10] = c;
        for (Mat4& w : *world)
            w = t * w;
    }
    if (!original)
        return;
    Bounds ob, fb;
    for (const TglNode& n : original->nodes)
        if (!isHelperPart(n.id))
            for (const TglTriangle& t : n.triangles)
                for (uint32_t v : t.v) {
                    const double p[3] = {double(n.vertices[v].pos[0]) + n.center[0],
                                         double(n.vertices[v].pos[1]) + n.center[1],
                                         double(n.vertices[v].pos[2]) + n.center[2]};
                    ob.add(p);
                }
    for (size_t i = 0; i < nn; ++i) {
        const std::string& id = match[i] >= 0 ? original->nodes[size_t(match[i])].id : gnodes[i]["name"].str();
        if (dropped[i] || !gnodes[i].has("mesh") || isHelperPart(id))
            continue;
        for (const Json& prim : g.j["meshes"][size_t(gnodes[i]["mesh"].integer())]["primitives"].items()) {
            std::vector<double> pos;
            if (!g.accessor(prim["attributes"]["POSITION"].integer(-1), 3, &pos))
                continue;
            for (size_t v = 0; v + 2 < pos.size(); v += 3) {
                double p[3];
                (*world)[i].point(&pos[v], p);
                p[2] = -p[2];
                fb.add(p);
            }
        }
    }
    if (ob.empty() || fb.empty() || fb.size(1) <= 0 || ob.size(1) <= 0)
        return;
    char buf[240];
    const double ratio = ob.size(1) / fb.size(1);
    if (opt.fit) {
        // the same height, standing on the same ground at the same place
        Mat4 t = Mat4::identity();
        for (int k = 0; k < 3; ++k) {
            t.m[k * 5] = ratio;
            t.m[12 + k] = k == 1 ? ob.mn[1] - fb.mn[1] * ratio : ob.mid(k) - fb.mid(k) * ratio;
        }
        t.m[14] = -t.m[14];
        for (Mat4& w : *world)
            w = t * w;
        if (std::fabs(ratio - 1) > 1e-3) {
            snprintf(buf, sizeof(buf), "scaled by %.4g to the original's height", ratio);
            out->warnings.push_back(buf);
        }
        return;
    }
    if ((ratio > 80 && ratio < 125) || (ratio > 1 / 125.0 && ratio < 1 / 80.0)) {
        // metres in one program, centimetres in the other (FBX)
        const double unit = ratio > 1 ? 100 : 0.01;
        Mat4 t = Mat4::identity();
        t.m[0] = t.m[5] = t.m[10] = unit;
        for (Mat4& w : *world)
            w = t * w;
        for (int k = 0; k < 3; ++k) {
            fb.mn[k] *= unit;
            fb.mx[k] *= unit;
        }
        snprintf(buf, sizeof(buf), "the file's unit differs from the original's; scaled by %g", unit);
        out->warnings.push_back(buf);
    } else if (ratio > 1.6 || ratio < 1 / 1.6) {
        snprintf(buf, sizeof(buf), "the model is %.3g times as high as the original (%.4g, original %.4g); "
                 "use the fit option (--fit) to scale it", 1 / ratio, fb.size(1), ob.size(1));
        out->warnings.push_back(buf);
        return; // places cannot be compared
    }
    // facing: where the matching parts are after each quarter turn
    double err[4] = {0, 0, 0, 0};
    size_t n = 0;
    for (size_t i = 0; i < nn; ++i) {
        if (match[i] < 0 || dropped[i])
            continue;
        const TglNode& on = original->nodes[size_t(match[i])];
        double c[3];
        const double zero[3] = {0, 0, 0};
        if (gnodes[i].has("mesh")) { // the middle of its geometry (flat formats have no centres)
            Bounds a, b;
            for (const TglVertex& v : on.vertices) {
                const double p[3] = {double(v.pos[0]) + on.center[0], double(v.pos[1]) + on.center[1],
                                     double(v.pos[2]) + on.center[2]};
                a.add(p);
            }
            for (const Json& prim : g.j["meshes"][size_t(gnodes[i]["mesh"].integer())]["primitives"].items()) {
                std::vector<double> pos;
                if (g.accessor(prim["attributes"]["POSITION"].integer(-1), 3, &pos))
                    for (size_t v = 0; v + 2 < pos.size(); v += 3) {
                        double p[3];
                        (*world)[i].point(&pos[v], p);
                        p[2] = -p[2];
                        b.add(p);
                    }
            }
            if (a.empty() || b.empty())
                continue;
            const double x = b.mid(0) - fb.mid(0), z = b.mid(2) - fb.mid(2);
            const double ox = a.mid(0) - ob.mid(0), oz = a.mid(2) - ob.mid(2);
            const double r[4][2] = {{x, z}, {-z, x}, {-x, -z}, {z, -x}};
            for (int k = 0; k < 4; ++k)
                err[k] += (r[k][0] - ox) * (r[k][0] - ox) + (r[k][1] - oz) * (r[k][1] - oz);
        } else {
            (*world)[i].point(zero, c);
            const double x = c[0] - fb.mid(0), z = -c[2] - fb.mid(2);
            const double ox = on.center[0] - ob.mid(0), oz = on.center[2] - ob.mid(2);
            const double r[4][2] = {{x, z}, {-z, x}, {-x, -z}, {z, -x}};
            for (int k = 0; k < 4; ++k)
                err[k] += (r[k][0] - ox) * (r[k][0] - ox) + (r[k][1] - oz) * (r[k][1] - oz);
        }
        ++n;
    }
    int best = 0;
    for (int k = 1; k < 4; ++k)
        if (err[k] < err[best])
            best = k;
    const double size = std::max(ob.size(0), ob.size(2));
    if (n >= 3 && best && err[best] < err[0] * 0.5 && std::sqrt(err[0] / double(n)) > size * 0.1) {
        snprintf(buf, sizeof(buf), "the model seems to face another way than the original; try turning it by %d "
                 "degrees (--turn %d)", (best * 90 + turn) % 360, (best * 90 + turn) % 360);
        out->warnings.push_back(buf);
    } else if (std::fabs(fb.mid(0) - ob.mid(0)) > size || std::fabs(fb.mid(2) - ob.mid(2)) > size ||
               std::fabs(fb.mn[1] - ob.mn[1]) > ob.size(1) * 0.5) {
        out->warnings.push_back("the model is not where the original stands; use the fit option (--fit) to move it");
    }
}

bool importGltf(const std::string& path, const TglModel* original, GltfImport* out,
                const ModelImportOptions* options)
{
    *out = GltfImport();
    Gltf g;
    std::string err;
    if (!g.load(path, &err)) {
        out->errors.push_back(err);
        return false;
    }
    return importGltfDocument(g, original, out, options ? *options : ModelImportOptions());
}

bool importGltfDocument(const Gltf& g, const TglModel* original, GltfImport* out, const ModelImportOptions& opt)
{
    *out = GltfImport();
    const Json& gnodes = g.j["nodes"];
    const size_t nn = gnodes.size();
    if (!nn) {
        out->errors.push_back("the file has no nodes");
        return false;
    }

    GltfNodes tree;
    tree.resolve(g);
    std::vector<int>& parent = tree.parent;
    std::vector<Mat4>& world = tree.world;

    // Nodes that are not parts: the scene node a converter adds, and cameras
    // and lights the original does not know.
    auto nodeName = [&](size_t i) {
        const std::string n = gnodes[i]["name"].str();
        return n.empty() ? "node" + std::to_string(i) : n;
    };
    std::vector<bool> dropped(nn, false);
    for (size_t i = 0; i < nn; ++i) {
        const std::string l = lower(nodeName(i));
        const bool scene_item = gnodes[i].has("camera") || gnodes[i]["extensions"].has("KHR_lights_punctual") ||
                                l == "camera" || l == "light" || l == "lamp" || l == "sun";
        dropped[i] = (!opt.wrapper_node.empty() && parent[i] < 0 && gnodes[i]["name"].str() == opt.wrapper_node) ||
                     (!gnodes[i].has("mesh") && l.compare(0, strlen(kModelRootName), kModelRootName) == 0) ||
                     (scene_item && !gnodes[i].has("mesh") && !gnodes[i]["children"].size() &&
                      !(original && original->findNode(nodeName(i)) >= 0));
    }
    // a part's parent is the nearest node above it that is a part
    for (size_t i = 0; i < nn; ++i)
        while (parent[i] >= 0 && dropped[size_t(parent[i])])
            parent[i] = parent[size_t(parent[i])];

    // which original part each one replaces
    std::vector<int> match(nn, -1);
    std::vector<std::string> how(nn);
    {
        std::vector<FilePart> files;
        std::vector<size_t> index;
        for (size_t i = 0; i < nn; ++i)
            if (!dropped[i]) {
                files.push_back(FilePart{nodeName(i), gnodes[i].has("mesh")});
                index.push_back(i);
                out->file_parts.push_back(files.back().name);
            }
        if (original) {
            std::vector<std::string> h;
            const std::vector<int> found = matchParts(files, *original, opt, &h, &out->errors);
            for (size_t k = 0; k < files.size(); ++k) {
                match[index[k]] = found[k];
                how[index[k]] = h[k];
            }
        }
    }
    for (size_t i = 0; i < nn; ++i)
        if (gnodes[i].has("skin")) {
            // vertices of a skinned mesh are placed by its bones, not its node
            world[i] = Mat4::identity();
            out->warnings.push_back("node " + nodeName(i) + ": bones and skin weights are not used; the part is "
                                    "imported in its rest shape");
        }

    // size, place and facing against the original
    fitToOriginal(g, original, opt, dropped, match, &world, out);

    // textures (materials)
    TglModel& m = out->model;
    std::vector<int> mat_to_tex;
    if (original)
        m.textures = original->textures;
    auto findTexture = [&](const std::string& file) {
        for (size_t i = 0; i < m.textures.size(); ++i)
            if (m.textures[i].fileName() == lower(file))
                return int(i);
        return -1;
    };
    std::set<std::string> seen_images;
    std::set<int> used_materials;
    for (const Json& mesh : g.j["meshes"].items())
        for (const Json& prim : mesh["primitives"].items())
            used_materials.insert(prim["material"].integer(-1));
    for (const Json& mat : g.j["materials"].items()) {
        // converters add materials nobody uses or a default one for parts
        // without any
        const bool plain = lower(mat["name"].str()).compare(0, 15, "defaultmaterial") == 0 ||
                           mat["name"].str().empty() || (original && original->textures.empty());
        if (!used_materials.count(int(mat_to_tex.size())) ||
            (original && plain && !mat["pbrMetallicRoughness"].has("baseColorTexture"))) {
            mat_to_tex.push_back(-1);
            continue;
        }
        const int tex_index = mat["pbrMetallicRoughness"]["baseColorTexture"]["index"].integer(-1);
        const int img_index = tex_index >= 0 ? g.j["textures"][size_t(tex_index)]["source"].integer(-1) : -1;
        const Json& im = g.j["images"][size_t(img_index < 0 ? 0 : img_index)];
        // Blender appends ".001" to duplicate material names
        std::string mname = mat["name"].str();
        if (mname.size() > 4 && mname[mname.size() - 4] == '.' && isdigit((unsigned char)mname.back()))
            mname.resize(mname.size() - 4);
        // Collada readers number materials of the same name ("a.tga 1")
        const size_t tga = lower(mname).rfind(".tga");
        if (tga != std::string::npos && mname.find_first_not_of(" ._#-0123456789", tga + 4) == std::string::npos)
            mname.resize(tga + 4);
        else if (original && findTexture(mname) < 0) {
            const size_t end = mname.find_last_not_of("0123456789");
            if (end != std::string::npos && end + 1 < mname.size() && end > 0 && strchr(" ._", mname[end]) &&
                findTexture(mname.substr(0, end)) >= 0)
                mname.resize(end);
        }
        // the texture's file name, from the most to the least reliable source
        std::string file = mat["extras"]["mc2"]["name"].str();
        if (file.empty() && endsWith(mname, ".tga"))
            file = mname;
        if (file.empty() && img_index >= 0 && endsWith(im["name"].str(), ".tga"))
            file = im["name"].str();
        if (file.empty() && img_index >= 0 && !im["uri"].str().empty() && im["uri"].str().compare(0, 5, "data:"))
            file = stem(Gltf::uriDecode(im["uri"].str())) + ".tga";
        if (file.empty() && img_index >= 0 && !im["name"].str().empty())
            file = stem(im["name"].str()) + ".tga";
        if (file.empty())
            file = (mname.empty() ? "texture" + std::to_string(mat_to_tex.size()) : mname) + ".tga";
        file = baseName(file);
        // the original's texture names need not have an extension
        if (original && !mname.empty() && findTexture(file) < 0 && findTexture(mname) >= 0)
            file = mname;
        // same slot first: a model may list one file twice
        const size_t slot = mat_to_tex.size();
        int ti = slot < m.textures.size() && m.textures[slot].fileName() == lower(file) ? int(slot) : findTexture(file);
        if (ti < 0) {
            TglTexture t;
            const std::string& stored = mat["extras"]["mc2"]["name"].str();
            t.name = stored.empty() ? lower(file) : stored;
            t.alpha = uint8_t(mat["extras"]["mc2"].has("alpha") ? mat["extras"]["mc2"]["alpha"].integer()
                                                                : (mat["alphaMode"].str() == "MASK" ||
                                                                   mat["alphaMode"].str() == "BLEND"));
            m.textures.push_back(t);
            ti = int(m.textures.size() - 1);
        }
        mat_to_tex.push_back(ti);
        if (img_index >= 0 && !seen_images.count(m.textures[size_t(ti)].fileName())) {
            ImportedTexture it;
            it.file_name = m.textures[size_t(ti)].fileName();
            std::string ierr;
            if (g.image(img_index, &it.image, &ierr)) {
                seen_images.insert(it.file_name); // before the move empties it
                out->textures.push_back(std::move(it));
            } else {
                out->warnings.push_back(ierr.empty() ? "cannot read the image of " + file : ierr);
            }
        }
    }
    if (m.textures.size() > 255)
        out->errors.push_back("more than 255 textures");

    // nodes
    std::vector<TglNode> made(nn);
    std::vector<std::string> ids(nn);
    std::set<std::string> id_used;
    if (original)
        for (const TglNode& n : original->nodes)
            id_used.insert(lower(n.id));
    auto finalId = [&](size_t i) -> const std::string& {
        std::string& id = ids[i];
        if (!id.empty())
            return id;
        if (match[i] >= 0)
            return id = original->nodes[size_t(match[i])].id;
        id = nodeName(i);
        if (id.size() >= kNodeId) {
            const std::string full = id;
            id.resize(kNodeId - 1);
            for (int k = 1; id_used.count(lower(id)) && k < 1000; ++k) {
                const std::string tail = "~" + std::to_string(k);
                id = full.substr(0, kNodeId - 1 - tail.size()) + tail;
            }
            out->warnings.push_back("part name \"" + full + "\" is longer than 24 characters; it becomes \"" + id +
                                    "\"");
        }
        id_used.insert(lower(id));
        return id;
    };
    std::vector<bool> exact(nn, false); // unchanged against the original
    // stored distances depend on the model's size
    double tolerance = 1;
    if (original)
        for (const TglNode& on : original->nodes) {
            double far = 0;
            for (const TglVertex& v : on.vertices)
                for (float p : v.pos)
                    far = std::max(far, std::fabs(double(p)));
            for (float c : on.center)
                tolerance = std::max(tolerance, std::fabs(double(c)) + far);
        }
    tolerance *= 5e-5;
    // a model may list one texture file twice
    std::vector<uint32_t> same_texture;
    for (size_t i = 0; i < m.textures.size(); ++i)
        same_texture.push_back(uint32_t(findTexture(m.textures[i].fileName())));
    std::vector<std::string> moved_joints, reparented, orphans;
    double joint_limit = 1;
    if (original)
        for (const TglNode& on : original->nodes)
            for (int k = 0; k < 3; ++k)
                joint_limit = std::max(joint_limit, std::fabs(double(on.center[k])) * 0.05);
    for (size_t i = 0; i < nn; ++i) {
        const Json& gn = gnodes[i];
        const Json& mc2 = gn["extras"]["mc2"];
        TglNode& n = made[i];
        if (dropped[i])
            continue;
        const TglNode* on = match[i] >= 0 ? &original->nodes[size_t(match[i])] : nullptr;
        n.id = finalId(i);
        // centre
        const double origin[3] = {0, 0, 0};
        double wc[3];
        world[i].point(origin, wc);
        double gc[3] = {wc[0], wc[1], -wc[2]}; // back to game space
        if (mc2["center"].isArray() && mc2["center"].size() == 3) {
            float ec[3];
            for (int k = 0; k < 3; ++k)
                ec[k] = float(mc2["center"][k].num());
            if (near3(ec, gc, 1e-3))
                for (int k = 0; k < 3; ++k)
                    gc[k] = ec[k];
        }
        const bool original_centre =
            on && (opt.flat || (opt.original_centres && (gn.has("mesh") || gn["children"].size())));
        if (original_centre)
            for (int k = 0; k < 3; ++k)
                gc[k] = on->center[k];
        for (int k = 0; k < 3; ++k)
            n.center[k] = float(gc[k]);
        n.parent = parent[i] >= 0 ? finalId(size_t(parent[i]))
                                  : (mc2["parent"].isString() ? mc2["parent"].str() : "None");
        // A parent name that does not exist as a node (e.g. "None") stays as
        // stored; one renamed in the editor follows the hierarchy. A part of
        // the original keeps its parent there: animations are stored
        // relative to it.
        if (on) {
            if (parent[i] >= 0 && lower(n.parent) != lower(on->parent))
                reparented.push_back(n.id);
            n.parent = on->parent;
            if (!original_centre && original->findNode(on->parent) >= 0) {
                double d = 0;
                for (int k = 0; k < 3; ++k)
                    d = std::max(d, std::fabs(double(n.center[k]) - on->center[k]));
                if (d > joint_limit && (gn.has("mesh") || gn["children"].size()))
                    moved_joints.push_back(n.id);
            }
        } else if (original && parent[i] < 0 && gn.has("mesh") && !original->nodes.empty()) {
            // geometry of its own at the top level: moves with the body
            size_t root = 0;
            while (root + 1 < original->nodes.size() && original->findNode(original->nodes[root].parent) >= 0)
                ++root;
            n.parent = original->nodes[root].id;
            orphans.push_back(n.id);
        }
        n.shape = mc2["shape"].boolean(gn.has("mesh"));
        LostData lost;
        lost.normals = opt.no_normals;
        lost.alpha = opt.no_colour_alpha;
        lost.tolerance = tolerance;
        lost.same_texture = same_texture;
        lost.uv = lost.textures = true;
        const uint32_t argb = mc2.has("argb") ? uint32_t(mc2["argb"].num()) : 0xFF000000u;

        if (gn.has("mesh")) {
            n.shape = true;
            const Json& mesh = g.j["meshes"][size_t(gn["mesh"].integer())];
            // linear part of the world matrix for positions relative to the centre
            Mat4 lin = world[i];
            lin.m[12] = lin.m[13] = lin.m[14] = 0;
            // where the node is from the centre (not zero with the original's centres)
            double off[3] = {world[i].m[12] - gc[0], world[i].m[13] - gc[1], world[i].m[14] + gc[2]};
            if (!original_centre)
                off[0] = off[1] = off[2] = 0;
            bool identity = !off[0] && !off[1] && !off[2];
            for (int k = 0; k < 16; ++k)
                identity = identity && lin.m[k] == ((k % 5 == 0 && k != 15) || k == 15 ? 1.0 : 0.0);
            const bool flip = [&] {
                const double* a = lin.m;
                const double det = a[0] * (a[5] * a[10] - a[9] * a[6]) - a[4] * (a[1] * a[10] - a[9] * a[2]) +
                                   a[8] * (a[1] * a[6] - a[5] * a[2]);
                return det < 0;
            }();
            bool compute_normals = false, no_uv = false;
            if (mc2.has("argb"))
                lost.colours = false;
            std::map<long long, uint32_t> by_id;
            std::map<std::vector<float>, uint32_t> by_value;
            struct PendingTri {
                TglTriangle t;
                const Json* extras;
                size_t local;
            };
            std::vector<PendingTri> tris;
            for (const Json& prim : mesh["primitives"].items()) {
                const int mode = prim["mode"].integer(4);
                if (mode != 4) {
                    out->warnings.push_back("node " + n.id + ": only triangle meshes are converted");
                    continue;
                }
                const Json& at = prim["attributes"];
                std::vector<double> pos, nrm, uv, vid, col, idx;
                if (!g.accessor(at["POSITION"].integer(-1), 3, &pos)) {
                    out->errors.push_back("node " + n.id + ": missing or bad positions");
                    continue;
                }
                const size_t nv = pos.size() / 3;
                if (!at.has("NORMAL") || !g.accessor(at["NORMAL"].integer(), 3, &nrm))
                    nrm.clear();
                if (nrm.empty())
                    lost.normals = compute_normals = true;
                if (!at.has("TEXCOORD_0") || !g.accessor(at["TEXCOORD_0"].integer(), 2, &uv)) {
                    uv.assign(nv * 2, 0.0);
                    no_uv = true;
                } else {
                    lost.uv = false;
                }
                if (at.has("_MC2_VERTEX"))
                    g.accessor(at["_MC2_VERTEX"].integer(), 1, &vid);
                if (at.has("COLOR_0")) {
                    std::vector<double> c;
                    const Json& ca = g.j["accessors"][size_t(at["COLOR_0"].integer())];
                    if (g.accessor(at["COLOR_0"].integer(), ca["type"].str() == "VEC3" ? 3 : 4, &c)) {
                        const size_t ncomp = ca["type"].str() == "VEC3" ? 3 : 4;
                        lost.colours = false;
                        col.resize(nv * 4, 1.0);
                        for (size_t v = 0; v < nv && v * ncomp + ncomp <= c.size(); ++v)
                            for (size_t k = 0; k < ncomp; ++k)
                                col[v * 4 + k] = c[v * ncomp + k];
                    }
                }
                if (prim.has("indices")) {
                    if (!g.accessor(prim["indices"].integer(), 1, &idx)) {
                        out->errors.push_back("node " + n.id + ": bad indices");
                        continue;
                    }
                } else {
                    for (size_t v = 0; v < nv; ++v)
                        idx.push_back(double(v));
                }
                const int matidx = prim["material"].integer(-1);
                uint32_t tex = 0;
                if (!prim["extras"]["mc2"].has("texture") && on &&
                    (matidx < 0 || size_t(matidx) >= mat_to_tex.size() || mat_to_tex[size_t(matidx)] < 0))
                    tex = mainTexture(*on);
                else
                    lost.textures = false;
                if (matidx >= 0 && size_t(matidx) < mat_to_tex.size() && mat_to_tex[size_t(matidx)] >= 0)
                    tex = uint32_t(mat_to_tex[size_t(matidx)]);
                else if (prim["extras"]["mc2"].has("texture"))
                    tex = uint32_t(prim["extras"]["mc2"]["texture"].num());

                std::vector<uint32_t> local(nv);
                for (size_t v = 0; v < nv; ++v) {
                    double p[3] = {pos[v * 3], pos[v * 3 + 1], pos[v * 3 + 2]}, wp[3];
                    // untransformed nodes keep their values bit for bit (signs of zero too)
                    if (identity)
                        memcpy(wp, p, sizeof(wp));
                    else
                        lin.point(p, wp);
                    if (!identity)
                        for (int k = 0; k < 3; ++k)
                            wp[k] += off[k];
                    TglVertex tv;
                    tv.pos[0] = float(wp[0]);
                    tv.pos[1] = float(wp[1]);
                    tv.pos[2] = float(-wp[2]);
                    if (!nrm.empty()) {
                        double q[3] = {nrm[v * 3], nrm[v * 3 + 1], nrm[v * 3 + 2]}, wq[3];
                        if (identity) {
                            memcpy(wq, q, sizeof(wq));
                        } else {
                            lin.dir(q, wq);
                            const double len = std::sqrt(wq[0] * wq[0] + wq[1] * wq[1] + wq[2] * wq[2]);
                            if (len > 0)
                                for (double& x : wq)
                                    x /= len;
                        }
                        tv.normal[0] = float(wq[0]);
                        tv.normal[1] = float(wq[1]);
                        tv.normal[2] = float(-wq[2]);
                    }
                    tv.argb = argb;
                    if (!col.empty()) {
                        auto b = [&](size_t k) { return uint32_t(std::lround(std::min(1.0, std::max(0.0, col[v * 4 + k])) * 255)); };
                        tv.argb = b(3) << 24 | b(0) << 16 | b(1) << 8 | b(2);
                    }
                    uint32_t index;
                    if (!vid.empty()) {
                        const long long key = (long long)std::llround(vid[v]);
                        auto it = by_id.find(key);
                        if (it != by_id.end() && !memcmp(n.vertices[it->second].pos, tv.pos, 12)) {
                            index = it->second;
                        } else {
                            index = uint32_t(n.vertices.size());
                            n.vertices.push_back(tv);
                            if (it == by_id.end())
                                by_id[key] = index;
                        }
                    } else {
                        std::vector<float> key(tv.pos, tv.pos + 3);
                        key.insert(key.end(), tv.normal, tv.normal + 3);
                        key.push_back(float(tv.argb));
                        auto it = by_value.find(key);
                        if (it != by_value.end()) {
                            index = it->second;
                        } else {
                            index = uint32_t(n.vertices.size());
                            n.vertices.push_back(tv);
                            by_value[key] = index;
                        }
                    }
                    local[v] = index;
                }
                const Json* pex = &prim["extras"]["mc2"];
                for (size_t t = 0; t + 2 < idx.size(); t += 3) {
                    size_t c[3] = {size_t(idx[t]), size_t(idx[t + 1]), size_t(idx[t + 2])};
                    if (c[0] >= nv || c[1] >= nv || c[2] >= nv) {
                        out->errors.push_back("node " + n.id + ": index out of range");
                        break;
                    }
                    // glTF winding back to the game's (and undo a mirroring transform)
                    if (!flip)
                        std::swap(c[1], c[2]);
                    PendingTri pt;
                    pt.t.texture = tex;
                    for (int k = 0; k < 3; ++k) {
                        pt.t.v[k] = local[c[k]];
                        pt.t.uv[k * 2] = float(uv[c[k] * 2]);
                        pt.t.uv[k * 2 + 1] = float(uv[c[k] * 2 + 1]);
                    }
                    pt.extras = pex;
                    pt.local = t / 3;
                    tris.push_back(pt);
                }
            }
            if (!by_id.empty())
                for (const Json& e : mc2["spareVertices"].items()) {
                    const long long key = (long long)e[size_t(0)].num(-1);
                    if (key < 0 || by_id.count(key) || e.size() != 8)
                        continue;
                    TglVertex tv;
                    for (int k = 0; k < 3; ++k) {
                        tv.pos[k] = float(e[size_t(1 + k)].num());
                        tv.normal[k] = float(e[size_t(4 + k)].num());
                    }
                    tv.argb = uint32_t(e[size_t(7)].num());
                    by_id[key] = uint32_t(n.vertices.size());
                    n.vertices.push_back(tv);
                }
            // original vertex numbering when every vertex kept its number
            if (!by_id.empty() && by_id.size() == n.vertices.size()) {
                std::vector<uint32_t> remap(n.vertices.size());
                bool dense = true;
                for (const auto& kv : by_id) {
                    if (kv.first < 0 || size_t(kv.first) >= n.vertices.size()) {
                        dense = false;
                        break;
                    }
                    remap[kv.second] = uint32_t(kv.first);
                }
                if (dense) {
                    std::vector<TglVertex> sorted(n.vertices.size());
                    for (size_t v = 0; v < n.vertices.size(); ++v)
                        sorted[remap[v]] = n.vertices[v];
                    n.vertices.swap(sorted);
                    for (PendingTri& pt : tris)
                        for (uint32_t& v : pt.t.v)
                            v = remap[v];
                }
            }
            // flags, face normals and original order from the extras when
            // the primitive still has its triangle count
            std::map<const Json*, size_t> counts;
            for (const PendingTri& pt : tris)
                counts[pt.extras]++;
            std::vector<std::pair<double, TglTriangle> > ordered;
            for (const PendingTri& pt : tris) {
                TglTriangle t = pt.t;
                const Json& e = *pt.extras;
                const bool same = e["triangles"].size() == counts[pt.extras];
                double order = 1e9 + double(ordered.size());
                if (same) {
                    order = e["triangles"][pt.local].num();
                    t.flags = uint32_t(e["flags"][pt.local].num(0));
                    for (int k = 0; k < 3; ++k)
                        t.normal[k] = float(e["faceNormals"][pt.local * 3 + k].num());
                    t.normal[2] = -t.normal[2];
                } else {
                    const float* a = n.vertices[t.v[0]].pos;
                    const float* b = n.vertices[t.v[1]].pos;
                    const float* c = n.vertices[t.v[2]].pos;
                    const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                    const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                    // left-handed: clockwise front faces
                    double fnm[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
                    const double len = std::sqrt(fnm[0] * fnm[0] + fnm[1] * fnm[1] + fnm[2] * fnm[2]);
                    for (int k = 0; k < 3; ++k)
                        t.normal[k] = len > 0 ? float(fnm[k] / len) : 0.0f;
                }
                ordered.push_back(std::make_pair(order, t));
            }
            std::stable_sort(ordered.begin(), ordered.end(),
                             [](const std::pair<double, TglTriangle>& a, const std::pair<double, TglTriangle>& b) {
                                 return a.first < b.first;
                             });
            for (auto& o : ordered)
                n.triangles.push_back(o.second);
            if (compute_normals)
                smoothNormals(&n);
            if (on)
                exact[i] = restorePart(*on, lost, &n);
            if (no_uv && !exact[i])
                out->warnings.push_back("node " + n.id + ": no texture coordinates");
            if (n.triangles.size() * 3 > 65535)
                out->errors.push_back("node " + n.id + " has " + std::to_string(n.triangles.size()) +
                                      " triangles; at most 21845 per part");
        }
        if (on && !gn.has("mesh"))
            exact[i] = restorePart(*on, lost, &n);
        if (n.shape && !(exact[i] && m.textures.size() == original->textures.size())) {
            n.textures.clear();
            const Json& tiny = mc2["textures"];
            if (tiny.isArray() && (tiny.size() == m.textures.size() || !n.triangles.size())) {
                for (const Json& t : tiny.items()) {
                    TglTinyTexture tt;
                    tt.node_index = uint32_t(t[size_t(0)].num());
                    tt.handle = uint32_t(t[size_t(1)].num());
                    tt.alpha = uint8_t(t[size_t(2)].integer());
                    n.textures.push_back(tt);
                }
            } else {
                for (const TglTexture& t : m.textures) {
                    TglTinyTexture tt;
                    tt.alpha = t.alpha;
                    n.textures.push_back(tt);
                }
            }
        }
    }
    // order: the original's node order first
    std::vector<size_t> from_original;
    if (original) {
        std::vector<size_t> file_of(original->nodes.size(), nn);
        for (size_t i = 0; i < nn; ++i)
            if (match[i] >= 0)
                file_of[size_t(match[i])] = i;
        std::vector<std::string> filled;
        for (size_t o = 0; o < original->nodes.size(); ++o) {
            const TglNode& on = original->nodes[o];
            PartMatch pm;
            pm.original = on.id;
            pm.role = partRole(*original, o);
            const size_t i = file_of[o];
            if (i < nn) {
                pm.file = nodeName(i);
                pm.how = how[i];
                m.nodes.push_back(made[i]);
                from_original.push_back(o);
            } else if (opt.fill_missing || (opt.flat && on.triangles.empty())) {
                // the original's place without its geometry
                pm.how = "filled";
                TglNode n;
                n.id = on.id;
                n.parent = on.parent;
                memcpy(n.center, on.center, sizeof(n.center));
                if (on.triangles.empty()) {
                    n = on;
                    // one slot for each texture, also for added ones
                    for (size_t t = original->textures.size(); n.shape && t < m.textures.size(); ++t) {
                        TglTinyTexture tt;
                        tt.alpha = m.textures[t].alpha;
                        n.textures.push_back(tt);
                    }
                } else {
                    filled.push_back(on.id);
                }
                m.nodes.push_back(n);
                from_original.push_back(o);
            } else {
                pm.how = "missing";
                out->errors.push_back("node \"" + on.id + "\" (" + pm.role + ") of the original model is missing (the "
                                      "game finds weapons, effects and animated parts by these names)");
            }
            out->parts.push_back(pm);
        }
        if (!filled.empty())
            out->warnings.push_back("no geometry for " + joinNames(filled) + "; the parts are empty");
        if (!reparented.empty())
            out->warnings.push_back(joinNames(reparented) + ": the original's parent parts are used, because animations "
                                    "move the parts relative to them");
        if (!moved_joints.empty())
            out->warnings.push_back(joinNames(moved_joints) + ": these parts turn around other points than in the "
                                    "original; its animations may pull them out of place. Use the original's pivots "
                                    "(--pivots original) or change the animations too");
        if (!orphans.empty())
            out->warnings.push_back(joinNames(orphans) + ": new parts without a parent; they move with " +
                                    made[size_t(std::find(ids.begin(), ids.end(), orphans[0]) - ids.begin())].parent);
    }
    for (size_t i = 0; i < nn; ++i)
        if (!dropped[i] && match[i] < 0) {
            m.nodes.push_back(made[i]);
            if (original) {
                PartMatch pm;
                pm.file = nodeName(i);
                pm.how = "new";
                out->parts.push_back(pm);
            }
        }

    // relative centres
    std::map<std::string, const Json*> extras_of;
    for (size_t i = 0; i < nn; ++i)
        if (!dropped[i])
            extras_of.insert(std::make_pair(made[i].id, &gnodes[i]["extras"]["mc2"]));
    for (TglNode& n : m.nodes) {
        const int p = m.findNode(n.parent);
        const float none[3] = {0, 0, 0};
        const float* pc = p >= 0 && &m.nodes[size_t(p)] != &n ? m.nodes[size_t(p)].center : none;
        for (int k = 0; k < 3; ++k)
            n.relative[k] = float(double(n.center[k]) - pc[k]);
        // stored values are kept where nothing moved
        const size_t index = size_t(&n - m.nodes.data());
        const int o = index < from_original.size() ? int(from_original[index]) : -1;
        if (o >= 0) {
            const TglNode& on = original->nodes[size_t(o)];
            const int op = original->findNode(on.parent);
            if (!memcmp(on.center, n.center, sizeof(n.center)) &&
                (op < 0 || !memcmp(original->nodes[size_t(op)].center, pc, sizeof(none))))
                memcpy(n.relative, on.relative, sizeof(n.relative));
            continue;
        }
        auto ex = extras_of.find(n.id);
        if (ex == extras_of.end())
            continue;
        const Json &ec = (*ex->second)["center"], &er = (*ex->second)["relative"];
        if (ec.size() == 3 && er.size() == 3) {
            const double cc[3] = {n.center[0], n.center[1], n.center[2]};
            const float c[3] = {float(ec[size_t(0)].num()), float(ec[size_t(1)].num()), float(ec[size_t(2)].num())};
            float rel[3];
            for (size_t k = 0; k < 3; ++k)
                rel[k] = float(er[k].num());
            const double want[3] = {n.relative[0], n.relative[1], n.relative[2]};
            if (near3(c, cc, 1e-6) && (near3(rel, want, 1e-2) || p < 0))
                memcpy(n.relative, rel, sizeof(rel));
        }
    }

    // checks
    for (const TglNode& n : m.nodes)
        for (const TglTriangle& t : n.triangles)
            if (t.texture >= m.textures.size() && !m.textures.empty()) {
                out->errors.push_back("node " + n.id + " uses a texture that does not exist");
                break;
            }
    if (original) {
        const size_t a = original->triangleCount(), b = m.triangleCount();
        if (b > a * 4 && b > 2000)
            out->warnings.push_back("the model has " + std::to_string(b) + " triangles, the original " +
                                    std::to_string(a) + "; many units on screen may slow the game down");
    }
    return out->errors.empty();
}

bool writeImportedTextures(const std::vector<ImportedTexture>& textures, const std::string& dir,
                           const OriginalTexture& original, std::vector<std::string>* written,
                           std::vector<std::string>* notes, std::string* error)
{
    for (const ImportedTexture& t : textures) {
        Bytes like, enc;
        Image orig;
        const bool has_like = original && original(t.file_name, &like) && decodeTga(like, &orig, nullptr, nullptr);
        if (has_like && orig.w == t.image.w && orig.h == t.image.h && orig.rgba == t.image.rgba)
            continue;
        std::vector<std::string> changes;
        const Image img = fitTexture(t.image, has_like ? &orig : nullptr, &changes);
        for (const std::string& c : changes)
            notes->push_back(t.file_name + ": " + c);
        if (!encodeImage(t.file_name, img, has_like ? &like : nullptr, &enc, error) ||
            !writeFile(joinPath(dir, t.file_name), enc, error))
            return false;
        written->push_back(t.file_name);
    }
    return true;
}

std::string diffModels(const TglModel& a, const TglModel& b, float tol)
{
    auto feq = [&](const float* x, const float* y, int n) {
        for (int i = 0; i < n; ++i)
            if (std::fabs(x[i] - y[i]) > tol)
                return false;
        return true;
    };
    if (a.textures.size() != b.textures.size())
        return "texture count " + std::to_string(a.textures.size()) + " vs " + std::to_string(b.textures.size());
    for (size_t i = 0; i < a.textures.size(); ++i)
        if (a.textures[i].name != b.textures[i].name || a.textures[i].alpha != b.textures[i].alpha)
            return "texture " + std::to_string(i) + " differs";
    if (a.nodes.size() != b.nodes.size())
        return "node count " + std::to_string(a.nodes.size()) + " vs " + std::to_string(b.nodes.size());
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        const TglNode &x = a.nodes[i], &y = b.nodes[i];
        const std::string w = "node " + x.id + ": ";
        if (x.id != y.id || x.parent != y.parent || x.shape != y.shape)
            return w + "name/parent/kind differ (" + y.id + ", " + x.parent + " vs " + y.parent + ")";
        if (!feq(x.center, y.center, 3) || !feq(x.relative, y.relative, 3))
            return w + "centre differs";
        if (x.vertices.size() != y.vertices.size() || x.triangles.size() != y.triangles.size() ||
            x.textures.size() != y.textures.size())
            return w + "counts differ (" + std::to_string(x.vertices.size()) + "/" + std::to_string(y.vertices.size()) +
                   " vertices, " + std::to_string(x.triangles.size()) + "/" + std::to_string(y.triangles.size()) +
                   " triangles)";
        for (size_t v = 0; v < x.vertices.size(); ++v)
            if (!feq(x.vertices[v].pos, y.vertices[v].pos, 3) || !feq(x.vertices[v].normal, y.vertices[v].normal, 3) ||
                x.vertices[v].argb != y.vertices[v].argb)
                return w + "vertex " + std::to_string(v) + " differs";
        for (size_t t = 0; t < x.triangles.size(); ++t) {
            const TglTriangle &p = x.triangles[t], &q = y.triangles[t];
            if (memcmp(p.v, q.v, sizeof(p.v)) || p.texture != q.texture || p.flags != q.flags ||
                !feq(p.uv, q.uv, 6) || !feq(p.normal, q.normal, 3))
                return w + "triangle " + std::to_string(t) + " differs";
        }
        for (size_t t = 0; t < x.textures.size(); ++t)
            if (x.textures[t].alpha != y.textures[t].alpha || x.textures[t].node_index != y.textures[t].node_index)
                return w + "texture slot " + std::to_string(t) + " differs";
    }
    return std::string();
}

std::vector<std::string> checkModelFiles(const std::string& content_dir)
{
    std::vector<std::string> out;
    std::error_code ec;
    if (!fs::is_directory(content_dir, ec))
        return out;
    for (auto it = fs::recursive_directory_iterator(content_dir, ec); it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        if (ec)
            break;
        if (it->is_regular_file(ec) && endsWith(it->path().string(), ".ase"))
            out.push_back(fs::relative(it->path(), content_dir, ec).generic_string() +
                          ": the game rebuilds .tgl files from .ase on every start and tries to save them in the "
                          "game folder; convert it with the studio (or mc2mod model import) and ship the .tgl");
    }
    return out;
}

} // namespace mc2mk
