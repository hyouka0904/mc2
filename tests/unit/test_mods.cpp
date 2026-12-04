// SPDX-License-Identifier: GPL-3.0-only
// Tests for the mod system (GameOS/gameos/mods): versions and requirements,
// manifests, modpacks, load order, the file overlay, scaffolding and the
// in-game hook gos_ModResolvePath() with its check for translated file names.

#include "mc2test.h"

#include "gos_mods.h"
#include "mod_system.h"
#include "mod_strings.h"
#include "string_table.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <set>
#include <random>
#include <zlib.h>

namespace fs = std::filesystem;
using namespace mc2mod;

namespace {

// A temporary directory removed when the test ends.
struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device rd;
        path = fs::temp_directory_path() / ("mc2mod_test_" + std::to_string(rd()) + std::to_string(rd()));
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
    std::string str() const { return path.string(); }
};

void writeFile(const fs::path& p, const std::string& text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p.string()) << text;
}

// Creates <dir>/<id>/mod.ini with the given extra sections and content files.
void makeMod(const fs::path& dir, const std::string& id, const std::string& version, const std::string& extra,
             const std::vector<std::string>& files = {}, const std::string& mod_section_extra = "")
{
    writeFile(dir / id / "mod.ini", "[mod]\nid = " + id + "\nversion = " + version + "\n" +
                                        mod_section_extra + extra);
    for (const std::string& f : files)
        writeFile(dir / id / "content" / f, id + ":" + f);
}

std::vector<std::string> ids(const LoadOrder& o)
{
    std::vector<std::string> v;
    for (const ModManifest* m : o.mods)
        v.push_back(m->id);
    return v;
}

std::string readAll(const std::string& path)
{
    std::ifstream f(path);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

void put16(std::string& b, uint32_t v)
{
    b += char(v & 0xFF);
    b += char((v >> 8) & 0xFF);
}

void put32(std::string& b, uint32_t v)
{
    put16(b, v & 0xFFFF);
    put16(b, v >> 16);
}

struct ZipFile {
    std::string name, data;
    bool deflate = true;
    int64_t lie_size = -1; // stored size different from the real one
};

// A zip file written the plain way (no data descriptors, no zip64)
void writeZip(const fs::path& path, const std::vector<ZipFile>& files)
{
    std::string out, cd;
    for (const ZipFile& f : files) {
        std::string body = f.data;
        if (f.deflate) {
            z_stream s{};
            deflateInit2(&s, 9, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
            std::string packed(deflateBound(&s, (uLong)f.data.size()) + 16, '\0');
            s.next_in = (Bytef*)f.data.data();
            s.avail_in = (uInt)f.data.size();
            s.next_out = (Bytef*)&packed[0];
            s.avail_out = (uInt)packed.size();
            deflate(&s, Z_FINISH);
            packed.resize(s.total_out);
            deflateEnd(&s);
            body = packed;
        }
        const uint32_t crc = (uint32_t)crc32(0, (const Bytef*)f.data.data(), (uInt)f.data.size());
        const uint32_t size = f.lie_size >= 0 ? (uint32_t)f.lie_size : (uint32_t)f.data.size();
        const uint32_t offset = (uint32_t)out.size();
        for (std::string* b : {&out, &cd}) {
            const bool central = b == &cd;
            put32(*b, central ? 0x02014b50 : 0x04034b50);
            if (central)
                put16(*b, 20);
            put16(*b, 20);
            put16(*b, 0);
            put16(*b, f.deflate ? 8 : 0);
            put16(*b, 0);
            put16(*b, 0x21);
            put32(*b, crc);
            put32(*b, (uint32_t)body.size());
            put32(*b, size);
            put16(*b, (uint32_t)f.name.size());
            put16(*b, 0);
            if (central) {
                put16(*b, 0);
                put16(*b, 0);
                put16(*b, 0);
                put32(*b, 0);
                put32(*b, offset);
            }
            *b += f.name;
        }
        out += body;
    }
    const uint32_t cd_offset = (uint32_t)out.size();
    out += cd;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, (uint32_t)files.size());
    put16(out, (uint32_t)files.size());
    put32(out, (uint32_t)cd.size());
    put32(out, cd_offset);
    put16(out, 0);
    fs::create_directories(path.parent_path());
    std::ofstream(path.string(), std::ios::binary) << out;
}

std::string modIni(const std::string& id, const std::string& extra = "")
{
    return "[mod]\nid = " + id + "\nversion = 1.0.0\nname = " + id + "\n" + extra;
}

bool contains(const std::vector<std::string>& errors, const std::string& needle)
{
    for (const std::string& e : errors)
        if (e.find(needle) != std::string::npos)
            return true;
    return false;
}

} // namespace

// ----------------------------------------------------------------- versions

TEST(version_parse_and_compare)
{
    Version v;
    REQUIRE(Version::parse("1.2.3", &v));
    CHECK(v.major == 1 && v.minor == 2 && v.patch == 3);
    REQUIRE(Version::parse(" 2 ", &v));
    CHECK(v.toString() == "2.0.0");
    REQUIRE(Version::parse("0.10", &v));
    CHECK(v.toString() == "0.10.0");
    for (const char* bad : {"", "a", "1.", ".1", "1.2.3.4", "1.-2", "1.2b"})
        CHECK(!Version::parse(bad, nullptr));
    Version a, b;
    Version::parse("1.10.0", &a);
    Version::parse("1.9.9", &b);
    CHECK(b < a); // numeric, not lexical
    CHECK(a.compare(a) == 0);
}

TEST(version_requirements)
{
    struct Case { const char* req; const char* version; bool ok; } cases[] = {
        {"*", "0.0.1", true},       {"1.2.3", "1.2.3", true},  {"1.2.3", "1.2.4", false},
        {"=1.2", "1.2.0", true},    {">=1.0", "1.0.0", true},  {">=1.0", "0.9.9", false},
        {">1.0", "1.0.0", false},   {"<2", "1.99.0", true},    {"<=2", "2.0.0", true},
        {"^1.2", "1.9.0", true},    {"^1.2", "2.0.0", false},  {"^1.2", "1.1.9", false},
        {"^0.3", "0.3.5", true},    {"^0.3", "0.4.0", false},  {"^0.0.3", "0.0.4", false},
        {"~1.2", "1.2.9", true},    {"~1.2", "1.3.0", false},
        {">=1.0, <1.5", "1.4.9", true}, {">=1.0, <1.5", "1.5.0", false},
    };
    for (const Case& c : cases) {
        VersionReq r;
        Version v;
        REQUIRE(VersionReq::parse(c.req, &r));
        REQUIRE(Version::parse(c.version, &v));
        CHECK(r.matches(v) == c.ok);
    }
    for (const char* bad : {">=", "^x", "1.2,,", ">=1.0, abc"})
        CHECK(!VersionReq::parse(bad, nullptr));
}

// --------------------------------------------------------------------- INI

TEST(ini_parsing)
{
    IniFile ini;
    std::string err;
    REQUIRE(IniFile::parse("; comment\n[Mod]\nID = abc  ; trailing\nname=Hello World\n# c\n[deps]\nb = 1\na = 2\n",
                           &ini, &err));
    CHECK(*ini.get("mod", "id") == "abc");
    CHECK(*ini.get("mod", "name") == "Hello World");
    CHECK(ini.key_order["deps"].size() == 2 && ini.key_order["deps"][0] == "b"); // file order kept
    CHECK(ini.get("mod", "missing") == nullptr);
    CHECK(!IniFile::parse("[mod\nid=1\n", &ini, &err));
    CHECK(err.find("line 1") == 0);
    CHECK(!IniFile::parse("[mod]\njustakey\n", &ini, &err));
    CHECK(err.find("line 2") == 0);
}

// ---------------------------------------------------------------- manifests

TEST(mod_manifest_parse)
{
    ModManifest m;
    std::vector<std::string> errors;
    REQUIRE(ModManifest::parse("[mod]\nid = laser_pack\nname = Laser Pack\nname.zh-TW = \xe9\x9b\xb7\xe5\xb0\x84\n"
                               "description.zh-TW = d\nversion = 2.1\nauthor = me\n"
                               "priority = -3\nenabled = no\n[dependencies]\ncore = ^1.0\n"
                               "[optional]\nfancy_ui = >=2\n[conflicts]\nold_lasers = *\n",
                               "/mods/laser_pack", &m, &errors));
    CHECK(errors.empty());
    CHECK(m.id == "laser_pack");
    CHECK(m.name == "Laser Pack");
    CHECK(m.names.size() == 1 && m.names["zh-tw"] == "\xe9\x9b\xb7\xe5\xb0\x84"); // keys are lowercase
    CHECK(m.descriptions.size() == 1 && m.descriptions["zh-tw"] == "d");
    CHECK(m.version.toString() == "2.1.0");
    CHECK(m.priority == -3);
    CHECK(!m.enabled);
    REQUIRE(m.dependencies.size() == 2);
    CHECK(m.dependencies[0].id == "core" && !m.dependencies[0].optional);
    CHECK(m.dependencies[1].id == "fancy_ui" && m.dependencies[1].optional);
    CHECK(m.conflicts.size() == 1);
    CHECK(m.content_dir == "/mods/laser_pack/content");
}

TEST(mod_manifest_reports_every_problem)
{
    ModManifest m;
    std::vector<std::string> errors;
    CHECK(!ModManifest::parse("[mod]\nid = Bad Id\nversion = x\npriority = high\n[dependencies]\nok = >=\n",
                              "d", &m, &errors));
    CHECK(contains(errors, "id is missing or invalid"));
    CHECK(contains(errors, "version is missing or invalid"));
    CHECK(contains(errors, "priority must be an integer"));
    CHECK(contains(errors, "bad version requirement"));

    errors.clear();
    CHECK(!ModManifest::parse("[mod]\nid = a\nversion = 1\n[dependencies]\na = *\n", "d", &m, &errors));
    CHECK(contains(errors, "cannot depend on itself"));
    CHECK(isValidModId("a.b-c_9"));
    CHECK(!isValidModId("Upper"));
    CHECK(!isValidModId(".hidden"));
    CHECK(!isValidModId(""));
}

TEST(modpack_manifest_parse)
{
    ModpackManifest p;
    std::vector<std::string> errors;
    REQUIRE(ModpackManifest::parse("[modpack]\nid = hardcore\nversion = 1.0\n[mods]\nzeta = *\nalpha = ^2\n"
                                   "[priority]\nalpha = 50\n", "/packs/hc", &p, &errors));
    REQUIRE(p.mods.size() == 2);
    CHECK(p.mods[0].id == "zeta"); // file order
    CHECK(p.mods[1].has_priority && p.mods[1].priority == 50);
    CHECK(p.local_mods_dir == "/packs/hc/mods");

    errors.clear();
    CHECK(!ModpackManifest::parse("[modpack]\nid = x\nversion = 1\n[priority]\nnope = 1\n", "", &p, &errors));
    CHECK(contains(errors, "lists no mods"));
    CHECK(contains(errors, "not listed in [mods]"));
}

// ----------------------------------------------------------------- registry

TEST(registry_scan_collects_mods_and_errors)
{
    TempDir t;
    makeMod(t.path, "good", "1.0.0", "");
    writeFile(t.path / "broken" / "mod.ini", "[mod]\nid = broken\n"); // no version
    fs::create_directories(t.path / "not_a_mod");                    // no mod.ini: ignored
    makeMod(t.path, "dupe_a", "1.0.0", "");
    writeFile(t.path / "dupe_b" / "mod.ini", "[mod]\nid = dupe_a\nversion = 2\n");

    ModRegistry reg;
    reg.scan(t.str());
    CHECK(reg.find("good") != nullptr);
    CHECK(reg.find("broken") == nullptr);
    CHECK(reg.find("dupe_a") != nullptr);
    CHECK(contains(reg.errors(), "version is missing"));
    CHECK(contains(reg.errors(), "duplicate mod id 'dupe_a'"));
    CHECK_EQ(reg.all().size(), (size_t)2);

    ModRegistry missing;
    missing.scan((t.path / "nope").string());
    CHECK(contains(missing.errors(), "not a directory"));
}

// --------------------------------------------------------------- load order

TEST(load_order_respects_dependencies_then_priority)
{
    TempDir t;
    makeMod(t.path, "core", "1.4.0", "", {}, "priority = 100\n");     // high priority...
    makeMod(t.path, "lasers", "2.0.0", "[dependencies]\ncore = ^1.0\n"); // ...but a dependency loads first
    makeMod(t.path, "ui", "1.0.0", "", {}, "priority = 5\n");
    makeMod(t.path, "audio", "1.0.0", "");
    makeMod(t.path, "off", "1.0.0", "", {}, "enabled = false\n");

    ModRegistry reg;
    reg.scan(t.str());
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    REQUIRE(o.ok());
    // ready set {audio(0), core(100), ui(5)} -> audio, ui, core, then lasers
    const std::vector<std::string> expect = {"audio", "ui", "core", "lasers"};
    CHECK(ids(o) == expect);
}

TEST(load_order_pulls_in_required_dependencies)
{
    TempDir t;
    makeMod(t.path, "base", "1.0.0", "", {}, "enabled = false\n");
    makeMod(t.path, "addon", "1.0.0", "[dependencies]\nbase = *\n");
    ModRegistry reg;
    reg.scan(t.str());
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    REQUIRE(o.ok());
    const std::vector<std::string> expect = {"base", "addon"};
    CHECK(ids(o) == expect);
}

TEST(load_order_reports_problems)
{
    TempDir t;
    makeMod(t.path, "needs_missing", "1.0.0", "[dependencies]\nghost = *\n");
    makeMod(t.path, "old_core", "0.9.0", "");
    makeMod(t.path, "needs_new_core", "1.0.0", "[dependencies]\nold_core = >=1.0\n");
    makeMod(t.path, "a", "1.0.0", "[dependencies]\nb = *\n");
    makeMod(t.path, "b", "1.0.0", "[dependencies]\na = *\n");
    makeMod(t.path, "x", "1.0.0", "[conflicts]\ny = <2\n");
    makeMod(t.path, "y", "1.5.0", "");
    makeMod(t.path, "opt", "1.0.0", "[optional]\nghost = *\n"); // fine without it

    ModRegistry reg;
    reg.scan(t.str());
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    CHECK(!o.ok());
    CHECK(contains(o.errors, "'needs_missing' needs 'ghost'"));
    CHECK(contains(o.errors, "needs 'old_core' >=1.0, found 0.9.0"));
    CHECK(contains(o.errors, "dependency cycle between: a, b"));
    CHECK(contains(o.errors, "'x' conflicts with 'y'"));
    CHECK(!contains(o.errors, "'opt'"));

    Selection sel;
    sel.ids.push_back("not_installed");
    CHECK(contains(resolveLoadOrder(reg, sel).errors, "'not_installed' is not installed"));
}

TEST(optional_dependency_orders_only_when_present)
{
    TempDir t;
    makeMod(t.path, "zz_theme", "1.0.0", "", {}, "priority = 9\n");
    makeMod(t.path, "hud", "1.0.0", "[optional]\nzz_theme = *\n");
    ModRegistry reg;
    reg.scan(t.str());
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    REQUIRE(o.ok());
    const std::vector<std::string> expect = {"zz_theme", "hud"}; // despite priorities 9 vs 0
    CHECK(ids(o) == expect);
}

TEST(modpack_selects_versions_and_priorities)
{
    TempDir t;
    makeMod(t.path / "mods", "red", "1.0.0", "", {"data/art/menu.tga"});
    makeMod(t.path / "mods", "blue", "1.2.0", "", {"data/art/menu.tga"}, "priority = 5\n");
    makeMod(t.path / "mods", "unlisted", "1.0.0", "", {"data/x.txt"});
    writeFile(t.path / "pack" / "modpack.ini",
              "[modpack]\nid = p\nversion = 1\n[mods]\nblue = ^1.0\nred = *\n[priority]\nred = 10\n");
    // the pack's own copy of red replaces the global one
    makeMod(t.path / "pack" / "mods", "red", "1.1.0", "", {"data/art/menu.tga"});

    ModpackManifest pack;
    std::vector<std::string> errors;
    REQUIRE(ModpackManifest::load((t.path / "pack").string(), &pack, &errors)); // directory form
    ModRegistry reg;
    reg.scan((t.path / "mods").string());
    reg.scan(pack.local_mods_dir);
    LoadOrder o = resolveLoadOrder(reg, selectModpack(pack));
    REQUIRE(o.ok());
    const std::vector<std::string> expect = {"blue", "red"};
    CHECK(ids(o) == expect);
    CHECK(reg.find("red")->version.toString() == "1.1.0");

    Overlay ov;
    ov.build(o);
    const Overlay::Entry* e = ov.find("data/art/menu.tga");
    REQUIRE(e != nullptr);
    CHECK(e->mod_id == "red");
    CHECK(e->real_path.find("pack") != std::string::npos);
    CHECK(ov.find("data/x.txt") == nullptr); // unlisted mod is not active

    // a requirement the installed version does not meet
    writeFile(t.path / "pack2" / "modpack.ini", "[modpack]\nid = p2\nversion = 1\n[mods]\nblue = >=2\n");
    REQUIRE(ModpackManifest::load((t.path / "pack2" / "modpack.ini").string(), &pack, &errors));
    CHECK(contains(resolveLoadOrder(reg, selectModpack(pack)).errors, "1.2.0, but >=2 is required"));
}

// ------------------------------------------------------------------ overlay

TEST(normalize_path)
{
    CHECK(normalizePath("Data\\Art\\MCL_MM.fit") == "data/art/mcl_mm.fit");
    CHECK(normalizePath("./data//objects/./pilots.csv") == "data/objects/pilots.csv");
    CHECK(normalizePath("/data/x") == "data/x");
}

TEST(overlay_last_mod_wins_and_records_overrides)
{
    TempDir t;
    makeMod(t.path, "a", "1.0.0", "", {"data/objects/Pilots.csv", "data/a_only.txt"});
    makeMod(t.path, "b", "1.0.0", "", {"data/objects/pilots.csv"}, "priority = 1\n");
    ModRegistry reg;
    reg.scan(t.str());
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    Overlay ov;
    ov.build(o);
    CHECK_EQ(ov.size(), (size_t)2);
    const Overlay::Entry* e = ov.find("DATA\\OBJECTS\\PILOTS.CSV");
    REQUIRE(e != nullptr);
    CHECK(e->mod_id == "b");
    REQUIRE(e->overridden.size() == 1);
    CHECK(e->overridden[0] == "a");
    CHECK(readAll(e->real_path) == "b:data/objects/pilots.csv");
    CHECK(ov.find("data/a_only.txt")->mod_id == "a");
    CHECK(ov.find("data/missing.txt") == nullptr);

    const std::string report = describe(o, ov);
    CHECK(report.find("1. a 1.0.0") != std::string::npos);
    CHECK(report.find("data/objects/pilots.csv: b (over a)") != std::string::npos);
}

// ------------------------------------------------- client part, game part

TEST(classify_mod_files_by_game_path)
{
    struct Row { const char* path; ModPart part; };
    const Row rows[] = {
        {"data/art/mcl_mm_1.tga", ModPart::Client},       // interface picture
        {"DATA\\ART\\MCL_MM.FIT", ModPart::Client},       // interface layout, any case
        {"data/art/buildings.csv", ModPart::Game},        // mech variants table
        {"data/sound/music27.wav", ModPart::Client},
        {"data/sound/support.pak", ModPart::Client},      // a .pak by its own path
        {"data/movies/bubba1.mp4", ModPart::Client},
        {"data/textures/218235394.00065535.txm", ModPart::Client},
        {"data/tgl/atlas.tgl", ModPart::Client},          // model
        {"data/tgl/atlas.agl", ModPart::Client},          // animation
        {"data/tgl/atlas.ini", ModPart::Game},            // model settings
        {"data/effects/mc2.fx", ModPart::Client},
        {"data/cameras/cameras.fit", ModPart::Client},
        {"data/multiplayer/insignia/wolf.tga", ModPart::Client},
        {"assets/graphics/agencyfb17.bmp", ModPart::Client},
        {"shaders/gos_tex_vertex.frag", ModPart::Client},
        {"localization/zh-TW/strings.txt", ModPart::Client},
        {"data/objects/compbas.csv", ModPart::Game},
        {"data/objects/object2.pak", ModPart::Game},
        {"data/missions/mc2_01.fit", ModPart::Game},
        {"data/terrain/mc2_01.pak", ModPart::Game},
        {"data/campaign/campaign.fit", ModPart::Game},
        {"data/missions/warriors/brain.abl", ModPart::Game},
        {"data/art/hud.abl", ModPart::Game},              // a script wherever it is
        {"data/whatever.dat", ModPart::Game},             // unknown: strict
        {"readme.txt", ModPart::Game},
    };
    for (const Row& r : rows) {
        const PartInfo info = classifyGamePath(r.path);
        if (info.part != r.part)
            fprintf(stderr, "  %s: %s\n", r.path, info.reason.c_str());
        CHECK(info.part == r.part);
        CHECK(!info.reason.empty());
    }
}

// a .fst archive of `names` (entries without data)
static void writeFst(const fs::path& p, const std::vector<std::string>& names)
{
    std::string b;
    put32(b, 0xCADDECAFu);
    put32(b, (uint32_t)names.size());
    for (const std::string& n : names) {
        for (int i = 0; i < 4; ++i)
            put32(b, 0);
        std::string name = n;
        name.resize(250, '\0');
        b += name;
    }
    fs::create_directories(p.parent_path());
    std::ofstream(p.string(), std::ios::binary) << b;
}

TEST(classify_fst_archives_by_their_entries)
{
    TempDir t;
    writeFst(t.path / "art.fst", {"data\\art\\a.tga", "data\\sound\\b.wav"});
    writeFst(t.path / "mixed.fst", {"data\\art\\a.tga", "data\\objects\\compbas.csv"});
    writeFile(t.path / "broken.fst", "not an archive");
    CHECK(classifyModFile("art.fst", (t.path / "art.fst").string()).part == ModPart::Client);
    const PartInfo mixed = classifyModFile("mixed.fst", (t.path / "mixed.fst").string());
    CHECK(mixed.part == ModPart::Game);
    CHECK(mixed.reason.find("data/objects/compbas.csv") != std::string::npos);
    CHECK(classifyModFile("broken.fst", (t.path / "broken.fst").string()).part == ModPart::Game);
    // other files only by their path
    CHECK(classifyModFile("data/art/x.tga", (t.path / "missing").string()).part == ModPart::Client);
}

TEST(game_part_hash_ignores_client_files)
{
    TempDir t;
    auto load = [](const fs::path& dir, LoadOrder* o, Overlay* ov) {
        static std::vector<std::unique_ptr<ModRegistry> > keep; // the order points into it
        keep.push_back(std::make_unique<ModRegistry>());
        keep.back()->scan(dir.string());
        *o = resolveLoadOrder(*keep.back(), selectEnabled(*keep.back()));
        ov->build(*o);
    };
    // only display files: nothing to match
    makeMod(t.path / "a", "art", "1.0.0", "", {"data/art/mcl_mm_1.tga", "data/sound/music27.wav"});
    LoadOrder o;
    Overlay ov;
    load(t.path / "a", &o, &ov);
    CHECK_EQ(gamePartHash(ov), 0u);
    CHECK(gamePartSummary(o, ov).empty());
    CHECK(describe(o, ov).find("Game part (must match in LAN games): none") != std::string::npos);

    // the same game file, different art: same hash
    makeMod(t.path / "b", "stats", "1.0.0", "", {"data/objects/compbas.csv", "data/art/mcl_mm_1.tga"});
    makeMod(t.path / "c", "stats", "1.0.0", "", {"data/objects/compbas.csv"});
    writeFile(t.path / "b" / "stats" / "content" / "data" / "art" / "mcl_mm_1.tga", "red");
    LoadOrder ob, oc;
    Overlay vb, vc;
    load(t.path / "b", &ob, &vb);
    load(t.path / "c", &oc, &vc);
    CHECK(gamePartHash(vb) != 0u);
    CHECK_EQ(gamePartHash(vb), gamePartHash(vc));
    CHECK(gamePartSummary(ob, vb) == "stats 1.0.0");

    // other numbers: another hash
    writeFile(t.path / "c" / "stats" / "content" / "data" / "objects" / "compbas.csv", "9.9");
    CHECK(gamePartHash(vb) != gamePartHash(vc));

    // per mod: every file with its part
    const std::vector<ModFileInfo> files = classifyMod(*ob.mods[0]);
    REQUIRE(files.size() == 2);
    CHECK(files[0].path == "data/art/mcl_mm_1.tga" && files[0].info.part == ModPart::Client);
    CHECK(files[1].path == "data/objects/compbas.csv" && files[1].info.part == ModPart::Game);
}

TEST(game_hook_reports_only_the_game_part)
{
    TempDir t;
    makeMod(t.path, "art", "1.0.0", "", {"data/art/mcl_mm_1.tga"});
    std::string report;
    REQUIRE(gos_ModsInit(t.str().c_str(), nullptr, nullptr, &report));
    CHECK(gos_ModsGameSummary().empty());
    CHECK_EQ(gos_ModsGameHash(), 0u);
    CHECK(gos_ModsSummary() == "art 1.0.0");
    gos_ModsShutdown();
    makeMod(t.path, "stats", "2.0.0", "", {"data/objects/compbas.csv"});
    REQUIRE(gos_ModsInit(t.str().c_str(), nullptr, nullptr, &report));
    CHECK(gos_ModsGameSummary() == "stats 2.0.0");
    CHECK(gos_ModsGameHash() != 0u);
    gos_ModsShutdown();
    CHECK_EQ(gos_ModsGameHash(), 0u);
}

// --------------------------------------------------------------- scaffolding

TEST(create_and_validate_mod)
{
    TempDir t;
    std::string err;
    REQUIRE(createModSkeleton(t.str(), "my_mod", "My Mod", &err));
    CHECK(!createModSkeleton(t.str(), "my_mod", "", &err)); // exists
    CHECK(!createModSkeleton(t.str(), "Bad", "", &err));

    // fresh skeleton: valid manifest but nothing to load yet
    std::vector<std::string> problems = validateMod((t.path / "my_mod").string());
    CHECK(contains(problems, "content/ is empty"));

    writeFile(t.path / "my_mod" / "content" / "data" / "objects" / "pilots.csv", "x");
    CHECK(validateMod((t.path / "my_mod").string()).empty());

    // Only on case-sensitive file systems: on Windows and (by default) macOS
    // the second name opens the first file.
    writeFile(t.path / "my_mod" / "content" / "data" / "objects" / "Pilots.CSV", "y");
    {
        int n = 0;
        for (const auto& e : fs::directory_iterator(t.path / "my_mod" / "content" / "data" / "objects"))
            n += e.path().filename() == "pilots.csv" || e.path().filename() == "Pilots.CSV";
        if (n == 2)
            CHECK(contains(validateMod((t.path / "my_mod").string()), "differ only in case"));
    }

    ModManifest m;
    std::vector<std::string> errors;
    REQUIRE(ModManifest::load((t.path / "my_mod").string(), &m, &errors));
    CHECK(m.name == "My Mod");
    CHECK(m.version.toString() == "0.1.0");
}

TEST(create_modpack_file)
{
    TempDir t;
    const std::string path = (t.path / "modpack.ini").string();
    std::string err;
    REQUIRE(createModpack(path, "pack", "Pack", {"a", "b=^1.2"}, &err));
    ModpackManifest p;
    std::vector<std::string> errors;
    REQUIRE(ModpackManifest::load(path, &p, &errors));
    REQUIRE(p.mods.size() == 2);
    CHECK(p.mods[1].req.text() == "^1.2");
    CHECK(!createModpack(path, "pack", "", {"bad id"}, &err));
}

// ------------------------------------------------------------ game hook

TEST(game_hook_resolves_paths_while_active)
{
    TempDir t;
    makeMod(t.path, "m", "1.0.0", "", {"data/art/mcl_mm_1.tga"});
    std::string report;
    REQUIRE(gos_ModsInit(t.str().c_str(), nullptr, nullptr, &report));
    CHECK(gos_ModsActive());
    const char* p = gos_ModResolvePath("data/art/MCL_MM_1.TGA");
    REQUIRE(p != nullptr);
    CHECK(readAll(p) == "m:data/art/mcl_mm_1.tga");
    CHECK(gos_ModResolvePath("data/art/other.tga") == nullptr);
    // Loaders outside the file layer (fonts, shaders) use gos_ModPathOr
    CHECK(std::string(gos_ModPathOr("data/art/mcl_mm_1.tga")) == p);
    const char* other = "data/art/other.tga";
    CHECK(gos_ModPathOr(other) == other);
    CHECK(report.find("1. m 1.0.0") != std::string::npos);
    gos_ModsShutdown();
    CHECK(!gos_ModsActive());
    CHECK(gos_ModResolvePath("data/art/mcl_mm_1.tga") == nullptr);
}

TEST(game_hook_refuses_broken_setups)
{
    TempDir t;
    makeMod(t.path, "m", "1.0.0", "[dependencies]\nghost = *\n", {"data/x"});
    std::string report;
    CHECK(!gos_ModsInit(t.str().c_str(), nullptr, nullptr, &report));
    CHECK(!gos_ModsActive());
    CHECK(report.find("needs 'ghost'") != std::string::npos);
    CHECK(!gos_ModsInit(nullptr, (t.path / "no_such_pack.ini").string().c_str(), nullptr, &report));
    CHECK(report.find("cannot read") != std::string::npos);
}

// ---------------------------------------------------------------- packages

TEST(package_unpacks_into_cache_and_loads)
{
    TempDir t;
    writeZip(t.path / "mods" / "pkg.mc2mod",
             {{"pkg/mod.ini", modIni("pkg")}, {"pkg/content/data/art/menu.tga", "pkg menu", true},
              {"pkg/EULA.txt", "terms", false}, {"__MACOSX/pkg/._mod.ini", "junk"}});
    ModRegistry reg;
    reg.setPackageCache((t.path / "cache").string());
    reg.scan((t.path / "mods").string());
    CHECK(reg.errors().empty());
    const ModManifest* m = reg.find("pkg");
    REQUIRE(m != nullptr);
    CHECK(m->package == (t.path / "mods" / "pkg.mc2mod").string());
    CHECK(fs::path(m->dir).parent_path() == t.path / "cache");
    LoadOrder o = resolveLoadOrder(reg, selectEnabled(reg));
    REQUIRE(o.ok());
    Overlay ov;
    ov.build(o);
    const Overlay::Entry* e = ov.find("DATA/ART/MENU.TGA");
    REQUIRE(e != nullptr);
    CHECK(readAll(e->real_path) == "pkg menu");
    CHECK(!fs::exists(fs::path(m->dir) / "__MACOSX"));

    // unchanged package: the cache is reused (a marker file survives)
    writeFile(fs::path(m->dir) / "marker", "x");
    ModRegistry again;
    again.setPackageCache((t.path / "cache").string());
    again.scan((t.path / "mods").string());
    CHECK(fs::exists(fs::path(m->dir) / "marker"));
}

TEST(package_without_folder_and_folder_wins)
{
    TempDir t;
    writeZip(t.path / "mods" / "flat.mc2mod", {{"mod.ini", modIni("flat")}, {"content/data/x.csv", "zip"}});
    makeMod(t.path / "mods", "flat", "2.0.0", "", {"data/x.csv"});
    ModRegistry reg;
    reg.setPackageCache((t.path / "cache").string());
    reg.scan((t.path / "mods").string());
    CHECK(reg.errors().empty());
    REQUIRE(reg.find("flat") != nullptr);
    CHECK(reg.find("flat")->version.toString() == "2.0.0"); // the folder
    CHECK(reg.find("flat")->package.empty());
    REQUIRE(reg.notes().size() == 1);
    CHECK(reg.notes()[0].find("a folder wins") != std::string::npos);

    // without the folder the flat package is used
    fs::remove_all(t.path / "mods" / "flat");
    ModRegistry reg2;
    reg2.setPackageCache((t.path / "cache").string());
    reg2.scan((t.path / "mods").string());
    REQUIRE(reg2.find("flat") != nullptr);
    CHECK(readAll((fs::path(reg2.find("flat")->content_dir) / "data" / "x.csv").string()) == "zip");
}

TEST(package_refuses_unsafe_and_broken_files)
{
    TempDir t;
    const fs::path mods = t.path / "mods";
    writeZip(mods / "a_escape.mc2mod", {{"mod.ini", modIni("a")}, {"../../evil.txt", "x"}});
    writeZip(mods / "b_abs.mc2mod", {{"mod.ini", modIni("b")}, {"/etc/evil", "x"}});
    writeZip(mods / "c_drive.mc2mod", {{"mod.ini", modIni("c")}, {"C:/evil", "x"}});
    writeZip(mods / "d_backslash.mc2mod", {{"mod.ini", modIni("d")}, {"content\\..\\..\\evil", "x"}});
    writeZip(mods / "e_case.mc2mod",
             {{"mod.ini", modIni("e")}, {"content/data/A.csv", "1"}, {"content/data/a.csv", "2"}});
    writeZip(mods / "f_none.mc2mod", {{"content/data/a.csv", "1"}});
    writeZip(mods / "g_two.mc2mod", {{"x/mod.ini", modIni("g")}, {"y/mod.ini", modIni("g2")}});
    // a "zip bomb": 4 MB of zeros claiming to be 10 bytes
    writeZip(mods / "h_bomb.mc2mod", {{"mod.ini", modIni("h")}, {"content/z", std::string(4 << 20, '\0'), true, 10}});
    writeZip(mods / "i_badini.mc2mod", {{"mod.ini", "[mod]\nid = Bad Id\n"}});
    writeFile(mods / "j_garbage.mc2mod", "this is not a zip file at all, just text");
    writeZip(mods / "ok.mc2mod", {{"mod.ini", modIni("ok")}, {"content/data/a.csv", "1"}});

    ModRegistry reg;
    reg.setPackageCache((t.path / "cache").string());
    reg.scan(mods.string());
    CHECK(reg.find("ok") != nullptr);
    for (const char* id : {"a", "b", "c", "d", "e", "g", "h"})
        CHECK(reg.find(id) == nullptr);
    std::set<std::string> bad;
    for (const ModRegistry::Problem& p : reg.problems())
        bad.insert(fs::path(p.source).filename().string());
    for (const char* f : {"a_escape.mc2mod", "b_abs.mc2mod", "c_drive.mc2mod", "d_backslash.mc2mod",
                          "e_case.mc2mod", "f_none.mc2mod", "g_two.mc2mod", "h_bomb.mc2mod",
                          "i_badini.mc2mod", "j_garbage.mc2mod"}) {
        if (!bad.count(f))
            fprintf(stderr, "  not refused: %s\n", f);
        CHECK(bad.count(f) == 1);
    }
    CHECK(!fs::exists(t.path / "evil.txt"));
    CHECK(!fs::exists(t.path.parent_path() / "evil.txt"));

    // size limit
    std::vector<std::string> errors;
    PackageLimits small;
    small.max_total_size = 4;
    writeZip(mods / "big.mc2mod", {{"mod.ini", modIni("big")}, {"content/a", "123456789"}});
    CHECK(!checkPackage((mods / "big.mc2mod").string(), nullptr, nullptr, &errors, small));
}

TEST(choices_override_defaults)
{
    ModChoices c;
    std::string err;
    REQUIRE(ModChoices::parse("; comment\n[mods]\nA_mod = on\nb = off\nc = maybe\nbad id = on\n", &c, &err));
    CHECK(c.on.size() == 2);
    CHECK(c.on.at("a_mod"));
    CHECK(!c.on.at("b"));
    ModManifest m;
    m.id = "z";
    m.enabled = true;
    CHECK(c.isOn(m));
    m.id = "b";
    CHECK(!c.isOn(m));

    TempDir t;
    const std::string path = (t.path / "mods.cfg").string();
    REQUIRE(c.save(path, &err));
    ModChoices back;
    REQUIRE(ModChoices::load(path, &back, &err));
    CHECK(back.on == c.on);
    CHECK(!fs::exists(path + ".tmp"));
}

TEST(game_hook_player_mods_folder_and_choices)
{
    TempDir t;
    const fs::path user = t.path / "user";
    writeZip(user / "mods" / "blue.mc2mod",
             {{"blue/mod.ini", modIni("blue", "priority = 5\n")}, {"blue/content/data/art/menu.tga", "blue"}});
    makeMod(user / "mods", "red", "1.0.0", "", {"data/art/menu.tga"});
    makeMod(user / "mods", "needy", "1.0.0", "[dependencies]\nghost = *\n", {"data/n"}, "enabled = false\n");
    writeZip(user / "mods" / "broken.mc2mod", {{"../x", "1"}});

    // no mods.cfg: mod.ini defaults (blue and red on, needy off); blue wins
    std::string report;
    REQUIRE(gos_ModsInit(nullptr, nullptr, user.string().c_str(), &report));
    CHECK(!gos_ModsFromCommandLine());
    // the game joins with "/", Windows paths use backslashes: compare as paths
    CHECK(fs::path(gos_ModsUserFolder()).lexically_normal() == (user / "mods").lexically_normal());
    REQUIRE(gos_ModsActive());
    REQUIRE(gos_ModResolvePath("data/art/menu.tga") != nullptr);
    CHECK(readAll(gos_ModResolvePath("data/art/menu.tga")) == "blue");
    CHECK(report.find("broken.mc2mod") != std::string::npos);
    const std::vector<gos_ModInfo>& list = gos_ModsInstalled();
    REQUIRE(list.size() == 4);
    CHECK(list[0].id == "blue" && list[0].on && list[0].active);
    CHECK(list[1].id == "needy" && !list[1].on && !list[1].active);
    CHECK(list[2].id == "red" && list[2].on && list[2].active);
    CHECK(list[3].id.empty() && list[3].name == "broken.mc2mod" && !list[3].problem.empty());

    // choices: needy cannot be used (missing dependency)
    CHECK(gos_ModsCheckChoice({{"blue", false}}).empty());
    std::vector<std::string> problems = gos_ModsCheckChoice({{"needy", true}});
    REQUIRE(!problems.empty());
    CHECK(problems[0].find("ghost") != std::string::npos);

    std::string err;
    REQUIRE(gos_ModsSaveChoice({{"blue", false}}, &err));
    CHECK(readAll((user / "mods.cfg").string()).find("blue = off") != std::string::npos);
    REQUIRE(gos_ModsInit(nullptr, nullptr, user.string().c_str(), &report));
    CHECK(readAll(gos_ModResolvePath("data/art/menu.tga")) == "red:data/art/menu.tga");

    // a choice that cannot work never stops the game: it starts without mods
    REQUIRE(gos_ModsSaveChoice({{"needy", true}}, &err));
    CHECK(gos_ModsInit(nullptr, nullptr, user.string().c_str(), &report));
    CHECK(!gos_ModsActive());
    CHECK(report.find("starting without mods") != std::string::npos);
    gos_ModsShutdown();

    // the mods folder is created for the player
    const fs::path fresh = t.path / "fresh";
    fs::create_directories(fresh);
    CHECK(gos_ModsInit(nullptr, nullptr, fresh.string().c_str(), &report));
    CHECK(fs::is_directory(fresh / "mods"));
    CHECK(gos_ModsInstalled().empty());
}

TEST(game_hook_flags_translated_file_names)
{
    // game data names are ASCII and relative; translated text is not
    CHECK(!gos_IsBadGamePath("data/movies/repair.tga"));
    CHECK(!gos_IsBadGamePath(nullptr));
    CHECK(gos_IsBadGamePath("data/movies/\xe4\xbf\xae\xe7\x90\x86.tga"));
    CHECK(gos_IsBadGamePath("data\\missions\\caf\xe9.fit"));
    // the user's own folders may hold any characters
    CHECK(!gos_IsBadGamePath("/home/\xe4\xbd\xbf\xe7\x94\xa8/.local/share/x.fit"));
    CHECK(!gos_IsBadGamePath("C:\\Users\\\xe4\xbd\xbf\\save.fit"));
    CHECK(!gos_IsBadGamePath("\\\\server\\\xe4\xbd\xbf\\save.fit"));
}

// ------------------------------------------------------------ game text (F7)

namespace {

// A few names and English texts, like the resource library's table
StringLookup fakeTable()
{
    static const std::map<std::string, std::pair<unsigned, const char*>> table = {
        {"IDS_EXIT", {1, "EXIT"}},
        {"IDS_KILLS", {2, "%d of %d"}},
        {"IDS_FONT", {3, "AgencyFB11.d3f"}},
        {"IDS_NO_TEXT", {4, nullptr}},
    };
    StringLookup l;
    l.id = [](const std::string& name, unsigned* id) {
        auto it = table.find(name);
        if (it == table.end())
            return false;
        *id = it->second.first;
        return true;
    };
    l.english = [](unsigned id) -> const char* {
        for (auto& kv : table)
            if (kv.second.first == id)
                return kv.second.second;
        return nullptr;
    };
    return l;
}

} // namespace

TEST(string_checks_match_the_language_pack_checker)
{
    // tests/fixtures/string_checks.tsv: the cases check_translations.py shares
    std::ifstream f(MC2_SOURCE_DIR "/tests/fixtures/string_checks.tsv");
    REQUIRE(f.good());
    int cases = 0;
    for (std::string line; std::getline(f, line);) {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream in(line);
        std::string expect, original, text;
        std::getline(in, expect, '\t');
        std::getline(in, original, '\t');
        std::getline(in, text);
        const std::string why = checkStringText(original, text);
        const std::string got = why.empty() ? "ok"
                                : why.find("empty") != std::string::npos        ? "empty"
                                : why.find("placeholders") != std::string::npos ? "placeholders"
                                                                                : "filename";
        if (got != expect)
            fprintf(stderr, "case %s -> %s: got %s (%s)\n", original.c_str(), text.c_str(), got.c_str(), why.c_str());
        CHECK(got == expect);
        ++cases;
    }
    CHECK(cases >= 10);
}

TEST(string_file_parsing_skips_bad_entries)
{
    std::vector<std::string> problems;
    const auto entries = parseStrings("\xef\xbb\xbfIDS_EXIT\tLEAVE\r\n"
                                      "# a comment\n"
                                      "\n"
                                      "IDS_KILLS\t%d / %d\\nkills\n"
                                      "IDS_NOPE\tx\n"
                                      "IDS_KILLS\t%s\n"
                                      "IDS_FONT\t\xe5\xad\x97\xe5\x9e\x8b\n"
                                      "IDS_NO_TEXT\tx\n"
                                      "no tab here\n"
                                      "IDS_EXIT\tQUIT\n",
                                      fakeTable(), "m/strings.txt", &problems);
    REQUIRE(entries.size() == 2);
    CHECK(entries[0].name == "IDS_EXIT" && entries[0].id == 1 && entries[0].text == "QUIT"); // last wins
    CHECK(entries[0].line == 10);
    CHECK(entries[1].text == "%d / %d\nkills");
    CHECK(problems.size() == 5);
    CHECK(contains(problems, "m/strings.txt:5: IDS_NOPE is not a game text"));
    CHECK(contains(problems, "m/strings.txt:6: IDS_KILLS: placeholders [%s] differ from the English [%d, %d]"));
    CHECK(contains(problems, "m/strings.txt:7: IDS_FONT: the English text names the file"));
    CHECK(contains(problems, "m/strings.txt:8: IDS_NO_TEXT has no English text"));
    CHECK(contains(problems, "m/strings.txt:9: expected IDS_NAME<TAB>text"));
    CHECK(formatStringLine("IDS_KILLS", "a\nb") == "IDS_KILLS\ta\\nb\n");
}

TEST(string_table_knows_the_game_texts)
{
    const mc2strings::Record* exit = mc2strings::findName("IDS_MM_EXIT");
    REQUIRE(exit != nullptr);
    CHECK(std::string(exit->english) == "EXIT");
    CHECK(mc2strings::findId(exit->id) == exit);
    CHECK(mc2strings::findName("IDS_NOT_A_NAME") == nullptr);
    size_t n = 0;
    const mc2strings::Record* all = mc2strings::records(&n);
    CHECK(n > 4000);
    for (size_t i = 1; i < n; ++i)
        CHECK(strcmp(all[i - 1].name, all[i].name) < 0);
}

TEST(mods_text_files_add_up_in_load_order)
{
    TempDir t;
    makeMod(t.path, "a", "1.0.0", "", {}, "priority = 1\n");
    makeMod(t.path, "b", "1.0.0", "", {}, "priority = 2\n");
    writeFile(t.path / "a" / "content" / "localization" / "zh-TW" / "strings.txt", "IDS_EXIT\tA\n");
    writeFile(t.path / "b" / "content" / "localization" / "zh-TW" / "strings.txt", "IDS_EXIT\tB\n");
    writeFile(t.path / "b" / "content" / "localization" / "xx" / "language.ini",
              "[language]\ncode = xx\nname = Xx\n");
    std::string report;
    REQUIRE(gos_ModsInit(t.str().c_str(), nullptr, nullptr, &report));
    const std::vector<std::string> files = gos_ModFilesFor("localization/zh-TW/strings.txt");
    REQUIRE(files.size() == 2);
    CHECK(readAll(files[0]) == "IDS_EXIT\tA\n");
    CHECK(readAll(files[1]) == "IDS_EXIT\tB\n");
    CHECK(gos_ModFilesFor("localization/en/strings.txt").empty());
    const std::vector<std::string> under = gos_ModPathsUnder("localization/");
    CHECK(under.size() == 2);
    CHECK(under[0] == "localization/xx/language.ini");
    gos_ModsShutdown();
    CHECK(gos_ModFilesFor("localization/zh-TW/strings.txt").empty());
}
