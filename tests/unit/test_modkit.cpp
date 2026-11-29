// SPDX-License-Identifier: GPL-3.0-only
// Mod kit (tools/modkit): file format conversion behind the mod studio and
// mc2mod (F1-F4). Uses generated data only; CI has no game files.

#include "mc2test.h"

#include "mk_audio.h"
#include "mk_font.h"
#include "mk_fst.h"
#include "mk_image.h"
#include "mk_json.h"
#include "mk_model.h"
#include "mk_pak.h"
#include "mk_project.h"
#include "mk_shader.h"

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
    CHECK_EQ(s.vertices.size(), size_t(4)); // the unused vertex is gone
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
