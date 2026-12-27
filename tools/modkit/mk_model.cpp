// SPDX-License-Identifier: GPL-3.0-only
#include "mk_model.h"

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

struct BinBuilder {
    Bytes bin;
    Json views = Json::array();
    Json accessors = Json::array();

    int add(const void* data, size_t bytes, int components_type, size_t count, const char* type, int target,
            const float* minv = nullptr, const float* maxv = nullptr, int ncomp = 0)
    {
        while (bin.size() % 4)
            bin.push_back(0);
        Json view = Json::object();
        view.set("buffer", 0);
        view.set("byteOffset", bin.size());
        view.set("byteLength", bytes);
        if (target)
            view.set("target", target);
        const uint8_t* p = static_cast<const uint8_t*>(data);
        bin.insert(bin.end(), p, p + bytes);
        views.push(view);
        Json acc = Json::object();
        acc.set("bufferView", views.size() - 1);
        acc.set("componentType", components_type);
        acc.set("count", count);
        acc.set("type", type);
        if (minv && maxv) {
            Json mn = Json::array(), mx = Json::array();
            for (int i = 0; i < ncomp; ++i) {
                mn.push(double(minv[i]));
                mx.push(double(maxv[i]));
            }
            acc.set("min", mn);
            acc.set("max", mx);
        }
        accessors.push(acc);
        return int(accessors.size() - 1);
    }
};

} // namespace

bool exportGltf(const TglModel& model, const std::string& out_dir, const std::string& name,
                const TextureSource& textures, std::string* error)
{
    Json root = Json::object();
    Json asset = Json::object();
    asset.set("version", "2.0");
    asset.set("generator", "MechCommander 2 mod studio");
    root.set("asset", asset);

    BinBuilder bb;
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
            std::string err;
            if (!writeFile(joinPath(out_dir, png), encodePng(img), &err)) {
                if (error)
                    *error = err;
                return false;
            }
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
    if (bb.accessors.size()) {
        Json buffers = Json::array();
        Json b = Json::object();
        b.set("uri", name + ".bin");
        b.set("byteLength", bb.bin.size());
        buffers.push(b);
        root.set("buffers", buffers);
        root.set("bufferViews", bb.views);
        root.set("accessors", bb.accessors);
        if (!writeFile(joinPath(out_dir, name + ".bin"), bb.bin, error))
            return false;
    }
    Json ex = Json::object(), mc2 = Json::object();
    mc2.set("format", "tgl");
    mc2.set("note", "Exported for modding. Keep node names; see doc/en/modding.md.");
    ex.set("mc2", mc2);
    root.set("extras", ex);
    return writeText(joinPath(out_dir, name + ".gltf"), root.dump(true) + "\n", error);
}

// ----------------------------------------------------------- glTF import

namespace {

struct Mat4 {
    double m[16]; // column-major
    static Mat4 identity()
    {
        Mat4 r;
        for (int i = 0; i < 16; ++i)
            r.m[i] = (i % 5 == 0) ? 1 : 0;
        return r;
    }
    Mat4 operator*(const Mat4& b) const
    {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) {
                double s = 0;
                for (int k = 0; k < 4; ++k)
                    s += m[k * 4 + rr] * b.m[c * 4 + k];
                r.m[c * 4 + rr] = s;
            }
        return r;
    }
    void point(const double* in, double* out) const
    {
        for (int r = 0; r < 3; ++r)
            out[r] = m[r] * in[0] + m[4 + r] * in[1] + m[8 + r] * in[2] + m[12 + r];
    }
    void dir(const double* in, double* out) const
    {
        for (int r = 0; r < 3; ++r)
            out[r] = m[r] * in[0] + m[4 + r] * in[1] + m[8 + r] * in[2];
    }
};

Mat4 nodeMatrix(const Json& n)
{
    Mat4 r = Mat4::identity();
    if (n["matrix"].isArray() && n["matrix"].size() == 16) {
        for (int i = 0; i < 16; ++i)
            r.m[i] = n["matrix"][i].num();
        return r;
    }
    double t[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
    for (int i = 0; i < 3; ++i) {
        t[i] = n["translation"][i].num(0);
        s[i] = n["scale"][i].num(1);
    }
    for (int i = 0; i < 4; ++i)
        q[i] = n["rotation"][i].num(i == 3 ? 1 : 0);
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double rot[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                           2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                           2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    for (int c = 0; c < 3; ++c)
        for (int rr = 0; rr < 3; ++rr)
            r.m[c * 4 + rr] = rot[c * 3 + rr] * s[c];
    r.m[12] = t[0];
    r.m[13] = t[1];
    r.m[14] = t[2];
    return r;
}

bool base64(const std::string& in, Bytes* out)
{
    static int8_t table[256];
    static bool ready = false;
    if (!ready) {
        memset(table, -1, sizeof(table));
        const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i)
            table[(unsigned char)a[i]] = int8_t(i);
        ready = true;
    }
    out->clear();
    uint32_t acc = 0;
    int bits = 0;
    for (unsigned char c : in) {
        if (c == '=' || c == '\n' || c == '\r')
            continue;
        if (table[c] < 0)
            return false;
        acc = (acc << 6) | uint32_t(table[c]);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(uint8_t(acc >> bits));
        }
    }
    return true;
}

struct Gltf {
    Json j;
    std::vector<Bytes> buffers;
    std::string dir;

    bool load(const std::string& path, std::string* error)
    {
        dir = dirName(path);
        Bytes file;
        if (!readFile(path, &file, error))
            return false;
        std::string text;
        Bytes glb_bin;
        if (file.size() >= 12 && !memcmp(file.data(), "glTF", 4)) {
            Reader r(file);
            r.pos = 12;
            while (r.left() >= 8) {
                const uint32_t len = r.u32(), type = r.u32();
                if (len > r.left())
                    break;
                if (type == 0x4E4F534A) // JSON
                    text.assign(file.begin() + r.pos, file.begin() + r.pos + len);
                else if (type == 0x004E4942) // BIN
                    glb_bin.assign(file.begin() + r.pos, file.begin() + r.pos + len);
                r.pos += len;
            }
        } else {
            text.assign(file.begin(), file.end());
        }
        if (!Json::parse(text, &j, error))
            return false;
        if (j["asset"]["version"].str().compare(0, 1, "2") != 0) {
            if (error)
                *error = "glTF: only glTF 2.0 is supported";
            return false;
        }
        for (const Json& b : j["buffers"].items()) {
            Bytes data;
            const std::string uri = b["uri"].str();
            if (uri.empty()) {
                data = glb_bin;
            } else if (uri.compare(0, 5, "data:") == 0) {
                const size_t comma = uri.find(',');
                if (comma == std::string::npos || !base64(uri.substr(comma + 1), &data)) {
                    if (error)
                        *error = "glTF: bad embedded buffer";
                    return false;
                }
            } else if (!readFile(joinPath(dir, uriDecode(uri)), &data, error)) {
                return false;
            }
            buffers.push_back(std::move(data));
        }
        return true;
    }

    static std::string uriDecode(const std::string& s)
    {
        std::string o;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '%' && i + 2 < s.size()) {
                o += char(strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
                i += 2;
            } else {
                o += s[i];
            }
        }
        return o;
    }

    bool view(int index, const uint8_t** data, size_t* size, size_t* stride) const
    {
        const Json& v = j["bufferViews"][size_t(index)];
        const size_t b = size_t(v["buffer"].integer(-1));
        if (b >= buffers.size())
            return false;
        const size_t off = size_t(v["byteOffset"].num(0)), len = size_t(v["byteLength"].num(0));
        if (off + len > buffers[b].size())
            return false;
        *data = buffers[b].data() + off;
        *size = len;
        *stride = size_t(v["byteStride"].num(0));
        return true;
    }

    // Reads an accessor as doubles (normalized integers scaled to 0..1).
    bool accessor(int index, int want_comps, std::vector<double>* out) const
    {
        const Json& a = j["accessors"][size_t(index)];
        if (!a.isObject())
            return false;
        static const std::map<std::string, int> comps = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}};
        auto ci = comps.find(a["type"].str());
        if (ci == comps.end())
            return false;
        const int nc = ci->second;
        if (want_comps && nc != want_comps)
            return false;
        const int ct = a["componentType"].integer();
        const size_t csize = (ct == 5120 || ct == 5121) ? 1 : (ct == 5122 || ct == 5123) ? 2 : 4;
        const size_t count = size_t(a["count"].num(0));
        const bool norm = a["normalized"].boolean();
        out->assign(count * nc, 0.0);
        if (!a.has("bufferView"))
            return true; // all zeros (sparse not supported)
        const uint8_t* d;
        size_t size, stride;
        if (!view(a["bufferView"].integer(), &d, &size, &stride))
            return false;
        const size_t off = size_t(a["byteOffset"].num(0));
        if (!stride)
            stride = csize * nc;
        if (count && off + (count - 1) * stride + csize * nc > size)
            return false;
        for (size_t i = 0; i < count; ++i)
            for (int c = 0; c < nc; ++c) {
                const uint8_t* p = d + off + i * stride + c * csize;
                double v = 0;
                switch (ct) {
                case 5126: { float f; memcpy(&f, p, 4); v = f; break; }
                case 5125: { uint32_t u; memcpy(&u, p, 4); v = u; break; }
                case 5123: { uint16_t u; memcpy(&u, p, 2); v = norm ? u / 65535.0 : u; break; }
                case 5122: { int16_t s; memcpy(&s, p, 2); v = norm ? std::max(s / 32767.0, -1.0) : s; break; }
                case 5121: v = norm ? p[0] / 255.0 : p[0]; break;
                case 5120: v = norm ? std::max(int8_t(p[0]) / 127.0, -1.0) : int8_t(p[0]); break;
                default: return false;
                }
                (*out)[i * nc + c] = v;
            }
        return true;
    }

    bool image(int index, Image* out, std::string* error) const
    {
        const Json& im = j["images"][size_t(index)];
        Bytes data;
        const std::string uri = im["uri"].str();
        if (im.has("bufferView")) {
            const uint8_t* d;
            size_t size, stride;
            if (!view(im["bufferView"].integer(), &d, &size, &stride))
                return false;
            data.assign(d, d + size);
        } else if (uri.compare(0, 5, "data:") == 0) {
            const size_t comma = uri.find(',');
            if (comma == std::string::npos || !base64(uri.substr(comma + 1), &data))
                return false;
        } else if (!readFile(joinPath(dir, uriDecode(uri)), &data, error)) {
            return false;
        }
        if (data.size() >= 8 && !memcmp(data.data(), "\x89PNG", 4))
            return decodePng(data, out, error);
        const std::string e = extension(uri);
        if (e == ".tga")
            return decodeTga(data, out, nullptr, error);
        if (error)
            *error = "texture " + (uri.empty() ? im["name"].str() : uri) +
                     ": only PNG (or TGA) images can be converted; export textures as PNG";
        return false;
    }
};

bool near3(const float* a, const double* b, double tol)
{
    for (int i = 0; i < 3; ++i)
        if (std::fabs(a[i] - b[i]) > tol)
            return false;
    return true;
}

} // namespace

bool importGltf(const std::string& path, const TglModel* original, GltfImport* out,
                const ModelImportOptions* options)
{
    (void)options; // F16: part mapping, fit and flat formats are not wired in yet
    *out = GltfImport();
    Gltf g;
    std::string err;
    if (!g.load(path, &err)) {
        out->errors.push_back(err);
        return false;
    }
    const Json& gnodes = g.j["nodes"];
    const size_t nn = gnodes.size();
    if (!nn) {
        out->errors.push_back("the file has no nodes");
        return false;
    }

    // parents and world matrices
    std::vector<int> parent(nn, -1);
    for (size_t i = 0; i < nn; ++i)
        for (const Json& c : gnodes[i]["children"].items()) {
            const int ci = c.integer(-1);
            if (ci >= 0 && size_t(ci) < nn)
                parent[size_t(ci)] = int(i);
        }
    std::vector<Mat4> world(nn);
    std::vector<int> state(nn, 0);
    std::function<void(size_t)> resolve = [&](size_t i) {
        if (state[i] == 2)
            return;
        if (state[i] == 1) { // cycle
            parent[i] = -1;
        }
        state[i] = 1;
        Mat4 local = nodeMatrix(gnodes[i]);
        if (parent[i] >= 0) {
            resolve(size_t(parent[i]));
            world[i] = world[size_t(parent[i])] * local;
        } else {
            world[i] = local;
        }
        state[i] = 2;
    };
    for (size_t i = 0; i < nn; ++i)
        resolve(i);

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
    for (const Json& mat : g.j["materials"].items()) {
        const int tex_index = mat["pbrMetallicRoughness"]["baseColorTexture"]["index"].integer(-1);
        const int img_index = tex_index >= 0 ? g.j["textures"][size_t(tex_index)]["source"].integer(-1) : -1;
        const Json& im = g.j["images"][size_t(img_index < 0 ? 0 : img_index)];
        // Blender appends ".001" to duplicate material names
        std::string mname = mat["name"].str();
        if (mname.size() > 4 && mname[mname.size() - 4] == '.' && isdigit((unsigned char)mname.back()))
            mname.resize(mname.size() - 4);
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
    std::vector<bool> used(nn, false);
    for (size_t i = 0; i < nn; ++i) {
        const Json& gn = gnodes[i];
        const Json& mc2 = gn["extras"]["mc2"];
        TglNode& n = made[i];
        n.id = gn["name"].str();
        if (n.id.empty())
            n.id = "node" + std::to_string(i);
        if (n.id.size() >= kNodeId)
            out->errors.push_back("node name \"" + n.id + "\" is longer than 24 characters");
        used[i] = true;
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
        for (int k = 0; k < 3; ++k)
            n.center[k] = float(gc[k]);
        n.parent = parent[i] >= 0 ? gnodes[size_t(parent[i])]["name"].str()
                                  : (mc2["parent"].isString() ? mc2["parent"].str() : "None");
        // A parent name that does not exist as a node (e.g. "None") stays as
        // stored; one renamed in the editor follows the hierarchy.
        n.shape = mc2["shape"].boolean(gn.has("mesh"));
        const uint32_t argb = mc2.has("argb") ? uint32_t(mc2["argb"].num()) : 0xFF000000u;

        if (gn.has("mesh")) {
            n.shape = true;
            const Json& mesh = g.j["meshes"][size_t(gn["mesh"].integer())];
            // linear part of the world matrix for positions relative to the centre
            Mat4 lin = world[i];
            lin.m[12] = lin.m[13] = lin.m[14] = 0;
            bool identity = true;
            for (int k = 0; k < 16; ++k)
                identity = identity && lin.m[k] == ((k % 5 == 0 && k != 15) || k == 15 ? 1.0 : 0.0);
            const bool flip = [&] {
                const double* a = lin.m;
                const double det = a[0] * (a[5] * a[10] - a[9] * a[6]) - a[4] * (a[1] * a[10] - a[9] * a[2]) +
                                   a[8] * (a[1] * a[6] - a[5] * a[2]);
                return det < 0;
            }();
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
                if (!at.has("TEXCOORD_0") || !g.accessor(at["TEXCOORD_0"].integer(), 2, &uv)) {
                    uv.assign(nv * 2, 0.0);
                    out->warnings.push_back("node " + n.id + ": no texture coordinates");
                }
                if (at.has("_MC2_VERTEX"))
                    g.accessor(at["_MC2_VERTEX"].integer(), 1, &vid);
                if (at.has("COLOR_0")) {
                    std::vector<double> c;
                    const Json& ca = g.j["accessors"][size_t(at["COLOR_0"].integer())];
                    if (g.accessor(at["COLOR_0"].integer(), ca["type"].str() == "VEC3" ? 3 : 4, &c)) {
                        const size_t ncomp = ca["type"].str() == "VEC3" ? 3 : 4;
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
                if (matidx >= 0 && size_t(matidx) < mat_to_tex.size())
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
            if (n.triangles.size() * 3 > 65535)
                out->errors.push_back("node " + n.id + " has " + std::to_string(n.triangles.size()) +
                                      " triangles; at most 21845 per part");
        }
        if (n.shape) {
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
    // relative centres
    for (size_t i = 0; i < nn; ++i) {
        TglNode& n = made[i];
        const Json& mc2 = gnodes[i]["extras"]["mc2"];
        float pc[3] = {0, 0, 0};
        int p = parent[i];
        if (p < 0) {
            for (size_t k = 0; k < nn; ++k)
                if (made[k].id == n.parent)
                    p = int(k);
        }
        if (p >= 0)
            memcpy(pc, made[size_t(p)].center, sizeof(pc));
        double rel[3];
        for (int k = 0; k < 3; ++k)
            rel[k] = double(n.center[k]) - pc[k];
        bool exact = false;
        if (mc2["relative"].isArray() && mc2["relative"].size() == 3) {
            float er[3];
            for (int k = 0; k < 3; ++k)
                er[k] = float(mc2["relative"][k].num());
            const double cc[3] = {n.center[0], n.center[1], n.center[2]};
            float ec[3] = {float(mc2["center"][size_t(0)].num()), float(mc2["center"][size_t(1)].num()), float(mc2["center"][size_t(2)].num())};
            if (near3(ec, cc, 1e-6)) {
                memcpy(n.relative, er, sizeof(er));
                exact = true;
            }
        }
        if (!exact)
            for (int k = 0; k < 3; ++k)
                n.relative[k] = float(rel[k]);
    }

    // order: the original's node order first
    std::vector<bool> taken(nn, false);
    if (original) {
        for (const TglNode& on : original->nodes) {
            size_t found = nn;
            for (size_t i = 0; i < nn && found == nn; ++i)
                if (!taken[i] && made[i].id == on.id)
                    found = i;
            for (size_t i = 0; i < nn && found == nn; ++i)
                if (!taken[i] && lower(made[i].id) == lower(on.id))
                    found = i;
            if (found == nn) {
                out->errors.push_back("node \"" + on.id + "\" of the original model is missing (the game finds "
                                      "weapons, effects and animated parts by these names)");
                continue;
            }
            taken[found] = true;
            m.nodes.push_back(made[found]);
        }
    }
    for (size_t i = 0; i < nn; ++i)
        if (!taken[i])
            m.nodes.push_back(made[i]);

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
