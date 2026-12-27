// SPDX-License-Identifier: GPL-3.0-only
// What a weapon's bolt looks like (mk_fx.h): effects.csv rows, the bolt
// packets of object2.pak and the mod files data/effects/weapon_<row>.fit.
#include "mk_fx.h"
#include "mk_fxtext.h"
#include "mk_pak.h"

#include "../../mclib/fxcheck.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace mc2mk {

// Only what changes the look: a mod file under data/effects may differ
// between the players of a LAN game, so flight speed, durations and damage
// stay in object2.pak. Keep in step with WeaponBoltType::initLook
// (code/weaponbolt.cpp).
const std::vector<FxBoltKey>& fxBoltKeys()
{
    static const std::vector<FxBoltKey> keys = {
        {"MiddleRGB", "ul"},   {"MidEdgeRGB", "ul"},  {"FrontRGB", "ul"},   {"BackRGB", "ul"},
        {"EdgeAlpha", "uc"},   {"BoltAlpha", "uc"},   {"BulgeWidth", "f"},  {"BulgeLength", "f"},
        {"ProjectileLength", "f"}, {"BeamWiggle", "f"}, {"TextureName", "st"}, {"UVAnimRate", "f"},
        {"UVRepeat", "f"},     {"UnitLength", "f"},   {"MipTexture", "b"},  {"FiringSoundFX", "l"},
        {"PointLight", "b"},   {"LightRGB", "ul"},    {"MaxRadius", "f"},   {"OutRadius", "f"},
        {"Intensity", "f"},
    };
    return keys;
}

static const char* const kEffects[] = {"Flight", "Flash", "Hit", "Miss"};

static std::string* effectSlot(FxWeapon* w, int i)
{
    std::string* s[] = {&w->flight, &w->flash, &w->hit, &w->miss};
    return s[i];
}

namespace {
struct FitLine {
    int no;
    std::string block, type, key, value;
};
} // namespace

static bool parseFit(const std::string& text, std::vector<FitLine>* out, std::string* error)
{
    std::string block;
    int no = 0;
    for (const std::string& raw : split(text, '\n')) {
        ++no;
        std::string s = raw;
        bool in_text = false;
        for (size_t i = 0; i + 1 < s.size(); ++i) {
            if (s[i] == '"')
                in_text = !in_text;
            if (!in_text && s[i] == '/' && s[i + 1] == '/') {
                s.resize(i);
                break;
            }
        }
        s = trim(s);
        if (s.empty() || lower(s) == "fitini" || lower(s) == "fitend")
            continue;
        if (s[0] == '[') {
            block = trim(s.substr(1, s.find(']') == std::string::npos ? std::string::npos : s.find(']') - 1));
            continue;
        }
        const size_t eq = s.find('=');
        const std::vector<std::string> w = fxWords(s.substr(0, eq));
        if (eq == std::string::npos || w.size() != 2) {
            if (error)
                *error = "line " + std::to_string(no) + ": write type Name = value";
            return false;
        }
        std::string v = trim(s.substr(eq + 1));
        if (v.size() >= 2 && v[0] == '"' && v.back() == '"')
            v = v.substr(1, v.size() - 2);
        out->push_back({no, block, w[0], w[1], v});
    }
    return true;
}

static std::string hexColour(uint32_t v)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "0x%06x", v & 0xFFFFFF);
    return buf;
}

bool readFxWeapons(const Bytes& csv, const Bytes& pak, std::vector<FxWeapon>* out, std::string* error)
{
    std::vector<PakPacket> packets;
    if (!pak.empty() && !readPak(pak, &packets, error))
        return false;
    const std::vector<std::string> lines = split(std::string(csv.begin(), csv.end()), '\n');
    out->clear();
    for (size_t i = 1; i < lines.size(); ++i) {
        if (trim(lines[i]).empty())
            continue;
        std::vector<std::string> c = split(trim(lines[i]), ',');
        c.resize(7);
        FxWeapon w;
        w.row = int(i) - 1; // the game counts lines, not the first column
        w.flight = trim(c[1]);
        w.flash = trim(c[2]);
        w.hit = trim(c[3]);
        w.object = atoi(c[4].c_str());
        w.miss = trim(c[5]);
        w.label = trim(c[6]);
        if (w.object > 0 && size_t(w.object) < packets.size()) {
            const Bytes& p = packets[size_t(w.object)].data;
            std::vector<FitLine> fit;
            parseFit(std::string(p.begin(), p.end()), &fit, nullptr);
            for (const FitLine& l : fit) {
                w.beam = w.beam || lower(l.block) == "beamprojectiledata";
                if (lower(l.block) != "beamprojectiledata" && lower(l.block) != "boltprojectiledata")
                    continue;
                for (const FxBoltKey& k : fxBoltKeys()) {
                    if (lower(k.name) != lower(l.key))
                        continue;
                    if (!strcmp(k.type, "ul")) {
                        uint32_t v = uint32_t(strtoul(l.value.c_str(), nullptr, 0));
                        if (!w.beam) // stored as blue, green, red
                            v = (v & 0xFF) << 16 | (v & 0xFF00) | (v >> 16 & 0xFF);
                        w.look[k.name] = hexColour(v);
                    } else {
                        w.look[k.name] = l.value;
                    }
                }
            }
        }
        out->push_back(w);
    }
    return true;
}

std::string writeFxWeapon(const FxWeapon& w, const FxWeapon& original)
{
    std::string s = "FITini\n\n// " + (w.label.empty() ? "row " + std::to_string(w.row) : w.label) +
                    ": row " + std::to_string(w.row) +
                    " of data/objects/effects.csv. Settings left out keep the game's value.\n";
    std::string effects;
    FxWeapon a = w, b = original;
    for (int i = 0; i < 4; ++i)
        if (*effectSlot(&a, i) != *effectSlot(&b, i))
            effects += std::string("st ") + kEffects[i] + " = \"" + *effectSlot(&a, i) + "\"\n";
    if (!effects.empty())
        s += "\n[Effects]\n" + effects;
    std::string look;
    for (const FxBoltKey& k : fxBoltKeys()) {
        auto it = w.look.find(k.name);
        auto was = original.look.find(k.name);
        if (it == w.look.end() || (was != original.look.end() && was->second == it->second))
            continue;
        const std::string q = strcmp(k.type, "st") ? "" : "\"";
        look += std::string(k.type) + " " + k.name + " = " + q + it->second + q + "\n";
    }
    if (!look.empty())
        s += "\n[Look]\n" + look;
    return s + "\nFITend\n";
}

bool applyFxWeapon(const std::string& fit, FxWeapon* w, std::string* error)
{
    std::vector<FitLine> lines;
    if (lower(trim(fit)).compare(0, 6, "fitini") != 0) {
        if (error)
            *error = "the first line must be FITini";
        return false;
    }
    if (!parseFit(fit, &lines, error))
        return false;
    for (const FitLine& l : lines) {
        bool known = false;
        std::string want;
        if (lower(l.block) == "effects")
            for (int i = 0; i < 4; ++i)
                if (lower(l.key) == lower(kEffects[i])) {
                    *effectSlot(w, i) = l.value;
                    known = l.value.size() < 50;
                    want = "st";
                }
        if (lower(l.block) == "look")
            for (const FxBoltKey& k : fxBoltKeys())
                if (lower(l.key) == lower(k.name)) {
                    w->look[k.name] = l.value;
                    known = true;
                    want = k.type;
                    float f = 0;
                    if (!strcmp(k.type, "ul") || !strcmp(k.type, "uc") || !strcmp(k.type, "l")) {
                        uint32_t v = 0;
                        known = fxParseUint(l.value, &v) && (strcmp(k.type, "uc") || v < 256);
                    } else if (!strcmp(k.type, "f")) {
                        known = fxParseNumber(l.value, &f);
                    }
                }
        if (known && l.type == want)
            continue;
        if (error)
            *error = "line " + std::to_string(l.no) + ": " +
                     (want.empty() ? "unknown setting " + l.key + " in [" + l.block + "]"
                                   : "write " + want + " " + l.key + " = value");
        return false;
    }
    return true;
}

// ------------------------------------------------------------- game and mod

bool FxGame::load(const GameFiles& game, std::string* error)
{
    Bytes fx, csv, pak;
    if (!game.read("data/effects/mc2.fx", &fx, error) || !readFx(fx, &lib, error) ||
        !game.read("data/objects/effects.csv", &csv, error))
        return false;
    if (!game.read("data/objects/object2.pak", &pak, nullptr))
        pak.clear();
    if (!readFxWeapons(csv, pak, &weapons, error))
        return false;
    named.clear();
    for (const FxWeapon& w : weapons)
        for (const std::string& s : {w.flight, w.flash, w.hit, w.miss})
            if (lib.find(s) >= 0)
                named.insert(lib.effects[size_t(lib.find(s))].name);
    // buildings and vehicles name what plays when they are destroyed
    for (const auto& file : game.files()) {
        const std::string& path = file.first;
        Bytes ini;
        std::vector<FitLine> fit;
        if (path.compare(0, 9, "data/tgl/") != 0 || extension(path) != ".ini" || !game.read(path, &ini, nullptr))
            continue;
        const std::string text(ini.begin(), ini.end());
        if (lower(text).find("destructeffect") == std::string::npos)
            continue;
        parseFit(text, &fit, nullptr);
        for (const FitLine& l : fit)
            if (lower(l.block) == "tgldestructeffect" && lower(l.key) == "filename" && lib.find(l.value) >= 0)
                named.insert(lib.effects[size_t(lib.find(l.value))].name);
    }
    return true;
}

int FxGame::weapon(const std::string& text) const
{
    uint32_t row = 0;
    if (fxParseUint(text, &row)) {
        for (size_t i = 0; i < weapons.size(); ++i)
            if (weapons[i].row == int(row))
                return int(i);
        return -1;
    }
    int found = -1;
    for (size_t i = 0; i < weapons.size(); ++i) {
        if (lower(weapons[i].label) == lower(text))
            return int(i);
        if (lower(weapons[i].label).find(lower(text)) != std::string::npos)
            found = found == -1 ? int(i) : -2;
    }
    return found;
}

TextureSource fxTextures(const GameFiles* game, const std::string& mod_dir)
{
    return [game, mod_dir](const std::string& name, Image* out) {
        const std::string path = "data/tgl/128/" + lower(name);
        Bytes b;
        if (!mod_dir.empty() && readFile(joinPath(joinPath(mod_dir, "content"), path), &b))
            return decodeTga(b, out, nullptr, nullptr);
        return game && game->read(path, &b, nullptr) && decodeTga(b, out, nullptr, nullptr);
    };
}

std::string fxFileName(const std::string& effect)
{
    std::string r;
    for (unsigned char c : lower(effect))
        r += isalnum(c) || c == '_' || c == '-' ? char(c) : '_';
    return "data/effects/" + (r == "mc2" ? std::string("mc2_effect") : r) + ".fx";
}

bool writeFxToMod(const FxImport& fx, const std::string& mod_dir, std::vector<std::string>* files, std::string* error)
{
    const std::string content = joinPath(mod_dir, "content"), path = fxFileName(fx.lib.effects[0].name);
    const Bytes data = writeFx(fx.lib);
    std::string why;
    if (!fxLibraryOk(data.data(), data.size(), &why)) { // the game would skip it
        if (error)
            *error = path + ": " + why;
        return false;
    }
    for (const ImportedTexture& t : fx.textures) {
        const std::string p = "data/tgl/128/" + t.file_name;
        if (!writeFile(joinPath(content, p), encodeTga(t.image), error))
            return false;
        if (files)
            files->push_back(p);
    }
    if (files)
        files->push_back(path);
    return writeFile(joinPath(content, path), data, error);
}

static std::string weaponPath(const std::string& mod_dir, int row)
{
    return joinPath(joinPath(mod_dir, "content"), "data/effects/weapon_" + std::to_string(row) + ".fit");
}

bool readModWeapon(const std::string& mod_dir, FxWeapon* w, std::string* error)
{
    std::string text;
    const std::string path = weaponPath(mod_dir, w->row);
    std::error_code ec;
    if (!std::filesystem::exists(std::filesystem::u8path(path), ec))
        return true;
    return readText(path, &text, error) && applyFxWeapon(text, w, error);
}

bool writeModWeapon(const std::string& mod_dir, const FxWeapon& w, const FxWeapon& original, std::string* error)
{
    const std::string path = weaponPath(mod_dir, w.row), text = writeFxWeapon(w, original);
    if (text.find('[') == std::string::npos) { // nothing changed any more
        std::error_code ec;
        std::filesystem::remove(std::filesystem::u8path(path), ec);
        return true;
    }
    FxWeapon check = original;
    return applyFxWeapon(text, &check, error) && writeText(path, text, error);
}

} // namespace mc2mk
