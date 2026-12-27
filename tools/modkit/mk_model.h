// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_MODEL_H
#define MC2_MK_MODEL_H

// 3D models (F3): the game's binary shapes (.tgl) and glTF 2.0 for Blender
// and other tools.
//
// .tgl (mclib/msl.cpp, tgl.cpp; little endian, structures as stored):
//   u32 0xBAFDECAF, u32 node count, u32 texture count,
//   textures: {char name[256]; u32 node index; u32 handle; u8 alpha; pad 3}
//   nodes: u32 kind (0 joint/helper, 1 shape), and for shapes
//     u32 nv, nv * {float pos[3], normal[3]; u32 argb},
//     u32 nt, nt * {u32 vertex[3], texture, flags; float uv[6], normal[3]},
//     u32 nx, nx * {u32 node index, handle; u8 alpha; pad 3};
//   then float center[3], relative center[3], char id[25], parent[25].
// Vertex positions are relative to the node's center; centers are in model
// space. Y is up and the game's coordinates are left-handed.
//
// glTF mapping: z is negated and triangle winding reversed, so models face
// +Z in Blender. Each node becomes a glTF node with its name; shape nodes
// get a mesh with one primitive per texture. What glTF cannot express (exact
// centers, render flags, face normals, original vertex numbers) is kept in
// "extras" and an "_MC2_VERTEX" attribute, so an unchanged model converts
// back to the same data. Edited models fall back to computed values.

#include "mk_image.h"
#include "mk_json.h"

#include <functional>
#include <map>

namespace mc2mk {

struct TglVertex {
    float pos[3] = {0, 0, 0};
    float normal[3] = {0, 0, 0};
    uint32_t argb = 0xFF000000;
};

struct TglTriangle {
    uint32_t v[3] = {0, 0, 0};
    uint32_t texture = 0;
    uint32_t flags = 0;
    float uv[6] = {0, 0, 0, 0, 0, 0};
    float normal[3] = {0, 0, 0};
};

struct TglTinyTexture {
    uint32_t node_index = 0xFFFFFFFF, handle = 0xFFFFFFFF;
    uint8_t alpha = 0;
};

struct TglTexture {
    std::string name; // as stored, often an artist's full path
    uint32_t node_index = 0xFFFFFFFF, handle = 0xFFFFFFFF;
    uint8_t alpha = 0;
    std::string fileName() const; // base name the game loads ("atlasrgb.tga")
};

struct TglNode {
    bool shape = false;
    float center[3] = {0, 0, 0};
    float relative[3] = {0, 0, 0};
    std::string id, parent;
    std::vector<TglVertex> vertices;
    std::vector<TglTriangle> triangles;
    std::vector<TglTinyTexture> textures;
};

struct TglModel {
    std::vector<TglTexture> textures;
    std::vector<TglNode> nodes;

    int findNode(const std::string& id) const; // case-insensitive, -1 if none
    size_t triangleCount() const;
    size_t vertexCount() const;
};

bool readTgl(const Bytes& data, TglModel* out, std::string* error);
Bytes writeTgl(const TglModel& model);

// Supplies a texture image by the name the game loads ("atlasrgb.tga");
// returns false when it is not available.
typedef std::function<bool(const std::string& file_name, Image* out)> TextureSource;

struct AglAnimation; // mk_anim.h
struct NamedAnimation {
    std::string name;
    const AglAnimation* anim;
};

// Writes <out_dir>/<name>.gltf, <name>.bin and one PNG per texture.
bool exportGltf(const TglModel& model, const std::string& out_dir, const std::string& name,
                const TextureSource& textures, std::string* error,
                const std::vector<NamedAnimation>& animations = {});

// One file: <out_path> with the buffer and textures inside.
bool exportGlb(const TglModel& model, const std::string& out_path, const TextureSource& textures,
               std::string* error, const std::vector<NamedAnimation>& animations = {});

// The scene node added on top when a model goes through other formats; never
// a part of a model.
extern const char* const kModelRootName; // "mc2_root"

struct ImportedTexture {
    std::string file_name; // "atlasrgb.tga"
    Image image;
};

// Which part of the file became which part of the game's model.
struct PartMatch {
    std::string original; // "" for a new part
    std::string role;     // of the original part, see requiredParts
    std::string file;     // "" when the file has no such part
    std::string how;      // "same name", "mapped", "similar name", "filled", "missing", "new"
};

struct GltfImport {
    TglModel model;
    std::vector<PartMatch> parts; // with an original: its parts in order, then new ones
    std::vector<std::string> file_parts; // every part name in the file
    std::vector<ImportedTexture> textures; // images found in the glTF
    std::vector<std::string> errors;       // the model must not be used
    std::vector<std::string> warnings;
};

// Options for importing a model that replaces an original (F16).
struct ModelImportOptions {
    // new part name -> original part name ("-": a new part), applied first
    std::map<std::string, std::string> part_map;
    bool auto_map = true;      // match remaining parts by similar names
    bool fill_missing = false; // missing original parts keep the original's position, without geometry
    bool fit = false;          // scale and move the model to the original's height and place
    int turn = 0;              // degrees around the vertical axis (0, 90, 180, 270)
    // Pivots of the original for matching parts: the geometry stays where it
    // is, but parts turn and move around the original's points.
    bool original_centres = false;
    // set by the format converters
    std::string wrapper_node;  // a top-level helper node to drop (its transform is kept)
    bool flat = false;         // the format has no part hierarchy (OBJ, STL, PLY): centres come from the original
    bool no_normals = false;   // normals in the file are computed, not the author's (STL, 3DS)
    bool no_colour_alpha = false; // vertex colours without transparency (OBJ, PLY, Collada)
};

// Reads .gltf (external or embedded buffers) or .glb. `original` is the game
// model being replaced, if any: its node order and texture list are kept and
// its node names are required (weapons, effects and animations use them).
// With an original, parts that still match it (same corners) get back the
// data the file format could not hold: vertex numbering, exact values,
// render flags, face normals and vertex colours.
bool importGltf(const std::string& path, const TglModel* original, GltfImport* out,
                const ModelImportOptions* options = nullptr);

// Parts an original model needs, with what each is for (weapon point, effect
// point, joint, shape), for the mapping step of a replacement model.
struct PartInfo {
    std::string id, role;
    bool shape = false;
};
std::vector<PartInfo> requiredParts(const TglModel& original);

// Writes the pictures found with an imported model as game textures into
// `dir`: sizes are made usable (fitTexture), the layout follows the game's
// own file from `original` when there is one, and a picture equal to it is
// not written. `notes` gets what was changed, `written` the file names.
typedef std::function<bool(const std::string& file_name, Bytes* tga)> OriginalTexture;
bool writeImportedTextures(const std::vector<ImportedTexture>& textures, const std::string& dir,
                           const OriginalTexture& original, std::vector<std::string>* written,
                           std::vector<std::string>* notes, std::string* error);

// Compares two models; empty when they hold the same data.
std::string diffModels(const TglModel& a, const TglModel& b, float tolerance = 1e-5f);

// The .tgl is read in preference to .ase only when it is newer; a mod must
// therefore not ship an .ase next to a converted .tgl. Returns the problems
// of a mod content folder (paths relative to it).
std::vector<std::string> checkModelFiles(const std::string& content_dir);

} // namespace mc2mk

#endif
