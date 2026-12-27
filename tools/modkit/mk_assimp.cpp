// SPDX-License-Identifier: GPL-3.0-only
// Model formats through Assimp (F16); see mk_assimp.h.

#include "mk_assimp.h"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <system_error>

#if MC2_MODKIT_ASSIMP
#include <assimp/Exporter.hpp>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#endif

namespace fs = std::filesystem;

namespace mc2mk {

namespace {

struct FormatRow {
    const char* ext;
    const char* name;
    const char* assimp_id; // exporter id, nullptr when import only
    bool hierarchy;
};

const FormatRow kFormats[] = {
    {".fbx", "FBX (Maya, 3ds Max, Cinema 4D, Houdini, Unity, Unreal)", "fbx", true},
    {".dae", "Collada (SketchUp, older tools)", "collada", true},
    {".obj", "Wavefront OBJ (almost every program; no part hierarchy)", "obj", false},
    {".3ds", "3D Studio", "3ds", true},
    {".x", "DirectX", "x", true},
    {".ply", "Stanford PLY (one part)", "plyb", false},
    {".stl", "STL (one part, no textures)", "stlb", false},
};

// A temporary folder removed when it goes out of scope.
struct TempDir {
    fs::path path;
    TempDir()
    {
        static std::atomic<int> counter{0};
        std::error_code ec;
        for (int i = 0; i < 100 && path.empty(); ++i) {
            fs::path p = fs::temp_directory_path(ec) /
                         ("mc2mk-" + std::to_string(uintptr_t(this) & 0xFFFFFF) + "-" + std::to_string(counter++));
            if (fs::create_directories(p, ec))
                path = p;
        }
    }
    ~TempDir()
    {
        std::error_code ec;
        if (!path.empty())
            fs::remove_all(path, ec);
    }
};

const FormatRow* rowOf(const std::string& path)
{
    const std::string e = extension(path);
    for (const FormatRow& r : kFormats)
        if (e == r.ext)
            return &r;
    return nullptr;
}

} // namespace

bool assimpSupported()
{
    return MC2_MODKIT_ASSIMP + 0 != 0;
}

std::vector<ModelFormat> modelExportFormats()
{
    std::vector<ModelFormat> v = {{".gltf", "glTF 2.0 (Blender; keeps the most)", true},
                                  {".glb", "glTF 2.0 binary", true}};
    if (assimpSupported())
        for (const FormatRow& r : kFormats)
            v.push_back({r.ext, r.name, r.hierarchy});
    return v;
}

std::vector<ModelFormat> modelImportFormats()
{
    return modelExportFormats();
}

bool isModelFile(const std::string& path)
{
    const std::string e = extension(path);
    for (const ModelFormat& f : modelImportFormats())
        if (f.ext == e)
            return true;
    return false;
}

#if MC2_MODKIT_ASSIMP

bool exportModel(const TglModel& model, const std::string& out_path, const TextureSource& textures,
                 std::string* error)
{
    const std::string e = extension(out_path);
    const fs::path out(out_path);
    const std::string dir = out.parent_path().empty() ? "." : out.parent_path().string();
    const std::string name = out.stem().string();
    if (e == ".gltf")
        return exportGltf(model, dir, name, textures, error);
    TempDir tmp;
    if (tmp.path.empty()) {
        if (error)
            *error = "cannot create a temporary folder";
        return false;
    }
    if (!exportGltf(model, tmp.path.string(), name, textures, error))
        return false;
    const fs::path gltf = tmp.path / (name + ".gltf");
    std::error_code ec;
    fs::create_directories(dir, ec);
    // the PNG textures go next to the output, where the file refers to them
    if (e != ".glb")
        for (const auto& f : fs::directory_iterator(tmp.path, ec))
            if (f.path().extension() == ".png")
                fs::copy_file(f.path(), fs::path(dir) / f.path().filename(), fs::copy_options::overwrite_existing, ec);

    Assimp::Importer imp;
    const aiScene* scene = imp.ReadFile(gltf.string(), 0);
    if (!scene) {
        if (error)
            *error = std::string("reading the glTF back: ") + imp.GetErrorString();
        return false;
    }
    const char* id = "glb2";
    if (e != ".glb") {
        const FormatRow* r = rowOf(out_path);
        if (!r) {
            if (error)
                *error = out_path + ": unknown model format";
            return false;
        }
        id = r->assimp_id;
    }
    Assimp::Exporter exp;
    if (exp.Export(scene, id, out_path) != aiReturn_SUCCESS) {
        if (error)
            *error = std::string("writing ") + out_path + ": " + exp.GetErrorString();
        return false;
    }
    return true;
}

bool importModel(const std::string& path, const TglModel* original, GltfImport* out,
                 const ModelImportOptions* options)
{
    const std::string e = extension(path);
    if (e == ".gltf" || e == ".glb")
        return importGltf(path, original, out, options);
    *out = GltfImport();
    const FormatRow* row = rowOf(path);
    if (!row) {
        out->errors.push_back(path + ": unknown model format");
        return false;
    }
    Assimp::Importer imp;
    imp.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    imp.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
    const aiScene* cscene = imp.ReadFile(path, aiProcess_Triangulate | aiProcess_SortByPType);
    if (!cscene || !cscene->mRootNode) {
        out->errors.push_back(path + ": " + imp.GetErrorString());
        return false;
    }
    aiScene* scene = imp.GetOrphanedScene();
    ModelImportOptions opt = options ? *options : ModelImportOptions();
    opt.flat = !row->hierarchy;
    // Assimp puts everything under one root node; when it holds no geometry
    // it is the file's scene, not a part.
    if (scene->mRootNode->mNumMeshes == 0) {
        scene->mRootNode->mName.Set("__mc2_root__");
        opt.wrapper_node = "__mc2_root__";
    }
    TempDir tmp;
    const fs::path glb = tmp.path / "model.glb";
    Assimp::Exporter exp;
    const aiReturn r = tmp.path.empty() ? aiReturn_FAILURE : exp.Export(scene, "glb2", glb.string());
    delete scene;
    if (r != aiReturn_SUCCESS) {
        out->errors.push_back(std::string("converting ") + path + ": " + exp.GetErrorString());
        return false;
    }
    return importGltf(glb.string(), original, out, &opt);
}

#else

bool exportModel(const TglModel& model, const std::string& out_path, const TextureSource& textures,
                 std::string* error)
{
    const std::string e = extension(out_path);
    const fs::path out(out_path);
    if (e == ".gltf")
        return exportGltf(model, out.parent_path().empty() ? "." : out.parent_path().string(), out.stem().string(),
                          textures, error);
    if (error)
        *error = out_path + ": this build converts models to glTF (.gltf) only";
    return false;
}

bool importModel(const std::string& path, const TglModel* original, GltfImport* out,
                 const ModelImportOptions* options)
{
    const std::string e = extension(path);
    if (e == ".gltf" || e == ".glb")
        return importGltf(path, original, out, options);
    *out = GltfImport();
    out->errors.push_back(path + ": this build reads glTF (.gltf, .glb) models only");
    return false;
}

#endif

} // namespace mc2mk
