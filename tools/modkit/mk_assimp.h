// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_ASSIMP_H
#define MC2_MK_ASSIMP_H

// Model formats beyond glTF (F16), converted with the Assimp library through
// the glTF code in mk_model: export writes the glTF first and lets Assimp
// write the chosen format; import lets Assimp read the file and write a GLB,
// which importGltf turns into a .tgl. Built without Assimp
// (-DMC2_MODKIT_ASSIMP=OFF) only .gltf and .glb work.

#include "mk_model.h"

namespace mc2mk {

struct ModelFormat {
    std::string ext;  // ".fbx"
    std::string name; // "FBX (binary)"
    bool hierarchy;   // keeps part names, centres and parents
};

bool assimpSupported();
std::vector<ModelFormat> modelExportFormats(); // .gltf and .glb first
std::vector<ModelFormat> modelImportFormats();
bool isModelFile(const std::string& path); // any importable extension

// Writes `out_path` in the format of its extension, with the textures as PNG
// files next to it.
bool exportModel(const TglModel& model, const std::string& out_path, const TextureSource& textures,
                 std::string* error, const std::vector<NamedAnimation>& animations = {});

// Reads any importable model; see importGltf for `original` and `options`.
bool importModel(const std::string& path, const TglModel* original, GltfImport* out,
                 const ModelImportOptions* options = nullptr);

} // namespace mc2mk

#endif
