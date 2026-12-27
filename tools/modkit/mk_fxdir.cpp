// SPDX-License-Identifier: GPL-3.0-only
// Effects as folders (mk_fx.h): effect.txt, textures, shapes as glTF.
#include "mk_assimp.h"
#include "mk_fx.h"
#include "mk_fxtext.h"
#include "mk_gltf.h"
#include "mk_links.h"

#include "../../mclib/fxcheck.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>

namespace mc2mk {

namespace fs = std::filesystem;

static bool fail(std::string* error, const std::string& text)
{
    if (error)
        *error = text;
    return false;
}

static std::string fileSafe(const std::string& s)
{
    std::string r;
    for (unsigned char c : s)
        r += isalnum(c) || c == '_' || c == '-' ? char(c) : '_';
    return r.empty() ? "effect" : r;
}

// A name not in `used` yet (which is ignoring case): "Glow", "Glow~2"...
static std::string uniqueName(const std::string& name, std::set<std::string>* used)
{
    std::string n = name;
    for (int i = 2; !used->insert(lower(n)).second; ++i)
        n = name + "~" + std::to_string(i);
    return n;
}

static std::string plainName(const std::string& key) // "Glow~2" -> "Glow"
{
    const size_t t = key.rfind('~');
    if (t == std::string::npos || t + 1 == key.size() || key.find_first_not_of("0123456789", t + 1) != std::string::npos)
        return key;
    return key.substr(0, t);
}

static bool looksDiffer(const FxLook& a, const FxLook& b)
{
    return memcmp(a.w, b.w, sizeof(a.w)) || a.texture != b.texture || a.instance != b.instance;
}

static std::vector<FxLook*> allLooks(FxEffect* e)
{
    std::vector<FxLook*> r = {&e->look};
    for (FxPiece& p : e->pieces)
        for (FxMesh& m : p.meshes)
            r.push_back(&m.look);
    return r;
}

// ------------------------------------------------------------------- shapes

typedef std::vector<std::pair<std::string, FxLook> > Materials;

// Shapes use the game's effect coordinates as they are: y up, right-handed
// and counterclockwise, the same as glTF.
static bool writeShape(const FxEffect& e, const std::string& path, const TextureSource& textures, Materials* materials,
                       std::string* error)
{
    BinBuilder bb;
    Json root = Json::object(), asset = Json::object();
    asset.set("version", "2.0");
    asset.set("generator", "MechCommander 2 mod studio");
    root.set("asset", asset);
    Json nodes = Json::array(), meshes = Json::array(), mats = Json::array(), images = Json::array(),
         texs = Json::array(), top = Json::array();
    std::map<std::string, int> image_of;
    std::set<std::string> used;
    auto material = [&](const FxLook& l) -> size_t {
        for (size_t i = 0; i < materials->size(); ++i)
            if (!looksDiffer((*materials)[i].second, l))
                return i;
        const std::string name = uniqueName(l.textured() && !l.texture.empty() ? l.texture : "plain", &used);
        Json m = Json::object(), pbr = Json::object();
        m.set("name", name);
        pbr.set("metallicFactor", 0.0);
        pbr.set("roughnessFactor", 1.0);
        const std::string file = lower(l.texture) + ".tga";
        if (l.textured() && !image_of.count(file)) {
            Image img;
            image_of[file] = -1;
            if (textures && textures(file, &img)) {
                const Bytes png = encodePng(img);
                while (bb.bin.size() % 4)
                    bb.bin.push_back(0);
                Json view = Json::object(), im = Json::object(), tx = Json::object();
                view.set("buffer", 0);
                view.set("byteOffset", bb.bin.size());
                view.set("byteLength", png.size());
                bb.views.push(view);
                bb.bin.insert(bb.bin.end(), png.begin(), png.end());
                im.set("name", lower(l.texture));
                im.set("mimeType", "image/png");
                im.set("bufferView", bb.views.size() - 1);
                images.push(im);
                tx.set("source", images.size() - 1);
                texs.push(tx);
                image_of[file] = int(texs.size() - 1);
            }
        }
        if (l.textured() && image_of[file] >= 0) {
            Json ref = Json::object();
            ref.set("index", image_of[file]);
            pbr.set("baseColorTexture", ref);
        }
        m.set("pbrMetallicRoughness", pbr);
        if (l.blend())
            m.set("alphaMode", "BLEND");
        mats.push(m);
        materials->push_back({name, l});
        return materials->size() - 1;
    };
    for (size_t p = 0; p < e.pieces.size(); ++p) {
        const FxPiece& piece = e.pieces[p];
        Json mesh = Json::object(), prims = Json::array(), node = Json::object();
        char name[32];
        snprintf(name, sizeof(name), "piece_%03d", int(p) + 1);
        for (const FxMesh& m : piece.meshes) {
            const size_t nv = m.argb.size();
            float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
            for (size_t i = 0; i < nv; ++i)
                for (int k = 0; k < 3; ++k) {
                    lo[k] = i ? std::min(lo[k], m.pos[i * 3 + k]) : m.pos[k];
                    hi[k] = i ? std::max(hi[k], m.pos[i * 3 + k]) : m.pos[k];
                }
            Json prim = Json::object(), at = Json::object();
            Bytes rgba;
            for (uint32_t c : m.argb) {
                rgba.push_back(uint8_t(c >> 16));
                rgba.push_back(uint8_t(c >> 8));
                rgba.push_back(uint8_t(c));
                rgba.push_back(uint8_t(c >> 24));
            }
            at.set("POSITION", bb.add(m.pos.data(), m.pos.size() * 4, 5126, nv, "VEC3", 34962, lo, hi, 3));
            at.set("NORMAL", bb.add(m.normal.data(), m.normal.size() * 4, 5126, nv, "VEC3", 34962));
            at.set("TEXCOORD_0", bb.add(m.uv.data(), m.uv.size() * 4, 5126, nv, "VEC2", 34962));
            const int colour = bb.add(rgba.data(), rgba.size(), 5121, nv, "VEC4", 34962);
            Json with = bb.accessors[size_t(colour)];
            with.set("normalized", true);
            Json fixed = Json::array(); // Json arrays have no assignment
            for (size_t i = 0; i + 1 < bb.accessors.size(); ++i)
                fixed.push(bb.accessors[i]);
            fixed.push(with);
            bb.accessors = fixed;
            at.set("COLOR_0", colour);
            prim.set("attributes", at);
            prim.set("indices", bb.add(m.index.data(), m.index.size() * 2, 5123, m.index.size(), "SCALAR", 34963));
            prim.set("material", material(m.look));
            prims.push(prim);
        }
        node.set("name", name);
        if (prims.size()) {
            mesh.set("name", name);
            mesh.set("primitives", prims);
            meshes.push(mesh);
            node.set("mesh", meshes.size() - 1);
        }
        if (e.kind == FxKind::Debris) {
            Json t = Json::array(), ex = Json::object(), mc2 = Json::object();
            for (int k = 0; k < 3; ++k)
                t.push(double(piece.position[k]));
            node.set("translation", t);
            mc2.set("radius", double(piece.radius));
            ex.set("mc2", mc2);
            node.set("extras", ex);
        }
        nodes.push(node);
        top.push(nodes.size() - 1);
    }
    Json scene = Json::object(), scenes = Json::array();
    scene.set("nodes", top);
    scenes.push(scene);
    root.set("scene", 0);
    root.set("scenes", scenes);
    root.set("nodes", nodes);
    if (meshes.size())
        root.set("meshes", meshes);
    if (mats.size())
        root.set("materials", mats);
    if (images.size()) {
        root.set("images", images);
        root.set("textures", texs);
    }
    while (bb.bin.size() % 4)
        bb.bin.push_back(0);
    if (!bb.bin.empty()) {
        Json buffers = Json::array(), b = Json::object();
        b.set("byteLength", bb.bin.size());
        buffers.push(b);
        root.set("buffers", buffers);
        root.set("bufferViews", bb.views);
        root.set("accessors", bb.accessors);
    }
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
    return writeFile(path, w.data, error);
}

// How far the corners reach from the shape's origin
static float reach(const std::vector<FxMesh>& meshes)
{
    float r = 0;
    for (const FxMesh& m : meshes)
        for (size_t k = 0; k + 2 < m.pos.size(); k += 3)
            r = std::max(r, std::sqrt(m.pos[k] * m.pos[k] + m.pos[k + 1] * m.pos[k + 1] + m.pos[k + 2] * m.pos[k + 2]));
    return r;
}

// The game takes at most 1024 corners per mesh.
static void addMesh(const FxMesh& m, std::vector<FxMesh>* out)
{
    const size_t limit = 1024;
    if (m.argb.size() <= limit) {
        out->push_back(m);
        return;
    }
    FxMesh part;
    std::map<uint32_t, uint16_t> to;
    auto flush = [&] {
        if (!part.index.empty())
            out->push_back(part);
        part = FxMesh();
        part.look = m.look;
        to.clear();
    };
    flush();
    for (size_t i = 0; i + 2 < m.index.size(); i += 3) {
        if (part.argb.size() + 3 > limit)
            flush();
        for (int k = 0; k < 3; ++k) {
            const uint32_t v = m.index[i + k];
            auto it = to.find(v);
            if (it == to.end()) {
                it = to.insert({v, uint16_t(part.argb.size())}).first;
                part.pos.insert(part.pos.end(), &m.pos[v * 3], &m.pos[v * 3] + 3);
                part.normal.insert(part.normal.end(), &m.normal[v * 3], &m.normal[v * 3] + 3);
                part.uv.insert(part.uv.end(), &m.uv[v * 2], &m.uv[v * 2] + 2);
                part.argb.push_back(m.argb[v]);
            }
            part.index.push_back(it->second);
        }
    }
    flush();
}

static bool readShape(const std::string& path, const Materials& materials, FxEffect* e,
                      std::vector<ImportedTexture>* textures, std::string* error)
{
    Gltf g;
    if (!loadModelDocument(path, &g, error))
        return false;
    GltfNodes n;
    n.resolve(g);
    e->pieces.clear();
    const bool debris = e->kind == FxKind::Debris;
    const Json& nodes = g.j["nodes"];
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Json& node = nodes[i];
        if (!node.has("mesh")) {
            // an empty piece written by writeShape
            if (debris && node["extras"]["mc2"].has("radius")) {
                e->pieces.emplace_back();
                for (int k = 0; k < 3; ++k)
                    e->pieces.back().position[k] = e->pieces.back().center[k] = float(n.world[i].m[12 + k]);
                e->pieces.back().radius = float(node["extras"]["mc2"]["radius"].num());
            }
            continue;
        }
        if (debris || e->pieces.empty())
            e->pieces.emplace_back();
        FxPiece& piece = e->pieces.back();
        Mat4 world = n.world[i];
        if (debris)
            for (int k = 0; k < 3; ++k) {
                piece.position[k] = float(world.m[12 + k]);
                world.m[12 + k] = 0;
            }
        bool plain = true;
        for (int k = 0; k < 16; ++k)
            plain = plain && world.m[k] == (k % 5 == 0 ? 1 : 0);
        const double det = world.m[0] * (world.m[5] * world.m[10] - world.m[6] * world.m[9]) -
                           world.m[4] * (world.m[1] * world.m[10] - world.m[2] * world.m[9]) +
                           world.m[8] * (world.m[1] * world.m[6] - world.m[2] * world.m[5]);
        for (const Json& prim : g.j["meshes"][size_t(node["mesh"].integer())]["primitives"].items()) {
            if (prim["mode"].integer(4) != 4)
                continue;
            FxMesh m;
            std::vector<double> pos, normal, uv, colour, index;
            const Json& at = prim["attributes"];
            if (!g.accessor(at["POSITION"].integer(-1), 3, &pos))
                return fail(error, baseName(path) + ": mesh without corners");
            const size_t nv = pos.size() / 3;
            if (at.has("NORMAL") && !g.accessor(at["NORMAL"].integer(), 3, &normal))
                normal.clear();
            if (at.has("TEXCOORD_0") && !g.accessor(at["TEXCOORD_0"].integer(), 2, &uv))
                uv.clear();
            int per = 0;
            if (at.has("COLOR_0")) {
                per = g.j["accessors"][size_t(at["COLOR_0"].integer())]["type"].str() == "VEC3" ? 3 : 4;
                if (!g.accessor(at["COLOR_0"].integer(), per, &colour))
                    colour.clear();
            }
            if (prim.has("indices")) {
                if (!g.accessor(prim["indices"].integer(), 1, &index))
                    return fail(error, baseName(path) + ": bad triangle list");
            } else {
                for (size_t k = 0; k < nv; ++k)
                    index.push_back(double(k));
            }
            if (nv > 65535)
                return fail(error, baseName(path) + ": a mesh has more than 65535 corners");
            uv.resize(nv * 2, 0.0);
            const bool own_normals = normal.size() == nv * 3;
            normal.resize(nv * 3, 0.0);
            for (size_t k = 0; k < nv; ++k) {
                double p[3] = {pos[k * 3], pos[k * 3 + 1], pos[k * 3 + 2]};
                double q[3] = {normal[k * 3], normal[k * 3 + 1], normal[k * 3 + 2]};
                if (!plain) {
                    double r[3];
                    world.point(p, r);
                    memcpy(p, r, sizeof(p));
                    world.dir(q, r);
                    const double len = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
                    for (int c = 0; c < 3; ++c)
                        q[c] = len > 0 ? r[c] / len : 0;
                }
                for (int c = 0; c < 3; ++c) {
                    m.pos.push_back(float(p[c]));
                    m.normal.push_back(float(q[c]));
                }
                m.uv.push_back(float(uv[k * 2]));
                m.uv.push_back(float(uv[k * 2 + 1]));
                uint32_t c[4] = {255, 255, 255, 255};
                if (colour.size() == nv * size_t(per ? per : 1))
                    for (int j = 0; j < per; ++j)
                        c[j] = uint32_t(std::lround(std::min(std::max(colour[k * per + j], 0.0), 1.0) * 255));
                m.argb.push_back(c[3] << 24 | c[0] << 16 | c[1] << 8 | c[2]);
            }
            for (size_t k = 0; k + 2 < index.size(); k += 3) {
                for (int c = 0; c < 3; ++c) {
                    const double v = index[k + (det < 0 && c ? 3 - c : c)];
                    if (v < 0 || v >= double(nv))
                        return fail(error, baseName(path) + ": bad triangle list");
                    m.index.push_back(uint16_t(v));
                }
            }
            if (!own_normals)
                for (size_t k = 0; k + 2 < m.index.size(); k += 3) {
                    const float *a = &m.pos[m.index[k] * 3], *b = &m.pos[m.index[k + 1] * 3], *c = &m.pos[m.index[k + 2] * 3];
                    const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                    float x[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
                    const float len = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
                    for (int j = 0; j < 3; ++j)
                        for (int t = 0; t < 3; ++t)
                            m.normal[m.index[k + j] * 3 + t] = len > 0 ? x[t] / len : 0;
                }
            // how it is drawn: the material of that name in effect.txt, or a
            // new one from the file
            const Json& mat = g.j["materials"][size_t(prim["material"].integer(-1) < 0 ? 1 << 30 : prim["material"].integer())];
            const std::string name = mat["name"].str();
            bool known = false;
            for (const auto& k : materials)
                // Blender names a second one "name.001"
                if (lower(k.first) == lower(name) ||
                    (name.size() > 4 && name[name.size() - 4] == '.' && lower(k.first) == lower(name.substr(0, name.size() - 4)))) {
                    m.look = k.second;
                    known = true;
                    if (lower(k.first) == lower(name))
                        break;
                }
            if (!known) {
                std::string err;
                const std::string alpha = mat["alphaMode"].str();
                parseFxLook("texture:off blend:off filter:linear perspective:on zwrite:on ztest:on cull:on", &m.look, &err);
                if (alpha == "BLEND")
                    parseFxLook("texture:off blend:alpha filter:linear perspective:on zwrite:off ztest:on priority:2 cull:off",
                                &m.look, &err);
                const Json& ref = mat["pbrMetallicRoughness"]["baseColorTexture"];
                if (ref.isObject()) {
                    const int source = g.j["textures"][size_t(ref["index"].integer())]["source"].integer(-1);
                    ImportedTexture t;
                    if (source < 0 || !g.image(source, &t.image, error))
                        return fail(error, baseName(path) + ": the picture of material " + name + " cannot be read" +
                                               (error && !error->empty() ? ": " + *error : std::string()));
                    const Json& im = g.j["images"][size_t(source)];
                    std::string base = im["name"].str().empty() ? stem(im["uri"].str()) : stem(im["name"].str());
                    if (base.empty())
                        base = name;
                    m.look.texture = lower(fileSafe(base));
                    m.look.w[0] |= 1;
                    m.look.w[1] |= 0x3FFF;
                    t.file_name = m.look.texture + ".tga";
                    bool have = false;
                    for (const ImportedTexture& o : *textures)
                        have = have || o.file_name == t.file_name;
                    if (!have)
                        textures->push_back(t);
                }
            }
            addMesh(m, &piece.meshes);
        }
        if (debris) {
            // the game's files hold the piece's place again as the centre of
            // its bounding sphere, and the reach of its corners from there
            const float given = float(node["extras"]["mc2"]["radius"].num(-1)), need = reach(piece.meshes);
            memcpy(piece.center, piece.position, sizeof(piece.center));
            piece.radius = given >= 0 && std::fabs(given - need) <= need * 0.01f + 0.01f ? given : need;
        }
    }
    if (e->pieces.empty() && !debris)
        e->pieces.emplace_back();
    if (e->pieces.empty())
        return fail(error, baseName(path) + ": no shape in the file");
    return true;
}

// --------------------------------------------------------------- effect.txt

namespace {

struct Part {
    std::string key;
    FxEffect effect;
    std::vector<std::string> targets; // of its events, then the effect setting
};
struct Folder {
    std::string name;
    std::vector<Part> parts;
    std::vector<ImportedTexture> textures; // of new shapes
};

typedef std::function<std::string(uint32_t)> RefName;

} // namespace

static const char kHeader[] =
    "# MechCommander 2 effect, made by mc2mod / Mod Studio. The first [part] is the effect, the others are\n"
    "# what it starts. Values: 5 | 1>0 (start to end) | keys 0:1 0.5:2 end:0 (time:value, times 0 to 1) |\n"
    "# poly a b c d (a + b*t + c*t^2 + d*t^3); \"... rand 0.5>1.5\" multiplies by a random number from 0.5\n"
    "# to 1.5 for each particle. event = time part (starts a part). See doc/en/modding-tools.md.\n";

static void textOf(const FxEffect& e, const std::string& key, const RefName& ref, const std::string& shape,
                   const Materials& materials, std::string* out)
{
    std::string& s = *out;
    s += "\n[" + key + "]\n";
    s += std::string("kind = ") + fxKindName(e.kind) + "\n";
    s += "life = " + fxCurveText(e.life) + "\n";
    const std::string a = fxCurveText(e.seed_min), b = fxCurveText(e.seed_max);
    if (a != "0" || b != "1") {
        s += "part_random_min = " + a + "\n";
        s += "part_random_max = " + b + "\n";
    }
    s += "draw = " + fxLookText(e.look) + "\n";
    const std::vector<FxFieldDef>& defs = fxFields(e.kind);
    for (size_t i = 0; i < defs.size(); ++i) {
        const FxField& f = e.fields[i];
        s += std::string(defs[i].name) + " = ";
        switch (defs[i].type) {
        case 'B': s += f.i == 0 ? "no" : f.i == 1 ? "yes" : std::to_string(f.i); break;
        case 'I': s += std::to_string(int32_t(f.i)); break;
        case 'E': s += fxQuoted(ref(f.i)); break;
        case 'F': s += fxNumber(f.f[0]); break;
        case 'V': s += fxNumber(f.f[0]) + " " + fxNumber(f.f[1]) + " " + fxNumber(f.f[2]); break;
        case 'T': s += f.s; break;
        case 'G':
        case 'D':
            s += shape + "\n";
            for (size_t m = 0; m < materials.size(); ++m)
                s += "material = " + materials[m].first + " " + fxLookText(materials[m].second) +
                     (m + 1 < materials.size() ? "\n" : "");
            if (materials.empty())
                s.pop_back();
            break;
        default: s += fxFieldText(defs[i], f);
        }
        s += "\n";
    }
    for (const FxEvent& v : e.events) {
        s += "event = " + fxNumber(v.time) + " " + fxQuoted(ref(v.effect));
        if (v.flags) {
            char buf[24];
            snprintf(buf, sizeof(buf), v.flags < 16 ? " flags:%u" : " flags:0x%x", v.flags);
            s += buf;
        }
        static const float id[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        bool plain = true, moved = false;
        for (int k = 0; k < 12; ++k) {
            const bool same = !memcmp(&v.matrix[k], &id[k], 4);
            if (k % 4 == 3)
                moved = moved || !same;
            else
                plain = plain && same;
        }
        if (!plain) {
            s += " matrix:";
            for (int k = 0; k < 12; ++k)
                s += (k ? "," : "") + fxNumber(v.matrix[k]);
        } else if (moved) {
            s += " at:" + fxNumber(v.matrix[3]) + "," + fxNumber(v.matrix[7]) + "," + fxNumber(v.matrix[11]);
        }
        s += "\n";
    }
}

static bool writeFolder(const FxLibrary& lib, const std::vector<uint32_t>& members, const std::vector<std::string>& keys,
                        const RefName& ref, const std::string& dir, const TextureSource& textures, std::string* error)
{
    std::string text = kHeader;
    std::set<std::string> files, pictures;
    for (size_t i = 0; i < members.size(); ++i) {
        const FxEffect& e = lib.effects[members[i]];
        std::string shape;
        Materials materials;
        for (const FxFieldDef& d : fxFields(e.kind))
            if (d.type == 'G' || d.type == 'D') {
                shape = uniqueName(fileSafe(plainName(keys[i])), &files) + ".glb";
                if (!writeShape(e, joinPath(dir, shape), textures, &materials, error))
                    return false;
            }
        textOf(e, keys[i], ref, shape, materials, &text);
        FxEffect copy = e;
        for (FxLook* l : allLooks(&copy))
            if (l->textured() && !l->texture.empty())
                pictures.insert(lower(l->texture));
        if (const FxField* f = e.field("light_map"))
            if (!f->s.empty())
                pictures.insert(lower(f->s));
    }
    for (const std::string& p : pictures) {
        Image img;
        if (textures && textures(p + ".tga", &img) && !writeFile(joinPath(dir, p + ".png"), encodePng(img), error))
            return false;
    }
    return writeText(joinPath(dir, "effect.txt"), text, error);
}

static bool parseEvent(const std::string& value, FxEvent* v, std::string* target, std::string* error)
{
    const std::vector<std::string> w = fxWords(value);
    if (w.size() < 2 || !fxParseNumber(w[0], &v->time))
        return fail(error, "write event = time part");
    *target = w[1];
    for (size_t i = 2; i < w.size(); ++i) {
        const size_t colon = w[i].find(':');
        const std::string k = w[i].substr(0, colon), t = colon == std::string::npos ? "" : w[i].substr(colon + 1);
        if (k == "flags") {
            if (!fxParseUint(t, &v->flags))
                return fail(error, "bad number in " + w[i]);
            continue;
        }
        const std::vector<std::string> n = split(t, ',');
        if ((k != "at" || n.size() != 3) && (k != "matrix" || n.size() != 12))
            return fail(error, "\"" + w[i] + "\": write at:x,y,z or flags:number");
        for (size_t c = 0; c < n.size(); ++c)
            if (!fxParseNumber(n[c], &v->matrix[k == "at" ? c * 4 + 3 : c]))
                return fail(error, "bad number in " + w[i]);
    }
    return true;
}

static bool readFolder(const std::string& dir, Folder* out, std::string* error)
{
    std::string text;
    if (!readText(joinPath(dir, "effect.txt"), &text, error))
        return false;
    int line_no = 0;
    auto bad = [&](const std::string& why) {
        return fail(error, joinPath(dir, "effect.txt") + ", line " + std::to_string(line_no) + ": " + why);
    };
    std::set<std::string> keys;
    std::string err;
    // per part: settings in the order of the file
    struct Line {
        int no;
        std::string name, value;
    };
    std::vector<std::vector<Line> > lines;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
        text.erase(0, 3);
    for (const std::string& raw : split(text, '\n')) {
        ++line_no;
        const std::string s = trim(raw);
        if (s.empty() || s[0] == '#' || s[0] == ';')
            continue;
        if (s[0] == '[') {
            if (s.back() != ']' || trim(s.substr(1, s.size() - 2)).empty())
                return bad("write [name]");
            Part p;
            p.key = trim(s.substr(1, s.size() - 2));
            if (!keys.insert(lower(p.key)).second)
                return bad("there are two parts [" + p.key + "]; call one [" + p.key + "~2]");
            out->parts.push_back(p);
            lines.emplace_back();
            continue;
        }
        const size_t eq = s.find('=');
        if (eq == std::string::npos)
            return bad("write name = value");
        if (lines.empty())
            return bad("a setting before the first [part]");
        lines.back().push_back({line_no, lower(trim(s.substr(0, eq))), trim(s.substr(eq + 1))});
    }
    if (out->parts.empty())
        return fail(error, joinPath(dir, "effect.txt") + ": no [part]");
    for (size_t i = 0; i < out->parts.size(); ++i) {
        Part& p = out->parts[i];
        FxKind kind = FxKind::Group;
        for (const Line& l : lines[i])
            if (l.name == "kind") {
                line_no = l.no;
                if (!fxKindFromName(l.value, &kind))
                    return bad("unknown kind \"" + l.value + "\"");
            }
        FxEffect& e = p.effect;
        e = FxEffect(kind);
        e.name = plainName(p.key);
        const std::vector<FxFieldDef>& defs = fxFields(kind);
        Materials materials;
        std::string shape, effect_target;
        int shape_line = 0;
        bool radius = false;
        for (const Line& l : lines[i]) {
            line_no = l.no;
            if (l.name == "kind")
                continue;
            if (l.name == "event") {
                FxEvent v;
                std::string target;
                if (!parseEvent(l.value, &v, &target, &err))
                    return bad(err);
                e.events.push_back(v);
                p.targets.push_back(target);
                continue;
            }
            if (l.name == "life" || l.name == "part_random_min" || l.name == "part_random_max") {
                FxCurve* c = l.name == "life" ? &e.life : l.name == "part_random_min" ? &e.seed_min : &e.seed_max;
                if (!parseFxCurve(l.value, l.name == "life" ? 'C' : 'S', c, &err))
                    return bad(l.name + ": " + err);
                continue;
            }
            if (l.name == "draw") {
                if (!parseFxLook(l.value, &e.look, &err))
                    return bad(err);
                continue;
            }
            if (l.name == "material") {
                const std::vector<std::string> w = fxWords(l.value);
                FxLook k;
                if (w.empty() || !parseFxLook(trim(l.value.substr(l.value.find(w[0]) + w[0].size())), &k, &err))
                    return bad(w.empty() ? "write material = name ..." : err);
                materials.push_back({w[0], k});
                continue;
            }
            size_t d = 0;
            while (d < defs.size() && l.name != defs[d].name)
                ++d;
            if (d == defs.size())
                return bad(std::string("\"") + fxKindName(kind) + "\" has no setting " + l.name);
            FxField& f = e.fields[d];
            bool ok = true;
            switch (defs[d].type) {
            case 'B':
                if (l.value == "yes" || l.value == "no")
                    f.i = l.value == "yes";
                else
                    ok = fxParseUint(l.value, &f.i) && f.i < 256;
                break;
            case 'I': {
                float v = 0;
                ok = fxParseNumber(l.value, &v) && v == std::floor(v);
                if (ok)
                    f.i = uint32_t(int32_t(strtol(l.value.c_str(), nullptr, 10)));
                break;
            }
            case 'E': effect_target = fxWords(l.value).empty() ? "none" : fxWords(l.value)[0]; break;
            case 'F':
                ok = fxParseNumber(l.value, &f.f[0]);
                radius = true;
                break;
            case 'V': {
                const std::vector<std::string> w = fxWords(l.value);
                ok = w.size() == 3 && fxParseNumber(w[0], &f.f[0]) && fxParseNumber(w[1], &f.f[1]) &&
                     fxParseNumber(w[2], &f.f[2]);
                break;
            }
            case 'T': f.s = l.value; break;
            case 'G':
            case 'D':
                shape = l.value;
                shape_line = l.no;
                break;
            default:
                if (!fxParseField(l.value, defs[d], &f, &err))
                    return bad(l.name + ": " + err);
            }
            if (!ok)
                return bad(l.name + ": \"" + l.value + "\" is not a value of this setting");
        }
        if (e.field("effect"))
            p.targets.push_back(effect_target.empty() ? "none" : effect_target);
        const bool needs_shape = kind == FxKind::Shape || kind == FxKind::Shapes || kind == FxKind::Debris;
        if (needs_shape) {
            line_no = shape_line;
            if (shape.empty())
                return fail(error, joinPath(dir, "effect.txt") + ": [" + p.key + "] needs shape = file");
            if (!readShape(joinPath(dir, shape), materials, &e, &out->textures, &err))
                return bad(err);
            if (kind != FxKind::Debris) {
                const float need = reach(e.pieces[0].meshes);
                float& r = e.field("radius")->f[0];
                if (!radius || r < need * 0.99f)
                    r = need;
            }
        }
    }
    return true;
}

// ----------------------------------------------------------- one effect

bool exportFx(const FxLibrary& lib, int index, const std::string& dir, const TextureSource& textures, std::string* error)
{
    const FxLibrary one = fxSubtree(lib, index);
    if (one.effects.empty())
        return fail(error, "no such effect");
    std::vector<uint32_t> members;
    std::vector<std::string> keys;
    std::set<std::string> used;
    for (size_t i = 0; i < one.effects.size(); ++i) {
        members.push_back(uint32_t(i));
        keys.push_back(uniqueName(one.effects[i].name.empty() ? "part" : one.effects[i].name, &used));
    }
    return writeFolder(one, members, keys,
                       [&](uint32_t e) { return e < keys.size() ? keys[e] : std::string("none"); }, dir, textures, error);
}

// Turns names of parts into numbers. `outside` gives the number of "@Name".
static bool link(Folder* f, const std::map<std::string, uint32_t>& number,
                 const std::function<bool(const std::string&, uint32_t*)>& outside, std::string* error)
{
    for (Part& p : f->parts) {
        size_t n = 0;
        for (const std::string& t : p.targets) {
            uint32_t v = 0xFFFFFFFF;
            if (!t.empty() && t[0] == '@') {
                if (!outside(t.substr(1), &v))
                    return fail(error, f->name + ": [" + p.key + "] starts " + t + ", which is not an effect of the game");
            } else if (t != "none") {
                auto it = number.find(lower(t));
                if (it == number.end())
                    return fail(error, f->name + ": [" + p.key + "] starts \"" + t + "\", but there is no part [" + t + "]");
                v = it->second;
            }
            if (n < p.effect.events.size())
                p.effect.events[n].effect = v;
            else
                p.effect.field("effect")->i = v;
            ++n;
        }
    }
    return true;
}

// A picture file of the folder for a texture name.
static std::string pictureFile(const std::string& dir, const std::string& texture)
{
    std::error_code ec;
    for (const fs::directory_entry& f : fs::directory_iterator(fs::u8path(dir), ec)) {
        const std::string name = f.path().filename().u8string();
        if (lower(stem(name)) != lower(texture))
            continue;
        for (const std::string& x : importImageExtensions())
            if (extension(name) == x)
                return joinPath(dir, name);
    }
    return std::string();
}

bool importFx(const std::string& dir, const FxLibrary* game, const TextureSource& textures, bool replace_textures,
              FxImport* out, std::string* error)
{
    Folder f;
    f.name = baseName(dir);
    if (!readFolder(dir, &f, error))
        return false;
    std::map<std::string, uint32_t> number;
    for (size_t i = 0; i < f.parts.size(); ++i)
        number[lower(f.parts[i].key)] = uint32_t(i);
    std::vector<FxEffect> added;
    std::map<std::string, uint32_t> outside_at;
    auto outside = [&](const std::string& name, uint32_t* v) {
        auto it = outside_at.find(lower(name));
        if (it == outside_at.end()) {
            const int at = game ? game->find(name) : -1;
            if (at < 0)
                return false;
            const uint32_t base = uint32_t(f.parts.size() + added.size());
            FxLibrary sub = fxSubtree(*game, at);
            std::map<uint32_t, uint32_t> to;
            for (uint32_t i = 0; i < sub.effects.size(); ++i)
                to[i] = base + i;
            for (FxEffect& e : sub.effects) {
                fxRenumber(&e, to);
                added.push_back(e);
            }
            it = outside_at.insert({lower(name), base}).first;
        }
        *v = it->second;
        return true;
    };
    if (!link(&f, number, outside, error))
        return false;
    out->lib.effects.clear();
    for (const Part& p : f.parts)
        out->lib.effects.push_back(p.effect);
    out->lib.effects.insert(out->lib.effects.end(), added.begin(), added.end());
    std::string loop;
    if (fxHasCycle(out->lib, &loop))
        return fail(error, f.name + ": \"" + loop + "\" starts itself");
    // parts nothing starts are left out
    const FxLibrary used = fxSubtree(out->lib, 0);
    if (used.effects.size() < out->lib.effects.size()) {
        for (size_t i = 1; i < f.parts.size(); ++i)
            if (out->lib.parents()[i] < 0)
                out->notes.push_back("[" + f.parts[i].key + "] is not started by any event and is left out");
    }
    out->lib = used;

    // pictures
    std::map<std::string, std::string> renamed; // lower name -> new name
    std::set<std::string> done;
    const std::string effect = lower(fileSafe(out->lib.effects[0].name));
    for (FxEffect& e : out->lib.effects) {
        std::vector<std::string*> names;
        for (FxLook* l : allLooks(&e))
            if (l->textured() && !l->texture.empty())
                names.push_back(&l->texture);
        if (FxField* m = e.field("light_map"))
            if (!m->s.empty())
                names.push_back(&m->s);
        for (std::string* n : names) {
            const std::string key = lower(*n);
            if (done.insert(key).second) {
                Image own, orig;
                bool have = false;
                const std::string file = pictureFile(dir, key);
                if (!file.empty()) {
                    Bytes data;
                    std::string err;
                    if (!readFile(file, &data, &err) || !decodeImage(file, data, &own, &err))
                        return fail(error, file + ": " + err);
                    have = true;
                }
                for (const ImportedTexture& t : f.textures)
                    if (!have && t.file_name == key + ".tga") {
                        own = t.image;
                        have = true;
                    }
                const bool known = textures && textures(key + ".tga", &orig);
                if (!have) {
                    if (!known && textures)
                        return fail(error, f.name + ": no picture " + key + ".png in the folder, and the game has none");
                    continue;
                }
                if (known && own.w == orig.w && own.h == orig.h && own.rgba == orig.rgba)
                    continue;
                std::string to = key;
                if (known && !replace_textures) {
                    to = key + "_" + effect;
                    renamed[key] = to;
                    out->notes.push_back(key + " changed: used as " + to + " so other effects keep theirs");
                }
                ImportedTexture t;
                t.file_name = to + ".tga";
                t.image = fitForGame("data/tgl/128/" + t.file_name, own, known ? &orig : nullptr, &out->notes);
                out->textures.push_back(t);
            }
            auto it = renamed.find(key);
            if (it != renamed.end())
                *n = it->second;
        }
    }
    return true;
}

// ----------------------------------------------------------- whole library

bool unpackFx(const FxLibrary& lib, const std::string& dir, const std::set<std::string>& named,
              const TextureSource& textures, std::string* error)
{
    const size_t n = lib.effects.size();
    const std::vector<int> parent = lib.parents();
    std::vector<bool> top(n), above(n);
    for (size_t i = 0; i < n; ++i)
        if (parent[i] < 0)
            top[i] = true;
    for (const std::string& name : named) {
        const int i = lib.find(name);
        if (i < 0)
            continue;
        top[size_t(i)] = true;
        for (int p = parent[size_t(i)], guard = 0; p >= 0 && guard < 1000; p = parent[size_t(p)], ++guard)
            above[size_t(p)] = true;
    }
    for (size_t i = 0; i < n; ++i)
        if (parent[i] >= 0 && above[size_t(parent[i])])
            top[i] = true;
    std::vector<int> folder(n, -1);
    std::vector<uint32_t> tops;
    for (size_t i = 0; i < n; ++i) {
        size_t t = i;
        for (int guard = 0; !top[t] && guard < 1000; ++guard)
            t = size_t(parent[t]);
        folder[i] = int(t);
        if (t == i)
            tops.push_back(uint32_t(i));
    }
    std::set<std::string> used;
    std::map<int, std::string> folder_name;
    for (uint32_t t : tops)
        folder_name[int(t)] = uniqueName(lib.effects[t].name.empty() ? "effect" : lib.effects[t].name, &used);
    std::vector<std::string> key(n);
    for (uint32_t t : tops) {
        std::vector<uint32_t> members = {t};
        std::vector<std::string> keys;
        std::set<std::string> names;
        for (size_t i = 0; i < n; ++i)
            if (folder[i] == int(t) && i != t)
                members.push_back(uint32_t(i));
        for (uint32_t m : members)
            keys.push_back(key[m] = uniqueName(lib.effects[m].name.empty() ? "part" : lib.effects[m].name, &names));
        auto ref = [&](uint32_t e) {
            if (e >= n)
                return std::string("none");
            return folder[e] == int(t) ? key[e] : "@" + folder_name[folder[e]];
        };
        // an effect started from another folder must be the first of its own
        for (uint32_t m : members)
            for (uint32_t c : lib.effects[m].children())
                if (c < n && folder[c] != int(t) && !top[c])
                    return fail(error, "effect " + lib.effects[c].name + " is started from two places");
        if (!writeFolder(lib, members, keys, ref, joinPath(dir, folder_name[int(t)]), textures, error))
            return false;
    }
    std::string list = "# The order of the effects in mc2.fx: folder/part. New folders are added at the end.\n";
    for (size_t i = 0; i < n; ++i)
        list += folder_name[folder[i]] + "/" + key[i] + "\n";
    return writeText(joinPath(dir, "library.txt"), list, error);
}

bool packFx(const std::string& dir, FxLibrary* out, std::string* error)
{
    std::string list;
    if (!readText(joinPath(dir, "library.txt"), &list, error))
        return false;
    std::map<std::string, Folder> folders;
    std::error_code ec;
    std::vector<std::string> names;
    for (const fs::directory_entry& f : fs::directory_iterator(fs::u8path(dir), ec))
        if (f.is_directory(ec) && fs::exists(f.path() / "effect.txt", ec))
            names.push_back(f.path().filename().u8string());
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        Folder& f = folders[lower(n)];
        f.name = n;
        if (!readFolder(joinPath(dir, n), &f, error))
            return false;
    }
    std::map<std::string, std::map<std::string, uint32_t> > number;
    std::vector<std::pair<Folder*, size_t> > order;
    auto place = [&](Folder* f, size_t part) {
        if (number[lower(f->name)].insert({lower(f->parts[part].key), uint32_t(order.size())}).second)
            order.push_back({f, part});
    };
    for (const std::string& raw : split(list, '\n')) {
        const std::string s = trim(raw);
        const size_t slash = s.find('/');
        if (s.empty() || s[0] == '#')
            continue;
        auto it = folders.find(lower(s.substr(0, slash)));
        if (slash == std::string::npos || it == folders.end())
            return fail(error, "library.txt names " + s + ", but there is no such folder");
        size_t p = 0;
        while (p < it->second.parts.size() && lower(it->second.parts[p].key) != lower(s.substr(slash + 1)))
            ++p;
        if (p == it->second.parts.size())
            return fail(error, "library.txt names " + s + ", but the folder has no such part");
        place(&it->second, p);
    }
    for (const std::string& n : names)
        for (size_t p = 0; p < folders[lower(n)].parts.size(); ++p)
            place(&folders[lower(n)], p);
    for (auto& f : folders)
        if (!link(&f.second, number[f.first],
                  [&](const std::string& name, uint32_t* v) {
                      auto it = folders.find(lower(name));
                      if (it == folders.end())
                          return false;
                      *v = number[it->first][lower(it->second.parts[0].key)];
                      return true;
                  },
                  error))
            return false;
    out->effects.clear();
    for (const auto& o : order)
        out->effects.push_back(o.first->parts[o.second].effect);
    std::string loop;
    if (fxHasCycle(*out, &loop))
        return fail(error, "\"" + loop + "\" starts itself");
    return true;
}

// ----------------------------------------------------------- curves as CSV

namespace {

struct CurveRef {
    std::string part, setting, over;
    FxCurve* curve;
};

std::vector<CurveRef> curvesOf(const std::vector<std::string>& keys, const std::vector<FxEffect*>& effects)
{
    std::vector<CurveRef> r;
    for (size_t i = 0; i < effects.size(); ++i) {
        FxEffect& e = *effects[i];
        r.push_back({keys[i], "life", "life", &e.life});
        const std::vector<FxFieldDef>& defs = fxFields(e.kind);
        for (size_t d = 0; d < defs.size(); ++d) {
            if (!isalpha((unsigned char)defs[d].type) || !strchr("CLSX", defs[d].type))
                continue;
            r.push_back({keys[i], defs[d].name, "life", &e.fields[d].age});
            if (defs[d].seed && e.fields[d].seeded)
                r.push_back({keys[i], defs[d].name, "random", &e.fields[d].seed});
        }
    }
    return r;
}

struct Row {
    std::string time, value, slope;
    bool operator==(const Row& o) const { return time == o.time && value == o.value && slope == o.slope; }
};

std::vector<Row> rowsOf(const FxCurve& c)
{
    std::vector<Row> r;
    if (c.type == 'C' || (c.type == 'L' && c.v[1] == 0) || (c.type == 'S' && !c.v[1] && !c.v[2] && !c.v[3])) {
        r.push_back({"0", fxNumber(c.v[0]), ""});
    } else if (c.type == 'L' || (c.type == 'S' && !c.v[2] && !c.v[3])) {
        r.push_back({"0", fxNumber(c.v[0]), ""});
        r.push_back({"1", fxNumber(c.v[0] + c.v[1]), ""});
    } else if (c.type == 'S') { // four points give the cubic back
        for (int i = 0; i < 4; ++i)
            r.push_back({fxNumber(float(i) / 3), fxNumber(c.at(float(i) / 3)), ""});
    } else {
        const size_t n = c.v.size() / 3;
        for (size_t i = 0; i < n; ++i) {
            const float t = c.v[i * 3], s = c.v[i * 3 + 1], v = c.v[i * 3 + 2];
            Row row = {fxNumber(t), fxNumber(v), ""};
            if (i + 1 < n) {
                const float t1 = c.v[i * 3 + 3], v1 = c.v[i * 3 + 5];
                if (std::fabs(v + s * (t1 - t) - v1) > 1e-4f * std::max(1.0f, std::fabs(v1)))
                    row.slope = fxNumber(s); // a step: not straight to the next point
            }
            r.push_back(row);
            if (i + 1 == n && s != 0 && t < 1)
                r.push_back({"1", fxNumber(v + s * (1 - t)), ""});
        }
    }
    return r;
}

bool curveFrom(const std::vector<Row>& rows, char type, FxCurve* out, std::string* error)
{
    if (rows.size() == 1)
        return parseFxCurve(rows[0].value, type, out, error);
    std::vector<float> t(rows.size()), v(rows.size());
    for (size_t i = 0; i < rows.size(); ++i)
        if (!fxParseNumber(rows[i].time, &t[i]) || !fxParseNumber(rows[i].value, &v[i]))
            return fail(error, "bad number");
    if (type == 'S' && rows.size() == 4) {
        // Lagrange polynomial through the four points
        double p[4] = {0, 0, 0, 0};
        for (int i = 0; i < 4; ++i) {
            double q[4] = {1, 0, 0, 0}, den = 1;
            for (int k = 0; k < 4; ++k) {
                if (k == i)
                    continue;
                for (int c = 3; c > 0; --c)
                    q[c] = q[c - 1] - q[c] * t[k];
                q[0] = -q[0] * t[k];
                den *= double(t[i]) - t[k];
            }
            if (den == 0)
                return fail(error, "two points at one time");
            for (int c = 0; c < 4; ++c)
                p[c] += q[c] * v[i] / den;
        }
        out->type = 'S';
        out->v = {float(p[0]), float(p[1]), float(p[2]), float(p[3])};
        return true;
    }
    std::string s = "keys";
    for (size_t i = 0; i < rows.size(); ++i) {
        const bool end = i && i + 1 == rows.size() && t[i] == 1 && trim(rows[i].slope).empty();
        s += " " + (end ? "end" : rows[i].time) + ":" + rows[i].value;
        if (!trim(rows[i].slope).empty())
            s += "/" + trim(rows[i].slope);
    }
    return parseFxCurve(s, type, out, error);
}

std::string csvOf(const std::vector<CurveRef>& refs)
{
    std::string s = "part,setting,over,time,value,slope\n";
    for (const CurveRef& r : refs)
        for (const Row& w : rowsOf(*r.curve))
            s += r.part + "," + r.setting + "," + r.over + "," + w.time + "," + w.value + "," + w.slope + "\n";
    return s;
}

bool applyCsv(const std::string& csv, const std::vector<CurveRef>& refs, std::vector<std::string>* changed,
              std::string* error)
{
    std::map<std::string, std::vector<Row> > rows;
    std::map<std::string, int> line_of;
    std::string text = csv;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
        text.erase(0, 3);
    char sep = ',';
    int no = 0;
    for (const std::string& raw : split(text, '\n')) {
        ++no;
        std::string s = trim(raw);
        if (s.empty())
            continue;
        if (no == 1 && s.find("part") != std::string::npos) {
            sep = s.find(';') != std::string::npos ? ';' : s.find('\t') != std::string::npos ? '\t' : ',';
            continue;
        }
        std::vector<std::string> c = split(s, sep);
        c.resize(6);
        for (std::string& x : c) {
            x = trim(x);
            if (x.size() >= 2 && x[0] == '"' && x.back() == '"')
                x = x.substr(1, x.size() - 2);
            if (sep != ',')
                std::replace(x.begin(), x.end(), ',', '.'); // decimal commas
        }
        const std::string key = lower(c[0]) + "/" + lower(c[1]) + "/" + lower(c[2]);
        float a, b;
        if (!fxParseNumber(c[3], &a) || !fxParseNumber(c[4], &b) || (!c[5].empty() && !fxParseNumber(c[5], &b)))
            return fail(error, "line " + std::to_string(no) + ": bad number");
        rows[key].push_back({c[3], c[4], c[5]});
        line_of.insert({key, no});
    }
    for (const CurveRef& r : refs) {
        auto it = rows.find(lower(r.part) + "/" + r.setting + "/" + r.over);
        if (it == rows.end())
            continue;
        const std::vector<Row> before = rowsOf(*r.curve);
        bool same = before.size() == it->second.size();
        for (size_t i = 0; same && i < before.size(); ++i) {
            float a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
            const Row &x = before[i], &y = it->second[i];
            fxParseNumber(x.time, &a[0]), fxParseNumber(y.time, &b[0]);
            fxParseNumber(x.value, &a[1]), fxParseNumber(y.value, &b[1]);
            fxParseNumber(x.slope, &a[2]), fxParseNumber(y.slope, &b[2]);
            same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && x.slope.empty() == y.slope.empty();
        }
        if (!same) {
            FxCurve c;
            std::string err;
            if (!curveFrom(it->second, r.curve->type, &c, &err))
                return fail(error, "line " + std::to_string(line_of[it->first]) + ", " + r.part + " " + r.setting + ": " + err);
            *r.curve = c;
            if (changed)
                changed->push_back(r.part + " " + r.setting + (r.over == "life" ? "" : " (random)"));
        }
        rows.erase(it);
    }
    if (!rows.empty())
        return fail(error, "line " + std::to_string(line_of[rows.begin()->first]) + ": there is no " + rows.begin()->first);
    return true;
}

std::vector<CurveRef> libraryCurves(FxLibrary* lib)
{
    std::vector<std::string> keys;
    std::vector<FxEffect*> list;
    std::set<std::string> used;
    for (FxEffect& e : lib->effects) {
        keys.push_back(uniqueName(e.name, &used));
        list.push_back(&e);
    }
    return curvesOf(keys, list);
}

} // namespace

std::string fxCurvesCsv(const FxLibrary& lib)
{
    FxLibrary copy = lib;
    return csvOf(libraryCurves(&copy));
}

bool applyFxCurvesCsv(const std::string& csv, FxLibrary* lib, std::vector<std::string>* changed, std::string* error)
{
    return applyCsv(csv, libraryCurves(lib), changed, error);
}

static std::vector<CurveRef> folderCurves(Folder* f)
{
    std::vector<std::string> keys;
    std::vector<FxEffect*> list;
    for (Part& p : f->parts) {
        keys.push_back(p.key);
        list.push_back(&p.effect);
    }
    return curvesOf(keys, list);
}

bool exportFxCurves(const std::string& dir, const std::string& csv_path, std::string* error)
{
    Folder f;
    return readFolder(dir, &f, error) && writeText(csv_path, csvOf(folderCurves(&f)), error);
}

bool importFxCurves(const std::string& csv_path, const std::string& dir, std::vector<std::string>* changed,
                    std::string* error)
{
    Folder f, before;
    std::string csv, text;
    std::vector<std::string> names;
    if (!readText(csv_path, &csv, error) || !readFolder(dir, &f, error) || !readFolder(dir, &before, error) ||
        !applyCsv(csv, folderCurves(&f), &names, error) || !readText(joinPath(dir, "effect.txt"), &text, error))
        return false;
    // only the changed lines of effect.txt are rewritten
    std::string out, part;
    std::set<std::string> have;
    size_t at = 0;
    auto flush = [&] {
        // changed settings the text did not name
        for (; at < f.parts.size() && lower(f.parts[at].key) == part; ++at) {
            const std::vector<FxFieldDef>& defs = fxFields(f.parts[at].effect.kind);
            for (size_t d = 0; d < defs.size(); ++d)
                if (strchr("CLSX", defs[d].type) && !have.count(defs[d].name) &&
                    fxFieldText(defs[d], f.parts[at].effect.fields[d]) != fxFieldText(defs[d], before.parts[at].effect.fields[d]))
                    out += std::string(defs[d].name) + " = " + fxFieldText(defs[d], f.parts[at].effect.fields[d]) + "\n";
        }
        have.clear();
    };
    std::vector<std::string> lines = split(text, '\n');
    if (!lines.empty() && lines.back().empty())
        lines.pop_back();
    for (const std::string& raw : lines) {
        const std::string s = trim(raw);
        std::string line = raw;
        if (!s.empty() && s[0] == '[') {
            flush();
            part = lower(trim(s.substr(1, s.size() - 2)));
        } else if (at < f.parts.size() && s.find('=') != std::string::npos && s[0] != '#' && s[0] != ';') {
            const std::string name = lower(trim(s.substr(0, s.find('='))));
            have.insert(name);
            const FxEffect &e = f.parts[at].effect, &b = before.parts[at].effect;
            if (name == "life" && fxCurveText(e.life) != fxCurveText(b.life))
                line = "life = " + fxCurveText(e.life);
            const std::vector<FxFieldDef>& defs = fxFields(e.kind);
            for (size_t d = 0; d < defs.size(); ++d)
                if (name == defs[d].name && strchr("CLSX", defs[d].type) &&
                    fxFieldText(defs[d], e.fields[d]) != fxFieldText(defs[d], b.fields[d]))
                    line = name + " = " + fxFieldText(defs[d], e.fields[d]);
        }
        out += line + "\n";
    }
    flush();
    if (changed)
        *changed = names;
    return names.empty() || writeText(joinPath(dir, "effect.txt"), out, error);
}

// ------------------------------------------------------- picture sequences

bool fxFromSequence(const std::vector<std::string>& pictures, const FxSequenceOptions& o, FxImport* out,
                    std::string* error)
{
    std::vector<Image> frames;
    std::string err;
    const bool sheet = o.columns > 0 || o.rows > 0;
    if (sheet && pictures.size() != 1)
        return fail(error, "a sheet is one picture");
    if (trim(o.name).empty() || o.name.find_first_of("[]=~@\"/\\") != std::string::npos || o.name.size() > 40)
        return fail(error, "the effect needs a name of up to 40 letters, digits, _ or -");
    if (pictures.size() > 256)
        return fail(error, "at most 256 pictures fit in one effect; leave out every second one");
    for (const std::string& p : pictures) {
        Bytes data;
        Image img;
        if (!readFile(p, &data, &err) || !decodeImage(p, data, &img, &err))
            return fail(error, p + ": " + err);
        if (!frames.empty() && (img.w != frames[0].w || img.h != frames[0].h))
            return fail(error, baseName(p) + " is not the same size as the first picture");
        frames.push_back(img);
    }
    if (frames.empty())
        return fail(error, "no pictures");
    if (sheet) {
        const Image s = frames[0];
        if (o.columns < 1 || o.rows < 1 || s.w < o.columns || s.h < o.rows || s.w % o.columns || s.h % o.rows)
            return fail(error, "the sheet's size does not divide into " + std::to_string(o.columns) + " x " +
                                   std::to_string(o.rows) + " pictures");
        const int w = s.w / o.columns, h = s.h / o.rows, all = o.columns * o.rows;
        if (all > 256)
            return fail(error, "at most 256 pictures fit in one effect");
        if (o.frames < 0 || o.frames > all)
            return fail(error, "the sheet has only " + std::to_string(all) + " pictures");
        frames.clear();
        for (int i = 0; i < (o.frames ? o.frames : all); ++i) {
            Image f;
            f.w = w;
            f.h = h;
            f.rgba.resize(size_t(w) * h * 4);
            for (int y = 0; y < h; ++y)
                memcpy(&f.rgba[size_t(y) * w * 4],
                       &s.rgba[(size_t(i / o.columns * h + y) * s.w + size_t(i % o.columns) * w) * 4], size_t(w) * 4);
            frames.push_back(f);
        }
    }
    const int n = int(frames.size());
    if (o.seconds < 0 || o.fps <= 0 || o.height <= 0)
        return fail(error, "time, frame rate and height must be above 0");
    // a grid whose cells are powers of two
    int cols = 1;
    while (cols * cols < n)
        cols *= 2;
    int rows = 1;
    while (rows * cols < n)
        rows *= 2;
    auto pow2 = [](int v) {
        int p = 1;
        while (p * 3 / 2 < v)
            p *= 2;
        return p;
    };
    const float aspect = float(frames[0].w) / float(frames[0].h);
    int cw = pow2(frames[0].w), ch = pow2(frames[0].h);
    while (cw > 4 && cw * cols > o.max_size)
        cw /= 2;
    while (ch > 4 && ch * rows > o.max_size)
        ch /= 2;
    Image grid;
    grid.w = cw * cols;
    grid.h = ch * rows;
    grid.rgba.assign(size_t(grid.w) * grid.h * 4, 0);
    bool opaque = true;
    for (int i = 0; i < n; ++i) {
        opaque = opaque && !frames[size_t(i)].hasAlpha();
        const Image f = resized(frames[size_t(i)], cw, ch);
        // the game draws a card's picture mirrored (effects have x to the left)
        for (int y = 0; y < ch; ++y)
            for (int x = 0; x < cw; ++x)
                memcpy(&grid.rgba[(size_t(i / cols * ch + y) * grid.w + size_t(i % cols) * cw + x) * 4],
                       &f.rgba[(size_t(y) * cw + size_t(cw - 1 - x)) * 4], 4);
    }
    if (cw != frames[0].w || ch != frames[0].h)
        out->notes.push_back("pictures scaled from " + std::to_string(frames[0].w) + " x " + std::to_string(frames[0].h) +
                             " to " + std::to_string(cw) + " x " + std::to_string(ch) + " to fit the texture");
    if (opaque && !o.additive)
        out->notes.push_back("the pictures have no transparency: they will show as solid squares (use --additive for "
                             "flames on black)");
    ImportedTexture t;
    const std::string safe = lower(fileSafe(o.name));
    t.file_name = "fx_" + safe + ".tga"; // names in fx get mip levels
    t.image = grid;
    out->textures = {t};

    const float seconds = o.seconds > 0 ? o.seconds : float(n) / o.fps;
    FxEffect root(FxKind::Group), card(FxKind::Card);
    root.name = o.name;
    root.life = constantCurve1('C', seconds);
    parseFxLook("", &root.look, &err);
    FxEvent ev;
    ev.effect = 1;
    ev.matrix[7] = o.up;
    root.events.push_back(ev);
    card.name = "Frames";
    card.life = constantCurve1('C', seconds);
    parseFxLook("texture:fx_" + safe + " blend:" + (o.additive ? "add" : "alpha") +
                    " filter:linear fog:0 clamp:on perspective:on zwrite:off ztest:on priority:9 cull:off light:0",
                &card.look, &err);
    auto set = [&](const char* name, const std::string& text) {
        const std::vector<FxFieldDef>& defs = fxFields(card.kind);
        for (size_t i = 0; i < defs.size(); ++i)
            if (!strcmp(defs[i].name, name))
                fxParseField(text, defs[i], &card.fields[i], &err);
    };
    set("half_height", fxNumber(o.height / 2));
    set("aspect", fxNumber(aspect));
    // the game cuts off the fraction; the last picture stays to the end
    set("frame", n > 1 ? "0>" + fxNumber(float(n) - 0.01f) : "0");
    set("frame_width", fxNumber(1.0f / cols));
    set("frame_height", fxNumber(1.0f / rows));
    card.field("animated")->i = 1;
    card.field("face_camera_x")->i = 1;
    card.field("face_camera_y")->i = 1;
    out->lib.effects = {root, card};
    return true;
}

// ----------------------------------------------------------- mod files

std::vector<std::string> checkFxFiles(const std::string& content_dir)
{
    std::vector<std::string> r;
    std::error_code ec;
    std::map<std::string, std::string> file_of;
    const fs::path dir = fs::u8path(joinPath(content_dir, "data/effects"));
    std::vector<std::string> names;
    for (const fs::directory_entry& f : fs::directory_iterator(dir, ec))
        names.push_back(f.path().filename().u8string());
    std::sort(names.begin(), names.end());
    for (const std::string& n : names) {
        const std::string game_path = "data/effects/" + n;
        Bytes data;
        std::string err;
        if (extension(n) == ".fit" && lower(n).compare(0, 7, "weapon_") == 0) {
            std::string text;
            FxWeapon w;
            if (!readText(joinPath(dir.u8string(), n), &text, &err) || !applyFxWeapon(text, &w, &err))
                r.push_back(game_path + ": " + err);
            continue;
        }
        if (extension(n) != ".fx")
            continue;
        FxLibrary lib;
        if (!readFile(joinPath(dir.u8string(), n), &data, &err) || !readFx(data, &lib, &err)) {
            r.push_back(game_path + ": " + err);
            continue;
        }
        std::string why;
        if (!fxLibraryOk(data.data(), data.size(), &why)) { // the same check as the game
            r.push_back(game_path + ": " + why);
            continue;
        }
        if (lower(n) == "mc2.fx")
            continue;
        auto it = file_of.insert({lower(lib.effects[0].name), game_path});
        if (!it.second)
            r.push_back(game_path + ": the same effect (" + lib.effects[0].name + ") as " + it.first->second);
    }
    return r;
}

} // namespace mc2mk
