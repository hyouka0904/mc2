// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_FX_H
#define MC2_MK_FX_H

// Effects (F17): the game's effect library data/effects/mc2.fx (gosFX,
// mclib/gosfx/*.cpp) and an editable form of it.
//
// .fx layout (little endian): u32 'GFX#', u32 version (17), u32 count, then
// the effects. An effect refers to others by their number: "events" start
// another effect at a point of its life, an effect cloud starts one for each
// particle. In mc2.fx every effect has at most one parent, so it is a forest:
// groups (Weapon_Effects), the effects the game asks for by name (PPC_Hit)
// and their parts (Glow, Smoke...).
//
// Editable form, one folder per effect:
//   effect.txt   one [section] per part, the effect itself first; settings as
//                "name = value", see fxFields() and FxCurve for the values
//   *.png        the textures it uses
//   *.glb        the shapes of its shape, shape cloud and debris parts
// Values are written so that they read back to the same bits.
//
// In a mod an effect is content/data/effects/<name>.fx: a library with only
// that effect (first) and its parts. The game puts it in place of its own
// effect of that name, or adds it (mclib/fxoverride.cpp).

#include "mk_fst.h"
#include "mk_model.h"
#include "mk_util.h"

#include <functional>
#include <map>
#include <set>

namespace mc2mk {

enum class FxKind {
    Group = 0, // only starts other effects
    ParticleCloud, Points, SpinningCloud, Shards, Perts, Cards, Shapes, Effects,
    Singleton, Card, Shape, Tube, Debris, Light,
    Count
};
const char* fxKindName(FxKind k); // "cards"

// A value over an effect's or particle's life (0..1), as gosFX stores it.
//   Constant  v[0]
//   Line      v[0] + v[1] t
//   Cubic     v[0] + v[1] t + v[2] t^2 + v[3] t^3
//   Keys      (time, slope, value) per key, straight from each key on
// Text: "5"; "1>0" from start to end; "poly 1 0.5 -2 0.1";
// "keys 0:1 0.5:0.8 end:0" points joined by straight lines ("0.5:0.8/2" with
// its own slope).
struct FxCurve {
    char type = 'C'; // C, L, S or X
    std::vector<float> v;
    float at(float t) const;
};

struct FxField {
    FxCurve age, seed;    // value = age(life) * seed(random 0..1) when seeded
    uint8_t seeded = 0;
    uint32_t i = 0;       // int, bool (as stored), effect number
    float f[3] = {0, 0, 0};
    std::string s;
    float at(float t, float random) const { return age.at(t) * (seeded ? seed.at(random) : 1.0f); }
};

struct FxFieldDef {
    const char* name;
    // curves: age type and seed type (0 = no random part);
    // otherwise I int, B bool, F float, V vector, T text, E effect, G shape, D debris
    char type, seed;
    const char* help;
};
// The settings of a kind after the common ones, in file order.
const std::vector<FxFieldDef>& fxFields(FxKind k);

// Drawing state (MLRState): render, render delta, render permission,
// process, process delta, process permission; texture name and instance.
struct FxLook {
    uint32_t w[6] = {0, 0, 0xFFFFFFFF, 0, 0, 0xFFFFFFFF};
    std::string texture;
    uint32_t instance = 0;
    enum Blend { Off = 0, Add = 1, AlphaAdd = 2, AddKeep = 3, Alpha = 4, Premultiplied = 5 };
    bool textured() const { return (w[0] & 0x3FFF) != 0; }
    int blend() const { return int((w[0] >> 14) & 7); }
};

struct FxMesh { // MLR_I_L_TMesh: lit, coloured triangles
    std::vector<float> pos, uv, normal; // 3, 2, 3 per vertex
    std::vector<uint32_t> argb;
    std::vector<uint16_t> index;
    FxLook look;
};
struct FxPiece { // of a debris cloud; other shapes have one
    float position[3] = {0, 0, 0}, center[3] = {0, 0, 0}, radius = 0;
    std::vector<FxMesh> meshes;
};

struct FxEvent {
    float time = 0;     // 0..1 of the parent's life
    uint32_t flags = 0; // bits 2-3: 0 moves with the parent, 4 and 8 stay in the world, 12 as the parent
    uint32_t effect = 0;
    float matrix[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; // columns; x, y, z at 3, 7, 11
};

struct FxEffect {
    FxKind kind = FxKind::Group;
    std::string name;
    std::vector<FxEvent> events;
    FxCurve life, seed_min, seed_max;
    FxLook look;
    std::vector<FxField> fields; // as fxFields(kind)
    std::vector<FxPiece> pieces;

    FxEffect() : FxEffect(FxKind::Group) {}
    explicit FxEffect(FxKind k); // usable defaults
    const FxField* field(const char* name) const;
    FxField* field(const char* name) { return const_cast<FxField*>(static_cast<const FxEffect*>(this)->field(name)); }
    std::vector<uint32_t> children() const; // effects it starts
};

struct FxLibrary {
    std::vector<FxEffect> effects;
    int find(const std::string& name) const; // as the game: the first of that name, ignoring case; -1
    std::vector<int> parents() const;        // -1 for effects nothing starts
};

bool readFx(const Bytes& data, FxLibrary* out, std::string* error);
Bytes writeFx(const FxLibrary& lib);

// An effect with everything it starts, as a library of its own (effect 0).
FxLibrary fxSubtree(const FxLibrary& lib, int index);

// One effect <-> its folder. `textures` gives the game's pictures (may be
// empty). `game` resolves "@Name" references to effects outside the folder.
bool exportFx(const FxLibrary& lib, int index, const std::string& dir, const TextureSource& textures,
              std::string* error);
struct FxImport {
    FxLibrary lib;                         // effect 0 is the folder's effect
    std::vector<ImportedTexture> textures; // pictures to write to data/tgl/128 ("fx_x.tga")
    std::vector<std::string> notes;
};
// Pictures in the folder that differ from the game's become new textures of
// this effect alone, unless `replace_textures`.
bool importFx(const std::string& dir, const FxLibrary* game, const TextureSource& textures, bool replace_textures,
              FxImport* out, std::string* error);

// The whole library: <dir>/library.txt (the order) and one folder per effect
// the game asks for (`named`, any case) and per group above them.
bool unpackFx(const FxLibrary& lib, const std::string& dir, const std::set<std::string>& named,
              const TextureSource& textures, std::string* error);
bool packFx(const std::string& dir, FxLibrary* out, std::string* error);

// Every curve of an effect and its parts as a table for a spreadsheet:
// part, setting, over (life / random), time, value, slope. Applying changes
// only curves whose rows differ from the exported ones.
std::string fxCurvesCsv(const FxLibrary& lib);
bool applyFxCurvesCsv(const std::string& csv, FxLibrary* lib, std::vector<std::string>* changed, std::string* error);
// The same on a folder (effect.txt is rewritten).
bool exportFxCurves(const std::string& dir, const std::string& csv_path, std::string* error);
bool importFxCurves(const std::string& csv_path, const std::string& dir, std::vector<std::string>* changed,
                    std::string* error);

std::string fxCurveText(const FxCurve& c);
bool parseFxCurve(const std::string& text, char type, FxCurve* out, std::string* error);

// A picture sequence (one picture per frame) or a sheet as an effect: one
// card that always faces the camera and plays the frames once.
struct FxSequenceOptions {
    std::string name = "New_Effect";
    int columns = 0, rows = 0; // of a sheet; 0 = one picture per file
    int frames = 0;            // used cells of the sheet, 0 = all
    float seconds = 0;         // 0 = frames / fps
    float fps = 30;
    float height = 30;         // of the picture in the game's units
    float up = 0;              // centre above the effect's point
    bool additive = false;     // add the picture's light (flames on black)
    int max_size = 1024;       // of the texture
};
bool fxFromSequence(const std::vector<std::string>& pictures, const FxSequenceOptions& options, FxImport* out,
                    std::string* error);

// What an effects.csv row plays and how its bolt looks:
// content/data/effects/weapon_<row>.fit, read by mclib/fxoverride.cpp.
struct FxWeapon {
    int row = 0;
    std::string label;   // "Medium Laser"
    std::string flight, flash, hit, miss;
    int object = 0;      // object2.pak packet of the bolt
    std::map<std::string, std::string> look; // MiddleRGB -> "0xff0000", see fxBoltKeys()
    bool beam = false;
};
struct FxBoltKey {
    const char* name;
    const char* type; // FIT type prefix: ul, uc, f, st, b
};
const std::vector<FxBoltKey>& fxBoltKeys();
bool readFxWeapons(const Bytes& effects_csv, const Bytes& object2_pak, std::vector<FxWeapon>* out, std::string* error);
// Only the settings that differ from `original` are written.
std::string writeFxWeapon(const FxWeapon& w, const FxWeapon& original);
bool applyFxWeapon(const std::string& fit, FxWeapon* w, std::string* error);

// The game's effects, what names them and what the weapons play.
struct FxGame {
    FxLibrary lib;
    std::vector<FxWeapon> weapons;
    std::set<std::string> named; // effects the game asks for by name
    bool load(const GameFiles& game, std::string* error);
    // by row number or part of the name (-1 none, -2 several)
    int weapon(const std::string& text) const;
};
TextureSource fxTextures(const GameFiles* game, const std::string& mod_dir); // data/tgl/128, the mod's first
std::string fxFileName(const std::string& effect); // "PPC_Hit" -> "data/effects/ppc_hit.fx"
// Writes the effect and its new pictures into a mod; `files` gets the paths.
bool writeFxToMod(const FxImport& fx, const std::string& mod_dir, std::vector<std::string>* files, std::string* error);
// The weapon as the mod has it now, and saving it (an unchanged one has no file).
bool readModWeapon(const std::string& mod_dir, FxWeapon* w, std::string* error);
bool writeModWeapon(const std::string& mod_dir, const FxWeapon& w, const FxWeapon& original, std::string* error);

// Problems of a mod's data/effects files; empty when they can be used.
std::vector<std::string> checkFxFiles(const std::string& content_dir);

} // namespace mc2mk

#endif
