// SPDX-License-Identifier: GPL-3.0-only
// Mod kit (tools/modkit): file format conversion behind the mod studio and
// mc2mod (F1-F4). Uses generated data only; CI has no game files.

#include "mc2test.h"

#include "mk_anim.h"
#include "mk_assimp.h"
#include "mk_audio.h"
#include "mk_font.h"
#include "mk_fst.h"
#include "mk_fx.h"
#include "mk_fxsim.h"
#include "mk_fxtext.h"
#include "mk_image.h"
#include "mk_json.h"
#include "mk_links.h"
#include "mk_model.h"
#include "mk_pak.h"
#include "mk_parts.h"
#include "mk_project.h"
#include "mk_shader.h"

#include "../../mclib/fxcheck.h"

#include <cmath>
#include <cstring>
#include <filesystem>

using namespace mc2mk;
namespace fs = std::filesystem;

static std::string tempDir(const char* name)
{
    const fs::path p = fs::temp_directory_path() / (std::string("mc2_modkit_") + name);
    std::error_code ec;
    fs::remove_all(p, ec);
    fs::create_directories(p, ec);
    return p.string();
}

static Image pattern(int w, int h, bool alpha)
{
    Image img;
    img.w = w;
    img.h = h;
    img.rgba.resize(size_t(w) * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &img.rgba[(size_t(y) * w + x) * 4];
            p[0] = uint8_t(x * 7 + y);
            p[1] = uint8_t(y * 5);
            p[2] = uint8_t((x / 4) * 40); // runs for RLE
            p[3] = alpha ? uint8_t(x * 16) : 255;
        }
    return img;
}

// ------------------------------------------------------------------ images

TEST(tga_round_trip_keeps_pixels_and_bytes)
{
    for (int bpp : {24, 32})
        for (uint8_t origin : {uint8_t(0), uint8_t(0x20)})
            for (uint8_t type : {uint8_t(2), uint8_t(10)}) {
                TgaInfo like;
                like.type = type;
                like.bpp = uint8_t(bpp);
                like.desc = uint8_t(origin | (bpp == 32 ? 8 : 0));
                like.id = {'i', 'd'};
                like.trailer = {1, 2, 3};
                like.valid = true;
                const Image src = pattern(16, 8, bpp == 32);
                const Bytes file = encodeTga(src, &like);
                Image back;
                TgaInfo info;
                std::string err;
                CHECK(decodeTga(file, &back, &info, &err));
                CHECK_EQ(back.w, 16);
                CHECK(back.rgba == src.rgba);
                CHECK_EQ(int(info.type), int(type));
                CHECK(info.trailer == like.trailer);
                // unchanged image -> same file
                CHECK(encodeTga(back, &info) == file);
            }
}

TEST(tga_grey_and_alpha_upgrade)
{
    TgaInfo grey;
    grey.type = 3;
    grey.bpp = 8;
    grey.desc = 0;
    grey.valid = true;
    Image g = pattern(8, 8, false);
    for (size_t i = 0; i < g.rgba.size(); i += 4)
        g.rgba[i + 1] = g.rgba[i + 2] = g.rgba[i];
    Image back;
    CHECK(decodeTga(encodeTga(g, &grey), &back, nullptr, nullptr));
    CHECK(back.rgba == g.rgba);
    // a 24-bit original replaced by an image with transparency becomes 32-bit
    TgaInfo rgb;
    rgb.type = 2;
    rgb.bpp = 24;
    rgb.desc = 0;
    rgb.valid = true;
    TgaInfo info;
    CHECK(decodeTga(encodeTga(pattern(8, 8, true), &rgb), &back, &info, nullptr));
    CHECK_EQ(int(info.bpp), 32);
    CHECK(back.hasAlpha());
}

TEST(tga_rejects_damaged_files)
{
    Bytes file = encodeTga(pattern(8, 8, true));
    file.resize(file.size() / 2);
    Image back;
    std::string err;
    CHECK(!decodeTga(file, &back, nullptr, &err));
    CHECK(!err.empty());
    CHECK(!decodeTga(Bytes(10, 0), &back, nullptr, &err));
}

TEST(txm_png_bmp_round_trip)
{
    const Image tile = pattern(64, 64, true);
    Image back;
    CHECK(decodeTxm(encodeTxm(tile), &back, nullptr));
    CHECK(back.rgba == tile.rgba);
    Bytes png = encodePng(tile);
    CHECK(!png.empty());
    CHECK(decodePng(png, &back, nullptr));
    CHECK(back.rgba == tile.rgba);
    CHECK(decodeBmp(encodeBmp(tile), &back, nullptr));
    CHECK(back.rgba == tile.rgba);
    std::string err;
    Bytes out;
    CHECK(!encodeImage("x.txm", pattern(32, 16, false), nullptr, &out, &err));
}

TEST(replacement_checks)
{
    std::vector<std::string> warn;
    CHECK(checkReplacement("data/a.tga", pattern(64, 64, false), pattern(128, 128, false), &warn).empty());
    CHECK(!warn.empty());
    CHECK_EQ(checkReplacement("data/a.tga", pattern(64, 64, false), pattern(100, 64, false), nullptr).size(), size_t(1));
    // non power-of-two originals (interface art) may stay so
    CHECK(checkReplacement("data/a.tga", pattern(100, 60, false), pattern(90, 60, false), nullptr).empty());
    CHECK(!checkReplacement("data/t.txm", pattern(64, 64, false), pattern(32, 32, false), nullptr).empty());
}

// --------------------------------------------------------------- archives

TEST(fst_and_game_files)
{
    const std::string dir = tempDir("fst");
    std::vector<std::pair<std::string, Bytes> > files = {{"data/a.txt", Bytes{'a'}},
                                                         {"Data/Art/B.TGA", Bytes(1000, 7)},
                                                         {"data/empty.txt", Bytes()}};
    CHECK(FstArchive::write(dir + "/test.fst", files));
    FstArchive a;
    CHECK(a.open(dir + "/test.fst"));
    CHECK_EQ(a.entries().size(), size_t(3));
    Bytes data;
    CHECK(a.read(1, &data));
    CHECK(data == files[1].second);
    CHECK(a.read(2, &data));
    CHECK(data.empty());

    // a loose file wins over the archive
    CHECK(writeFile(dir + "/data/a.txt", Bytes{'l', 'o', 'o', 's', 'e'}));
    GameFiles gf;
    CHECK(gf.scan(dir));
    const GameFiles::File* f = gf.find("DATA\\A.TXT");
    CHECK(f && !f->loose.empty() && f->in_archive_too);
    CHECK(gf.read("data/a.txt", &data));
    CHECK_EQ(std::string(data.begin(), data.end()), std::string("loose"));
    CHECK(gf.read("data/art/b.tga", &data));
    CHECK_EQ(data.size(), size_t(1000));
    CHECK(assetKind("data/art/b.tga") == AssetKind::Texture);
    CHECK(assetKind("data/tgl/atlas.tgl") == AssetKind::Model);
    CHECK(assetKind("data/missions/mc2_01.abl") == AssetKind::Script);
}

TEST(pak_round_trip)
{
    std::vector<PakPacket> packets(4);
    packets[0].type = 4;
    packets[0].data = Bytes(5000, 3);
    packets[1].type = 0;
    packets[1].data = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E'};
    packets[2].type = 7;
    packets[3].type = 2;
    packets[3].data = Bytes(10, 9);
    const Bytes file = writePak(packets);
    std::vector<PakPacket> back;
    std::string err;
    CHECK(readPak(file, &back, &err));
    CHECK_EQ(back.size(), size_t(4));
    for (size_t i = 0; i < 4; ++i) {
        CHECK_EQ(back[i].type, packets[i].type);
        CHECK(back[i].data == packets[i].data);
    }
    const std::string dir = tempDir("pak");
    CHECK(writeFile(dir + "/in.pak", file));
    CHECK(unpackPak(dir + "/in.pak", dir + "/x", &err));
    CHECK(fs::exists(dir + "/x/packet_1.wav"));
    CHECK(packPak(dir + "/x", dir + "/out.pak", &err));
    Bytes again;
    CHECK(readFile(dir + "/out.pak", &again));
    CHECK(again == file);
    CHECK(!readPak(Bytes(12, 0), &back, &err));
}

// ------------------------------------------------------------------- JSON

TEST(json_parse_and_dump)
{
    Json j;
    std::string err;
    CHECK(Json::parse("{\"a\": [1, 2.5, -0.125e1], \"b\": {\"c\": \"x\\u00e9\\n\"}, \"d\": true, \"e\": null}", &j, &err));
    CHECK_EQ(j["a"].size(), size_t(3));
    CHECK(std::fabs(j["a"][size_t(2)].num() + 1.25) < 1e-12);
    CHECK_EQ(j["b"]["c"].str(), std::string("x\xc3\xa9\n"));
    CHECK(j["d"].boolean());
    CHECK(j["missing"].isNull());
    Json k;
    CHECK(Json::parse(j.dump(true), &k, &err));
    CHECK_EQ(k.dump(), j.dump());
    CHECK(!Json::parse("{\"a\": }", &k, &err));
    const float f = 0.1f;
    CHECK(Json::parse(Json(double(f)).dump(), &k, &err));
    CHECK(float(k.num()) == f);
}

TEST(pictures_of_other_programs)
{
    const Image src = pattern(32, 16, true);
    Image opaque = src;
    for (size_t i = 3; i < opaque.rgba.size(); i += 4)
        opaque.rgba[i] = 255;
    std::string err;
    for (const std::string& ext : exportImageExtensions()) {
        const Image& in = ext == ".bmp" ? opaque : src;
        Bytes file;
        CHECK(encodeImage("a" + ext, in, nullptr, &file, &err));
        Image back;
        CHECK(decodeImage("a" + ext, file, &back, &err));
        CHECK(back.rgba == in.rgba);
        Image any; // by content, whatever the name says
        CHECK(ext == ".tga" || (decodeAnyImage("wrong.name", file, &any, &err) && any.rgba == in.rgba));
        file.resize(file.size() / 3);
        decodeImage("a" + ext, file, &back, &err); // must not crash
    }
    std::vector<std::string> notes;
    const Image odd = pattern(300, 200, false);
    Image fit = fitForGame("data/tgl/128/a.tga", odd, nullptr, &notes);
    CHECK_EQ(fit.w, 256);
    CHECK(isPowerOfTwo(fit.h));
    CHECK_EQ(notes.size(), size_t(1));
    fit = fitForGame("data/textures/a.txm", odd, nullptr, &notes);
    CHECK(fit.w == 64 && fit.h == 64);
}

// ------------------------------------------------------------------ models

static TglModel sampleModel()
{
    TglModel m;
    TglTexture t;
    t.name = "\\\\server\\art\\Body.tga";
    m.textures.push_back(t);
    t.name = "\\\\server\\art\\BodyX.tga";
    t.alpha = 1;
    m.textures.push_back(t);
    TglNode joint;
    joint.id = "joint_root";
    joint.parent = "None";
    joint.center[1] = 10;
    m.nodes.push_back(joint);
    TglNode shape;
    shape.shape = true;
    shape.id = "a_torso";
    shape.parent = "joint_root";
    shape.center[0] = 1.5f;
    shape.center[1] = 12;
    shape.center[2] = -3;
    shape.relative[0] = 1.5f;
    shape.relative[1] = 2;
    shape.relative[2] = -3;
    const float pos[5][3] = {{0, 0, 0}, {4, 0, 0}, {4, 3, 0.25f}, {0, 3, -0.0f}, {9, 9, 9}};
    for (int i = 0; i < 5; ++i) {
        TglVertex v;
        memcpy(v.pos, pos[i], sizeof(v.pos));
        v.normal[2] = -1;
        v.argb = i == 2 ? 0xFF102030 : 0xFF000000;
        shape.vertices.push_back(v);
    }
    const uint32_t tris[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (int i = 0; i < 2; ++i) {
        TglTriangle tr;
        memcpy(tr.v, tris[i], sizeof(tr.v));
        tr.texture = uint32_t(i);
        tr.flags = uint32_t(i);
        for (int k = 0; k < 6; ++k)
            tr.uv[k] = 0.125f * float(k + i);
        // the game's face normal is normalize(cross(v1 - v0, v2 - v0))
        tr.normal[2] = 1;
        shape.triangles.push_back(tr);
    }
    shape.textures.resize(2);
    shape.textures[1].alpha = 1;
    m.nodes.push_back(shape);
    TglNode weapon;
    weapon.id = "weapon_centertorso";
    weapon.parent = "a_torso";
    weapon.center[0] = 1.5f;
    weapon.center[1] = 12;
    weapon.center[2] = -8;
    weapon.relative[2] = -5;
    m.nodes.push_back(weapon);
    return m;
}

TEST(tgl_read_write)
{
    const TglModel m = sampleModel();
    const Bytes file = writeTgl(m);
    TglModel back;
    std::string err;
    CHECK(readTgl(file, &back, &err));
    CHECK_EQ(diffModels(m, back, 0), std::string());
    CHECK(writeTgl(back) == file);
    CHECK_EQ(back.textures[0].fileName(), std::string("body.tga"));
    Bytes bad = file;
    bad.resize(bad.size() - 10);
    CHECK(!readTgl(bad, &back, &err));
}

TEST(gltf_round_trip_is_exact)
{
    const TglModel m = sampleModel();
    const std::string dir = tempDir("gltf");
    std::string err;
    CHECK(exportGltf(m, dir, "mech",
                     [](const std::string& name, Image* out) {
                         *out = pattern(8, 8, name == "bodyx.tga");
                         return true;
                     },
                     &err));
    CHECK(fs::exists(dir + "/mech.gltf") && fs::exists(dir + "/mech.bin") && fs::exists(dir + "/body.png"));
    GltfImport imp;
    CHECK(importGltf(dir + "/mech.gltf", &m, &imp));
    CHECK_EQ(diffModels(m, imp.model, 0), std::string());
    CHECK_EQ(imp.textures.size(), size_t(2));
    // without the original too
    CHECK(importGltf(dir + "/mech.gltf", nullptr, &imp));
    CHECK_EQ(diffModels(m, imp.model, 0), std::string());
}

// What an editor that drops extras and custom attributes writes.
static void stripExtras(Json& j)
{
    Json out = Json::object();
    for (const auto& kv : j.members()) {
        if (kv.first == "extras" || kv.first == "_MC2_VERTEX")
            continue;
        Json v = kv.second;
        if (v.isObject())
            stripExtras(v);
        if (v.isArray()) {
            Json a = Json::array();
            for (Json e : v.items()) {
                if (e.isObject())
                    stripExtras(e);
                a.push(e);
            }
            v = a;
        }
        out.set(kv.first, v);
    }
    j = out;
}

TEST(gltf_import_from_editor_without_extras)
{
    const TglModel m = sampleModel();
    const std::string dir = tempDir("gltf_plain");
    CHECK(exportGltf(m, dir, "mech", nullptr, nullptr));
    std::string text, err;
    CHECK(readText(dir + "/mech.gltf", &text));
    Json j;
    CHECK(Json::parse(text, &j, &err));
    stripExtras(j);
    CHECK(writeText(dir + "/mech.gltf", j.dump()));
    GltfImport imp;
    CHECK(importGltf(dir + "/mech.gltf", &m, &imp));
    const TglModel& b = imp.model;
    CHECK_EQ(b.nodes.size(), m.nodes.size());
    CHECK_EQ(b.textures.size(), m.textures.size());
    const TglNode& s = b.nodes[size_t(b.findNode("a_torso"))];
    CHECK_EQ(s.triangles.size(), size_t(2));
    CHECK_EQ(s.vertices.size(), size_t(5)); // an unchanged part is the original's, unused vertex included
    CHECK_EQ(diffModels(m, b, 0), std::string());
    for (int k = 0; k < 3; ++k)
        CHECK(std::fabs(s.center[k] - m.nodes[1].center[k]) < 1e-5f);
    CHECK_EQ(s.parent, std::string("joint_root"));
    CHECK(s.triangles[0].normal[2] > 0.99f); // recomputed, same facing
    CHECK_EQ(s.triangles[1].texture, 1u);
    CHECK_EQ(b.nodes[0].parent, std::string("None"));
}

TEST(gltf_import_requires_original_node_names)
{
    const TglModel m = sampleModel();
    TglModel renamed = m;
    renamed.nodes[2].id = "gun";
    renamed.nodes[2].parent = "a_torso";
    const std::string dir = tempDir("gltf_names");
    CHECK(exportGltf(renamed, dir, "mech", nullptr, nullptr));
    GltfImport imp;
    CHECK(!importGltf(dir + "/mech.gltf", &m, &imp));
    bool named = false;
    for (const std::string& e : imp.errors)
        named = named || e.find("weapon_centertorso") != std::string::npos;
    CHECK(named);
}

TEST(glb_and_transformed_nodes)
{
    // a binary glTF with one triangle under a rotated, scaled node
    const float pos[] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t idx[] = {0, 1, 2};
    Bytes bin(sizeof(pos) + 8);
    memcpy(bin.data(), pos, sizeof(pos));
    memcpy(bin.data() + sizeof(pos), idx, sizeof(idx));
    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"name\":\"root\",\"translation\":[1,2,3],\"children\":[1]},"
        "{\"name\":\"part\",\"mesh\":0,\"scale\":[2,2,2],\"rotation\":[0,0,0.7071068,0.7071068]}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],"
        "\"buffers\":[{\"byteLength\":44}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}]}";
    std::string j = json;
    while (j.size() % 4)
        j += ' ';
    Writer w;
    w.put("glTF", 4);
    w.u32(2);
    w.u32(uint32_t(12 + 8 + j.size() + 8 + bin.size()));
    w.u32(uint32_t(j.size()));
    w.u32(0x4E4F534A);
    w.put(j.data(), j.size());
    w.u32(uint32_t(bin.size()));
    w.u32(0x004E4942);
    w.put(bin.data(), bin.size());
    const std::string dir = tempDir("glb");
    CHECK(writeFile(dir + "/m.glb", w.data));
    GltfImport imp;
    CHECK(importGltf(dir + "/m.glb", nullptr, &imp));
    const int p = imp.model.findNode("part");
    CHECK(p >= 0);
    if (p >= 0) {
        const TglNode& n = imp.model.nodes[size_t(p)];
        CHECK(std::fabs(n.center[2] + 3) < 1e-5f); // z negated
        CHECK_EQ(n.parent, std::string("root"));
        CHECK_EQ(n.vertices.size(), size_t(3));
        // (1,0,0) rotated 90 degrees about z and scaled by 2 -> (0,2,0)
        CHECK(std::fabs(n.vertices[1].pos[0]) < 1e-5f && std::fabs(n.vertices[1].pos[1] - 2) < 1e-5f);
    }
}

// Round trips through every format this build writes; what a format cannot
// hold comes back from the original.
TEST(every_model_format_round_trips)
{
    TglModel m = sampleModel();
    const std::string dir = tempDir("formats");
    std::string err;
    for (const ModelFormat& f : modelExportFormats()) {
        const std::string file = dir + "/" + f.ext.substr(1) + "/mech" + f.ext;
        CHECK(exportModel(m, file, nullptr, &err));
        GltfImport imp;
        CHECK(importModel(file, &m, &imp));
        CHECK_EQ(f.ext + diffModels(m, imp.model, 1e-4f), f.ext);
    }
    CHECK(!exportModel(m, dir + "/mech.xyz", nullptr, &err));
    CHECK(isModelFile("a/B.GLB") && !isModelFile("a.png"));
    GltfImport imp;
    CHECK(writeText(dir + "/broken.glb", "glTF but not really"));
    CHECK(!importModel(dir + "/broken.glb", &m, &imp));
    CHECK(!importModel(dir + "/missing.gltf", &m, &imp));
}

TEST(part_names_are_matched)
{
    CHECK(partNameSimilarity("Weapon_CenterTorso.001", "weapon_centertorso") > 0.9);
    CHECK(partNameSimilarity("cockpit", "weapon_leftarm") < 0.5);
    const TglModel m = sampleModel();
    const std::vector<FilePart> parts = {{"Joint_Root.001", false}, {"Body", true}, {"gun tip", false}};
    ModelImportOptions opt;
    opt.part_map["gun tip"] = "weapon_centertorso";
    std::vector<std::string> how, problems;
    std::vector<int> match = matchParts(parts, m, opt, &how, &problems);
    CHECK_EQ(match[0], 0);
    CHECK_EQ(match[1], 1); // the only part with geometry on both sides
    CHECK_EQ(match[2], 2);
    CHECK_EQ(how[2], std::string("mapped"));
    CHECK(problems.empty());
    opt.part_map["gun tip"] = "weapon_nowhere";
    matchParts(parts, m, opt, &how, &problems);
    CHECK_EQ(problems.size(), size_t(1));
    const std::vector<PartInfo> need = requiredParts(m);
    CHECK_EQ(need.size(), size_t(3));
    CHECK_EQ(need[2].role, std::string("weapon point"));
}

TEST(replacement_model_is_mapped_fitted_and_filled)
{
    const TglModel m = sampleModel();
    TglModel other = m; // other names, 3 times as large, no weapon point
    other.nodes.pop_back();
    other.nodes[0].id = "base";
    other.nodes[1].id = "hull";
    other.nodes[1].parent = "base";
    for (TglNode& n : other.nodes) {
        for (int k = 0; k < 3; ++k) {
            n.center[k] *= 3;
            n.relative[k] *= 3;
        }
        for (TglVertex& v : n.vertices)
            for (float& c : v.pos)
                c *= 3;
    }
    const std::string dir = tempDir("replace");
    std::string err;
    CHECK(exportGlb(other, dir + "/new.glb", nullptr, &err));
    ModelImportOptions opt;
    opt.part_map["base"] = "joint_root";
    opt.part_map["hull"] = "a_torso";
    GltfImport imp;
    CHECK(!importGltf(dir + "/new.glb", &m, &imp, &opt)); // the weapon point is missing
    bool said = false;
    for (const std::string& e : imp.errors)
        said = said || e.find("weapon_centertorso") != std::string::npos;
    CHECK(said);
    CHECK_EQ(imp.file_parts.size(), size_t(2));
    opt.fill_missing = true;
    CHECK(importGltf(dir + "/new.glb", &m, &imp, &opt));
    CHECK(!imp.warnings.empty()); // three times as large
    opt.fit = true;
    CHECK(importGltf(dir + "/new.glb", &m, &imp, &opt));
    CHECK_EQ(imp.model.nodes.size(), size_t(3));
    const TglNode& torso = imp.model.nodes[1];
    CHECK_EQ(torso.id, std::string("a_torso"));
    CHECK(std::fabs(torso.vertices[1].pos[0] - 4) < 0.01f);
    CHECK(std::fabs(torso.center[1] - 12) < 0.01f);
    CHECK_EQ(imp.model.nodes[2].id, std::string("weapon_centertorso"));
    CHECK(std::fabs(imp.model.nodes[2].center[2] + 8) < 0.01f);
    opt.turn = 90;
    CHECK(importGltf(dir + "/new.glb", &m, &imp, &opt));
    const TglVertex& v = imp.model.nodes[1].vertices[1];
    CHECK(std::fabs(v.pos[0]) < 0.01f && std::fabs(std::fabs(v.pos[2]) - 4) < 0.01f);
}

// -------------------------------------------------------------- animations

static AglAnimation sampleAnimation()
{
    AglAnimation a;
    AglTrack root;
    root.id = "joint_root";
    root.frames = 11;
    AglTrack torso = root;
    torso.id = "a_torso";
    for (int f = 0; f < 11; ++f) {
        root.pos.push_back({float(f) * 0.5f, 10, 0});
        root.rot.push_back({0, 0, 0, 1});
        const float half = float(f) * 0.05f;
        torso.rot.push_back({0, std::sin(half), 0, std::cos(half)});
    }
    a.tracks.push_back(root);
    a.tracks.push_back(torso);
    return a;
}

TEST(agl_read_write)
{
    const AglAnimation a = sampleAnimation();
    const Bytes file = writeAgl(a);
    AglAnimation b;
    std::string err;
    CHECK(readAgl(file, &b, &err));
    CHECK(writeAgl(b) == file);
    CHECK_EQ(b.frames(), 11u);
    CHECK_EQ(b.findTrack("A_TORSO"), 1);
    Bytes bad = file;
    bad.resize(bad.size() - 3);
    CHECK(!readAgl(bad, &b, &err));
    bad = file;
    bad[0] ^= 1;
    CHECK(!readAgl(bad, &b, &err));
    CHECK(!readAgl(Bytes(), &b, &err));
    TglModel m = sampleModel();
    CHECK(missingParts(m, a).empty());
    m.nodes[1].id = "hull";
    CHECK_EQ(missingParts(m, a).size(), size_t(1));
}

TEST(animation_round_trips_and_edits)
{
    const TglModel m = sampleModel();
    const AglAnimation a = sampleAnimation();
    const std::string dir = tempDir("anim");
    std::string err;
    for (const char* ext : {".gltf", ".glb", ".fbx"}) {
        if (std::string(ext) == ".fbx" && !assimpSupported())
            continue;
        const std::string file = dir + "/walk" + ext;
        CHECK(exportModel(m, file, nullptr, &err, {NamedAnimation{"walk", &a}}));
        AnimationImport imp;
        CHECK(importAnimation(file, m, &a, &imp));
        CHECK_EQ(imp.warnings.size(), size_t(0));
        CHECK(writeAgl(imp.anim) == writeAgl(a));
        // without the original: the same motion, only for the parts that move
        CHECK(importAnimation(file, m, nullptr, &imp));
        CHECK_EQ(imp.anim.tracks.size(), size_t(2));
        CHECK_EQ(imp.anim.frames(), 11u);
        CHECK(std::fabs(imp.anim.tracks[1].rot[10][1] - a.tracks[1].rot[10][1]) < 1e-3f);
    }
    // changed outside: the torso turns twice as far
    AglAnimation edited = a;
    for (int f = 0; f < 11; ++f)
        edited.tracks[1].rot[size_t(f)] = {0, std::sin(float(f) * 0.1f), 0, std::cos(float(f) * 0.1f)};
    CHECK(exportGlb(m, dir + "/edit.glb", nullptr, &err, {NamedAnimation{"walk", &edited}, NamedAnimation{"old", &a}}));
    AnimationImport imp;
    CHECK(importAnimation(dir + "/edit.glb", m, &a, &imp));
    CHECK_EQ(imp.warnings.size(), size_t(1)); // two animations: the first is used
    CHECK(imp.anim.tracks[0].pos == a.tracks[0].pos);
    CHECK(std::fabs(imp.anim.tracks[1].rot[10][1] - std::sin(1.0f)) < 1e-3f);
    CHECK(importAnimation(dir + "/edit.glb", m, &a, &imp, nullptr, "old"));
    CHECK(writeAgl(imp.anim) == writeAgl(a));
    CHECK(!importAnimation(dir + "/edit.glb", m, &a, &imp, nullptr, "run"));
    CHECK(exportGlb(m, dir + "/still.glb", nullptr, &err));
    CHECK(!importAnimation(dir + "/still.glb", m, &a, &imp));
    // the pose: the weapon point turns with the torso
    const std::vector<PartPose> pose = poseAt(m, a, 10);
    CHECK_EQ(pose.size(), size_t(3));
    CHECK(std::fabs(pose[0].center[0] - 5) < 1e-4f);
    CHECK(std::fabs(pose[2].center[0] - (pose[1].center[0] - 5 * std::sin(1.0f))) < 1e-3f);
}

TEST(animations_find_their_model)
{
    const std::string dir = tempDir("owner");
    const Bytes tgl = writeTgl(sampleModel()), agl = writeAgl(sampleAnimation());
    for (const char* n : {"mech", "mechbig", "typo", "gun1"})
        CHECK(writeFile(dir + "/data/tgl/" + n + ".tgl", tgl));
    for (const char* n : {"mechwalk", "mechbigwalk", "namedrun", "gunopen1", "lost"})
        CHECK(writeFile(dir + "/data/tgl/" + n + ".agl", agl));
    CHECK(writeText(dir + "/data/tgl/named.ini", "[TGLData]\r\nst FileName0 = \"Typo\"\r\nf Distance0 = 0.0\r\n"
                    "st FileName1 = \"Mech\"\r\nf Distance1 = 1500.0\r\nst ShadowName=\"MechBig\"\r\n"
                    "[TGLDamage]\r\nst FileName=\"Gun1\"\r\n"));
    GameFiles game;
    CHECK(game.scan(dir));
    std::map<std::string, std::string> of = animationModels(game);
    CHECK_EQ(of["data/tgl/mechwalk.agl"], std::string("data/tgl/mech.tgl"));
    CHECK_EQ(of["data/tgl/mechbigwalk.agl"], std::string("data/tgl/mechbig.tgl"));
    CHECK_EQ(of["data/tgl/namedrun.agl"], std::string("data/tgl/typo.tgl"));
    CHECK_EQ(of.count("data/tgl/lost.agl"), size_t(0));
    CHECK_EQ(modelForAnimation("data/tgl/namedrun.agl", game), std::string("data/tgl/typo.tgl"));
    const std::vector<ModelVariant> v = modelVariants("data/tgl/Typo.tgl", game);
    CHECK_EQ(v.size(), size_t(3));
    if (v.size() == 3) {
        CHECK(v[0].kind == ModelVariant::Far && v[0].path == "data/tgl/mech.tgl" && v[0].distance == 1500);
        CHECK(v[1].kind == ModelVariant::Shadow && v[1].path == "data/tgl/mechbig.tgl");
        CHECK(v[2].kind == ModelVariant::Wreck && v[2].path == "data/tgl/gun1.tgl");
    }
    CHECK(modelVariants("data/tgl/gun1.tgl", game).empty());
    // a new model replaces both, but not one the author changed
    const std::string mod = tempDir("owner_mod");
    const Bytes first(20, 1), second(20, 2), own(20, 3);
    std::vector<ModelVariant> written;
    CHECK(writeVariants(mod, "data/tgl/typo.tgl", first, Bytes(), game, &written, nullptr));
    CHECK_EQ(written.size(), size_t(2));
    CHECK(writeFile(contentPath(mod, "data/tgl/mechbig.tgl"), own));
    written.clear();
    CHECK(writeVariants(mod, "data/tgl/typo.tgl", second, first, game, &written, nullptr));
    CHECK_EQ(written.size(), size_t(1));
    Bytes now;
    CHECK(readFile(contentPath(mod, "data/tgl/mechbig.tgl"), &now) && now == own);
}

TEST(model_file_checks)
{
    const std::string dir = tempDir("ase");
    CHECK(writeText(dir + "/data/tgl/mech.ase", "*3DSMAX_ASCIIEXPORT"));
    CHECK_EQ(checkModelFiles(dir).size(), size_t(1));
}

// ------------------------------------------------------------------- fonts

TEST(glyph_file_round_trip_and_render)
{
    BitmapFont f;
    f.first = 32;
    f.ascent = 10;
    f.line_skip = 14;
    f.max_advance = 8;
    f.glyphs.resize(223);
    GlyphMetrics a;
    a.minx = 0;
    a.maxx = 4;
    a.miny = 0;
    a.maxy = 6;
    a.advance = 6;
    a.valid = 1;
    a.u = 2;
    a.v = 0;
    f.glyphs['A' - 32] = a;
    f.unicode.push_back(std::make_pair(0x4E2Du, a));
    f.atlas = pattern(32, 32, false);
    for (size_t i = 0; i < f.atlas.rgba.size(); i += 4)
        f.atlas.rgba[i] = 255;
    BitmapFont back;
    std::string err;
    CHECK(parseGlyphFile(writeGlyphFile(f), &back, &err));
    CHECK_EQ(back.unicode.size(), size_t(1));
    CHECK(back.has(0x4E2D) && back.has('A') && !back.has('B'));
    const Image line = renderText(back, "A\xe4\xb8\xad"); // "A" + U+4E2D
    CHECK_EQ(line.w, 14);
    CHECK(line.hasAlpha());
    const std::vector<uint32_t> chars = charactersOf("abc \xe4\xb8\xad\xe6\x96\x87\xe4\xb8\xad");
    CHECK_EQ(chars.size(), size_t(2));
}

static std::string findTestFont()
{
    for (const char* p : {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/Library/Fonts/Arial Unicode.ttf",
                          "/System/Library/Fonts/Supplemental/Arial.ttf", "C:/Windows/Fonts/arial.ttf",
                          "/usr/share/fonts/TTF/DejaVuSans.ttf"})
        if (fs::exists(p))
            return p;
    return std::string();
}

TEST(font_baking_with_a_system_font)
{
    const std::string ttf = findTestFont();
    if (ttf.empty()) {
        printf("  (no system TrueType font found: skipped)\n");
        return;
    }
    BitmapFont f;
    std::string err;
    CHECK(bakeFont(ttf, 14, 0, {0x00E9, 0x0101}, &f, &err));
    CHECK(f.has('A') && f.has('z') && f.has(0x0101));
    CHECK(isPowerOfTwo(f.atlas.w) && isPowerOfTwo(f.atlas.h));
    const Image text = renderText(f, "Mech");
    CHECK(text.hasAlpha());
    // extending keeps the original glyphs where they were
    BitmapFont more;
    std::vector<uint32_t> missing;
    CHECK(extendFont(f, ttf, 0, {0x0102, 'A', 0x10FFFD}, &more, &missing, &err));
    CHECK(more.has(0x0102));
    CHECK_EQ(missing.size(), size_t(1));
    CHECK_EQ(more.find('A')->u, f.find('A')->u);
    const std::string dir = tempDir("font");
    CHECK(saveFont(dir + "/f.glyph", more, &err));
    BitmapFont loaded;
    CHECK(loadFont(dir + "/f.glyph", &loaded, &err));
    CHECK(loaded.atlas.rgba == more.atlas.rgba);
}

// ------------------------------------------------------------------- sound

TEST(sound_conversion)
{
    // one second of a 441 Hz stereo tone at 44.1 kHz
    std::vector<int16_t> s;
    for (int i = 0; i < 44100; ++i) {
        const int16_t v = int16_t(8000 * std::sin(i * 2 * 3.14159265 * 441 / 44100));
        s.push_back(v);
        s.push_back(v);
    }
    const Bytes wav = makeWav(s, 2, 44100);
    AudioFormat fmt;
    CHECK(probeWav(wav, &fmt));
    CHECK_EQ(fmt.channels, 2);
    CHECK_EQ(fmt.rate, 44100);
    CHECK(std::fabs(fmt.seconds - 1.0) < 1e-6);
    Bytes out;
    AudioFormat src;
    std::string err;
    CHECK(convertToWav(wav, "tone.wav", 1, 22050, &out, &src, &err));
    AudioFormat dst;
    CHECK(probeWav(out, &dst));
    CHECK_EQ(dst.channels, 1);
    CHECK_EQ(dst.rate, 22050);
    CHECK_EQ(dst.bits, 16);
    CHECK(std::fabs(dst.seconds - 1.0) < 0.02);
    CHECK_EQ(src.rate, 44100);
    CHECK(!convertToWav(Bytes(100, 1), "junk.ogg", 1, 22050, &out, nullptr, &err));
}

// ----------------------------------------------------------------- shaders

TEST(shader_build_matches_the_game_manifest)
{
    if (!shaderCompilerAvailable()) {
        printf("  (built without the shader compiler: skipped)\n");
        return;
    }
    const std::string out = tempDir("shaders");
    const ShaderBuildResult r = buildShaders({MC2_SOURCE_DIR "/shaders"}, out);
    for (const std::string& e : r.errors)
        printf("  %s\n", e.c_str());
    CHECK(r.ok());
    CHECK_EQ(r.stages, r.msl);
    std::string manifest;
    CHECK(readText(out + "/shaders.txt", &manifest));
    CHECK(manifest.find("gos_text.base fragment 1 1") != std::string::npos);
    CHECK(fs::exists(out + "/spirv/gos_text.alpha_test.vert.spv"));
    CHECK(fs::exists(out + "/msl/gos_text.base.frag.metal"));

    // a broken mod shader reports the GLSL error
    const std::string mod = tempDir("shader_mod");
    CHECK(writeText(mod + "/gos_text.frag", "void main() { this is not glsl; }\n"));
    const ShaderBuildResult bad = buildShaders({mod, MC2_SOURCE_DIR "/shaders"}, out);
    CHECK(!bad.ok());
    CHECK(!bad.errors.empty() && bad.errors[0].find("gos_text") != std::string::npos);
}

// ---------------------------------------------------------------- projects

// ----------------------------------------------------------- effects (F17)

static uint32_t fxRandom()
{
    static uint32_t s = 12345;
    s = s * 1664525u + 1013904223u;
    return s >> 8;
}

static float fxValue(float low, float high)
{
    return low + (high - low) * float(fxRandom() % 10007) / 10007.0f;
}

static FxCurve fxCurve(char type, float low, float high)
{
    FxCurve c;
    c.type = type;
    const float a = fxValue(low, high), b = fxValue(low, high);
    if (c.type == 'C')
        c.v = {a};
    else if (c.type == 'L')
        c.v = {a, b - a};
    else if (c.type == 'S')
        c.v = {a, 0.1f * (b - a), 0.2f * (b - a), 0.3f * (b - a)};
    else // time, slope, value
        c.v = {0, (b - a) / 0.3f, a, 0.3f, 0, b, 0.7f, (a - b) / 0.3f, b};
    return c;
}

// One effect that starts a part of every kind, with values of every form
static FxLibrary everyKindOfEffect()
{
    FxLibrary lib;
    FxEffect root(FxKind::Group);
    root.name = "Test_Effect";
    root.life = constantCurve1('C', 1.5f);
    lib.effects.push_back(root);
    for (int k = 1; k < int(FxKind::Count); ++k) {
        const FxKind kind = FxKind(k);
        if (kind == FxKind::ParticleCloud || kind == FxKind::SpinningCloud || kind == FxKind::Singleton ||
            kind == FxKind::Perts || kind == FxKind::Light)
            continue; // bases of others, and kinds the game's file does not use
        FxEffect e(kind);
        e.name = std::string("Part_") + fxKindName(kind);
        std::string err;
        CHECK(parseFxLook("texture:fx_test blend:add zwrite:off priority:3", &e.look, &err));
        for (size_t i = 0; i < e.fields.size(); ++i) {
            const FxFieldDef& d = fxFields(kind)[i];
            const std::string name = d.name;
            FxField& f = e.fields[i];
            if (!strchr("CLSX", d.type) || name == "max_count" || name == "particle_life")
                continue;
            const bool size = name.find("height") != std::string::npos || name.find("width") != std::string::npos ||
                              name == "aspect" || name == "scale";
            f.age = fxCurve(d.type, size ? 0.25f : 0, 1);
            if (f.seeded)
                f.seed = fxCurve(d.seed, 0.5f, 1);
        }
        FxEvent ev;
        ev.time = 0.1f * float(k % 4);
        ev.effect = uint32_t(lib.effects.size());
        ev.matrix[3] = float(k);
        lib.effects[0].events.push_back(ev);
        lib.effects.push_back(e);
        if (kind == FxKind::Shape || kind == FxKind::Shapes || kind == FxKind::Debris) {
            FxPiece piece;
            FxMesh m;
            m.pos = {0, 0, 0, 2, 0, 0, 0, 2, 0};
            m.uv = {0, 0, 1, 0, 0, 1};
            m.normal = {0, 0, 1, 0, 0, 1, 0, 0, 1};
            m.argb = {0xFFFFFFFF, 0xFF808080, 0xFF204060};
            m.index = {0, 1, 2};
            m.look = e.look;
            piece.radius = 2;
            piece.meshes.push_back(m);
            lib.effects.back().pieces.push_back(piece);
            if (FxField* reach = lib.effects.back().field("radius"))
                reach->f[0] = 2; // as far as the mesh reaches
        }
        if (kind == FxKind::Effects) { // starts one for each particle
            FxEffect child(FxKind::Card);
            child.name = "Particle";
            for (size_t i = 0; i < fxFields(kind).size(); ++i)
                if (fxFields(kind)[i].type == 'E')
                    lib.effects.back().fields[i].i = uint32_t(lib.effects.size());
            lib.effects.push_back(child);
        }
    }
    return lib;
}

static bool fxGameTakes(const Bytes& data, std::string* why)
{
    return fxLibraryOk(data.data(), data.size(), why);
}

TEST(effect_library_round_trips)
{
    const FxLibrary lib = everyKindOfEffect();
    const Bytes data = writeFx(lib);
    std::string err;
    CHECK(fxGameTakes(data, &err));
    CHECK_EQ(err, std::string());
    FxLibrary back;
    CHECK(readFx(data, &back, &err));
    CHECK_EQ(back.effects.size(), lib.effects.size());
    CHECK(writeFx(back) == data);
    CHECK_EQ(back.find("test_EFFECT"), 0);

    // as a folder of its own, and the whole library as folders
    const std::string dir = tempDir("fx");
    const TextureSource none;
    CHECK(exportFx(back, 0, dir + "/one", none, &err));
    CHECK_EQ(err, std::string());
    FxImport in;
    CHECK(importFx(dir + "/one", nullptr, none, false, &in, &err));
    CHECK_EQ(err, std::string());
    CHECK(writeFx(in.lib) == writeFx(fxSubtree(back, 0))); // parts in the order they start
    CHECK(unpackFx(back, dir + "/all", {"Test_Effect"}, none, &err));
    FxLibrary packed;
    CHECK(packFx(dir + "/all", &packed, &err));
    CHECK_EQ(err, std::string());
    CHECK(writeFx(packed) == data);

    // curves as a table: unchanged rows change nothing, one value one curve
    std::vector<std::string> changed;
    std::string csv = fxCurvesCsv(back);
    CHECK(applyFxCurvesCsv(csv, &packed, &changed, &err));
    CHECK(changed.empty());
    CHECK(writeFx(packed) == data);
    const size_t row = csv.find(",alpha,life,0,"), value = row + strlen(",alpha,life,0,");
    CHECK(row != std::string::npos);
    csv.replace(value, csv.find(',', value) - value, "0.123");
    CHECK(applyFxCurvesCsv(csv, &packed, &changed, &err));
    CHECK_EQ(changed.size(), size_t(1));
    CHECK(writeFx(packed) != data);
}

TEST(effect_values_are_read_and_checked)
{
    std::string err;
    for (const char* text : {"5", "0.1", "1>0", "poly 1 0.5 -2 0.1", "keys 0:1 0.5:0.8 end:0"}) {
        FxCurve c;
        CHECK(parseFxCurve(text, text[0] == 'p' ? 'S' : 'X', &c, &err));
        CHECK_EQ(fxCurveText(c), std::string(text));
    }
    FxCurve c;
    CHECK(parseFxCurve("keys 0:1 0.5:0.8 end:0", 'X', &c, &err));
    CHECK(std::fabs(c.at(0.25f) - 0.9f) < 1e-5f);
    CHECK(std::fabs(c.at(1.0f)) < 1e-5f);
    for (const char* bad : {"", "x", "1>", "poly", "keys 0.5:1 0.2:1", "keys 0:1 0.5", "nan", "1e99"})
        CHECK(!parseFxCurve(bad, 'X', &c, &err));

    // a setting that is not there, and a part that starts itself
    const std::string dir = tempDir("fx_bad");
    auto import = [&](const std::string& text) {
        writeFile(dir + "/effect.txt", Bytes(text.begin(), text.end()), nullptr);
        FxImport in;
        err.clear();
        return importFx(dir, nullptr, TextureSource(), false, &in, &err);
    };
    CHECK(import("[Boom]\nkind = group\nlife = 1\n"));
    CHECK(!import("[Boom]\nkind = group\nlife = 1\ncolour = 2\n"));
    CHECK(!err.empty());
    CHECK(!import("[Boom]\nkind = group\nlife = 1\nevent = 0 Boom\n"));
    CHECK(!import("[Boom]\nkind = group\nlife = 1\nevent = 0 Nothing\n"));
    CHECK(!import("[Boom]\nkind = fire\nlife = 1\n"));
}

TEST(broken_effect_files_are_refused)
{
    const Bytes data = writeFx(everyKindOfEffect());
    std::string why;
    for (size_t n = 0; n < data.size(); n += 1 + data.size() / 400) {
        const Bytes cut(data.begin(), data.begin() + std::ptrdiff_t(n));
        FxLibrary lib;
        CHECK(!fxGameTakes(cut, &why));
        CHECK(!readFx(cut, &lib, &why));
    }
    Bytes extra = data;
    extra.push_back(0);
    CHECK(!fxGameTakes(extra, &why));
    // any changed byte: refused or read, never a crash; what the game takes the tools read too
    for (int i = 0; i < 4000; ++i) {
        Bytes b = data;
        b[(size_t(fxRandom()) << 8 ^ fxRandom()) % b.size()] = uint8_t(fxRandom());
        FxLibrary lib;
        const bool game = fxGameTakes(b, &why);
        const bool tools = readFx(b, &lib, &why);
        CHECK(!game || tools);
        if (game && i % 8 == 0) { // and the preview plays it
            FxPlayer player;
            player.start(lib, 1, 100);
            const float camera[3] = {0, 50, -80};
            std::vector<FxTriangle> tris;
            for (int k = 0; k < 6; ++k) {
                player.advance(0.1);
                player.draw(camera, &tris);
            }
        }
    }
    // effects that start each other
    FxLibrary loop;
    loop.effects.assign(2, FxEffect(FxKind::Group));
    FxEvent ev;
    ev.effect = 1;
    loop.effects[0].events.push_back(ev);
    ev.effect = 0;
    loop.effects[1].events.push_back(ev);
    CHECK(!fxGameTakes(writeFx(loop), &why));
    // values that crashed or hung the game
    FxLibrary one;
    one.effects.assign(1, FxEffect(FxKind::Group));
    one.effects[0].look.w[0] = 1;
    one.effects[0].look.texture = "fx01";
    CHECK(fxGameTakes(writeFx(one), &why));
    const auto refused = [&](void (*change)(FxEffect&)) {
        FxLibrary bad = one;
        change(bad.effects[0]);
        return !fxGameTakes(writeFx(bad), &why);
    };
    CHECK(refused([](FxEffect& e) { e.look.texture.clear(); }));
    CHECK(refused([](FxEffect& e) { e.look.w[1] = 0x00FF; }));
    CHECK(refused([](FxEffect& e) { e.look.w[2] = 0xFFFFFF0F; }));
    CHECK(refused([](FxEffect& e) { e.life.v[0] = std::nanf(""); }));
    CHECK(refused([](FxEffect& e) { e.life.v[0] = 1e30f; }));
}

TEST(effect_player_draws_every_kind)
{
    const FxLibrary lib = everyKindOfEffect();
    const float camera[3] = {0, 50, -80};
    for (uint32_t seed = 1; seed <= 5; ++seed) {
        FxPlayer a, b;
        a.start(lib, seed, 100);
        b.start(lib, seed, 100);
        size_t most = 0;
        for (int i = 0; i < 40; ++i) {
            a.advance(0.05);
            b.advance(0.02);
            b.advance(0.03);
            std::vector<FxTriangle> ta, tb;
            a.draw(camera, &ta);
            b.draw(camera, &tb);
            most = std::max(most, ta.size());
            CHECK_EQ(ta.size(), tb.size()); // the same whatever the frame rate
            for (const FxTriangle& t : ta)
                for (int k = 0; k < 3; ++k)
                    CHECK(std::isfinite(t.pos[k][0]) && std::isfinite(t.pos[k][1]) && std::isfinite(t.pos[k][2]));
        }
        CHECK(most > 0);
    }
    FxPlayer empty;
    empty.start(FxLibrary());
    empty.advance(1);
    CHECK(empty.finished());
}

TEST(pictures_become_an_effect)
{
    const std::string dir = tempDir("fx_seq");
    std::vector<std::string> files;
    std::string err;
    for (int i = 0; i < 5; ++i) {
        Image img = pattern(32, 32, true);
        for (int x = 0; x < 32; ++x) { // the left half says which picture it is
            uint8_t* p = &img.rgba[size_t(x) * 4];
            p[0] = x < 16 ? uint8_t(40 * i) : 255;
            p[1] = p[2] = 0;
            p[3] = 255;
        }
        files.push_back(dir + "/f" + std::to_string(i) + ".png");
        CHECK(writeFile(files.back(), encodePng(img), nullptr));
    }
    FxSequenceOptions o;
    o.name = "Boom";
    o.fps = 10;
    FxImport fx;
    CHECK(fxFromSequence(files, o, &fx, &err));
    CHECK_EQ(err, std::string());
    CHECK(fxGameTakes(writeFx(fx.lib), &err));
    CHECK_EQ(fx.textures.size(), size_t(1));
    CHECK_EQ(fx.textures[0].file_name, std::string("fx_boom.tga"));
    const Image& t = fx.textures[0].image;
    CHECK_EQ(t.w, 128);
    CHECK_EQ(t.h, 64);
    // mirrored, as the game draws it; picture 4 starts the second row
    CHECK_EQ(int(t.rgba[(32 * 3 + 31) * 4]), 120);
    CHECK_EQ(int(t.rgba[(128 * 32 + 31) * 4]), 160);
    CHECK_EQ(int(t.rgba[(128 * 32) * 4]), 255);
    CHECK(std::fabs(fx.lib.effects[0].life.at(0) - 0.5f) < 1e-6f);

    // into a mod, with a weapon that uses it
    const std::string mod = dir + "/mod";
    std::vector<std::string> written;
    CHECK(writeFxToMod(fx, mod, &written, &err));
    CHECK_EQ(written.size(), size_t(2));
    CHECK(fs::exists(mod + "/content/data/effects/boom.fx"));
    CHECK(checkFxFiles(mod + "/content").empty());
    writeFile(mod + "/content/data/effects/bad.fx", Bytes{'G', 'F', 'X', '#'}, nullptr);
    CHECK_EQ(checkFxFiles(mod + "/content").size(), size_t(1));

    o.columns = 5; // one file per picture is no sheet
    o.rows = 1;
    CHECK(!fxFromSequence(files, o, &fx, &err));
    files.resize(1);
    CHECK(!fxFromSequence(files, o, &fx, &err)); // 32 does not divide by 5
    o.columns = 4;
    CHECK(fxFromSequence(files, o, &fx, &err));
    files[0] = dir + "/none.png";
    CHECK(!fxFromSequence(files, o, &fx, &err));
}

TEST(weapon_looks_are_saved_and_add_up)
{
    const std::string fit = "FITini\n[BeamProjectileData]\nul MiddleRGB = 0xff0000\nf BulgeWidth = 2.0\nFITend\n";
    std::vector<PakPacket> packets(3);
    packets[2].data.assign(fit.begin(), fit.end());
    const std::string csv = "n,Flight,Flash,Hit,Obj,Miss,Label\r\n0,A,B,C,2,D,Red Laser\r\n1,E,F,G,0,H,Gun\r\n";
    std::vector<FxWeapon> weapons;
    std::string err;
    CHECK(readFxWeapons(Bytes(csv.begin(), csv.end()), writePak(packets), &weapons, &err));
    CHECK_EQ(weapons.size(), size_t(2));
    CHECK(weapons[0].beam);
    CHECK_EQ(weapons[0].look["MiddleRGB"], std::string("0xff0000"));
    CHECK_EQ(weapons[1].miss, std::string("H"));

    FxWeapon w = weapons[0];
    w.hit = "Boom";
    w.look["MiddleRGB"] = "0x00ff00";
    const std::string mod = tempDir("fx_weapon");
    CHECK(writeModWeapon(mod, w, weapons[0], &err));
    FxWeapon back = weapons[0];
    CHECK(readModWeapon(mod, &back, &err));
    CHECK_EQ(back.hit, std::string("Boom"));
    CHECK_EQ(back.flight, std::string("A"));
    CHECK_EQ(back.look["MiddleRGB"], std::string("0x00ff00"));

    // the game's reader: only what changed, and a second mod adds its part
    FxWeaponSettings settings;
    CHECK(fxReadWeaponSettings(writeFxWeapon(w, weapons[0]), &settings, &err));
    CHECK_EQ(settings.size(), size_t(2));
    CHECK_EQ(settings["effects/hit"], std::string("Boom"));
    CHECK_EQ(settings["look/middlergb"], std::string("0x00ff00"));
    CHECK(fxReadWeaponSettings("FITini\r\n[Look]\r\nf BulgeWidth = 4\r\nFITend\r\n", &settings, &err));
    CHECK_EQ(settings.size(), size_t(3));
    CHECK(!fxReadWeaponSettings("FITini\n[Look]\nf Speed = 4\nFITend\n", &settings, &err));
    CHECK(!fxReadWeaponSettings("FITini\n[Look]\nf BulgeWidth = nan\nFITend\n", &settings, &err));
    CHECK_EQ(settings.size(), size_t(3));
    CHECK_EQ(fxWeaponRow("data/effects/weapon_12.fit"), 12);
    CHECK_EQ(fxWeaponRow("data/effects/weapon_x.fit"), -1);

    // back to the original: no file is left
    CHECK(writeModWeapon(mod, weapons[0], weapons[0], &err));
    CHECK(!fs::exists(mod + "/content/data/effects/weapon_0.fit"));
}

TEST(project_manifest_checks_and_packaging)
{
    const std::string mods = tempDir("project");
    std::string err;
    CHECK(mc2mod::createModSkeleton(mods, "base_pack", "Base", &err));
    mc2mod::ModManifest m;
    m.id = "laser_mod";
    m.name = "Lasers";
    m.dir = mods + "/laser_mod";
    mc2mod::Version::parse("1.2.0", &m.version);
    mc2mod::Dependency dep;
    dep.id = "base_pack";
    mc2mod::VersionReq::parse(">=0.1", &dep.req);
    m.dependencies.push_back(dep);
    CheckResult r;
    CHECK(saveManifest(m, mods, &r));
    CHECK(r.errors.empty());
    mc2mod::ModManifest back;
    std::vector<std::string> errors;
    CHECK(mc2mod::ModManifest::load(m.dir, &back, &errors));
    CHECK_EQ(back.dependencies.size(), size_t(1));
    CHECK_EQ(back.version.toString(), std::string("1.2.0"));

    // a dependency that is missing or has the wrong version is caught
    // before saving
    mc2mod::VersionReq::parse(">=2.0", &m.dependencies[0].req);
    CHECK(!saveManifest(m, mods, &r));
    CHECK(!r.errors.empty());
    m.dependencies[0].id = "not_installed";
    CHECK(!checkManifest(m, mods).errors.empty());
    m.id = "Bad Id";
    CHECK(!checkManifest(m, mods).errors.empty());

    // files from the game
    const std::string game = tempDir("project_game");
    CHECK(FstArchive::write(game + "/misc.fst", {{"data/objects/laser.csv", Bytes{'1', ',', '2'}}}));
    GameFiles gf;
    CHECK(gf.scan(game));
    CHECK(addGameFile(gf, mods + "/laser_mod", "data/objects/laser.csv", &err));
    CHECK_EQ(modFiles(mods + "/laser_mod").size(), size_t(1));
    CHECK(checkMod(mods + "/laser_mod", mods).errors.empty());

    // zip with the EULA
    CHECK(writeText(game + "/EULA.txt", "terms"));
    CHECK(packageZip(mods + "/laser_mod", mods + "/laser.zip", game + "/EULA.txt", &err));
    std::vector<std::pair<std::string, Bytes> > files;
    CHECK(readZip(mods + "/laser.zip", &files, &err));
    bool csv = false, eula = false;
    for (const auto& f : files) {
        csv = csv || (f.first == "laser_mod/content/data/objects/laser.csv" && f.second == Bytes({'1', ',', '2'}));
        eula = eula || f.first == "laser_mod/EULA.txt";
    }
    CHECK(csv && eula);

    // launching needs the game
    std::vector<std::string> cmd = launchCommand(game, mods, "laser_mod", mods + "/test.ini", &err);
    CHECK(cmd.empty() && !err.empty());
    CHECK(writeText(game + "/mc2", "#!/bin/sh\n"));
    cmd = launchCommand(game, mods, "laser_mod", mods + "/test.ini", &err);
    CHECK_EQ(cmd.size(), size_t(5));
    mc2mod::ModpackManifest pack;
    CHECK(mc2mod::ModpackManifest::load(mods + "/test.ini", &pack, &errors));
    CHECK_EQ(pack.mods.size(), size_t(1));
}
