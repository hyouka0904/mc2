// SPDX-License-Identifier: GPL-3.0-only
// Model formats through Assimp (F16); see mk_assimp.h.

#include "mk_assimp.h"
#include "mk_gltf.h"

#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>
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
    const char* assimp_id; // exporter id, nullptr when import only: 3DS cuts names and
                           // moves parts, X turns the normals around, PLY and
                           // STL hold one part
    bool hierarchy;
};

const FormatRow kFormats[] = {
    {".fbx", "FBX (Maya, 3ds Max, Cinema 4D, Houdini, Unity, Unreal)", "fbx", true},
    {".dae", "Collada (SketchUp, older tools)", "collada", true},
    {".obj", "Wavefront OBJ (almost every program; no part hierarchy)", "obj", false},
    {".3ds", "3D Studio (names of 10 letters)", nullptr, true},
    {".x", "DirectX", nullptr, true},
    {".ply", "Stanford PLY (one part)", nullptr, false},
    {".stl", "STL (one part, no textures)", nullptr, false},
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

// OBJ is written here: one object for each part, positions in model space.
bool exportObj(const TglModel& model, const std::string& out_path, const TextureSource& textures, std::string* error)
{
    const std::string name = stem(out_path), dir = dirName(out_path).empty() ? "." : dirName(out_path);
    char b[200];
    std::string mtl = "# MechCommander 2 mod kit\n", obj = mtl + "mtllib " + name + ".mtl\n";
    std::vector<std::string> mat;
    for (size_t i = 0; i < model.textures.size(); ++i) {
        const std::string file = model.textures[i].fileName();
        std::string m = file;
        for (char& c : m)
            if (c == ' ')
                c = '_';
        mat.push_back(m);
        mtl += "\nnewmtl " + m + "\nKd 1 1 1\nKa 0 0 0\nKs 0 0 0\nillum 1\n";
        Image img;
        if (textures && textures(file, &img)) {
            if (!writeFile(joinPath(dir, stem(file) + ".png"), encodePng(img), error))
                return false;
            mtl += "map_Kd " + stem(file) + ".png\n";
        }
    }
    if (!model.triangleCount()) {
        if (error)
            *error = "the model has no geometry, which is all an OBJ file holds; use .gltf or .fbx";
        return false;
    }
    size_t vbase = 1, tbase = 1;
    std::map<std::string, int> names;
    for (const TglNode& n : model.nodes) {
        if (n.triangles.empty())
            continue;
        std::string id = n.id;
        for (char& c : id)
            if (c == ' ')
                c = '_';
        // the few models with two parts of one name: number them as Blender does
        const int again = names[lower(id)]++;
        snprintf(b, sizeof(b), ".%03d", again);
        obj += "o " + id + (again ? b : "") + "\n";
        for (const TglVertex& v : n.vertices) { // z is negated as in glTF; colours after the position
            snprintf(b, sizeof(b), "v %.9g %.9g %.9g %.4g %.4g %.4g\n", double(v.pos[0]) + n.center[0],
                     double(v.pos[1]) + n.center[1], -(double(v.pos[2]) + n.center[2]), ((v.argb >> 16) & 255) / 255.0,
                     ((v.argb >> 8) & 255) / 255.0, (v.argb & 255) / 255.0);
            obj += b;
        }
        for (const TglVertex& v : n.vertices) {
            snprintf(b, sizeof(b), "vn %.7g %.7g %.7g\n", v.normal[0], v.normal[1], -v.normal[2]);
            obj += b;
        }
        for (const TglTriangle& t : n.triangles)
            for (int k = 0; k < 3; ++k) {
                snprintf(b, sizeof(b), "vt %.9g %.9g\n", t.uv[k * 2], 1.0 - t.uv[k * 2 + 1]);
                obj += b;
            }
        uint32_t last = 0xFFFFFFFF;
        for (size_t t = 0; t < n.triangles.size(); ++t) {
            const TglTriangle& tr = n.triangles[t];
            if (tr.texture != last && tr.texture < mat.size())
                obj += "usemtl " + mat[tr.texture] + "\n";
            last = tr.texture;
            obj += "f";
            for (int k : {0, 2, 1}) { // reversed winding
                const size_t v = vbase + tr.v[k];
                snprintf(b, sizeof(b), " %zu/%zu/%zu", v, tbase + t * 3 + size_t(k), v);
                obj += b;
            }
            obj += "\n";
        }
        vbase += n.vertices.size();
        tbase += n.triangles.size() * 3;
    }
    return writeText(joinPath(dir, name + ".mtl"), mtl, error) && writeText(out_path, obj, error);
}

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
            if (r.assimp_id)
                v.push_back({r.ext, r.name, r.hierarchy});
    return v;
}

std::vector<ModelFormat> modelImportFormats()
{
    std::vector<ModelFormat> v = modelExportFormats();
    if (assimpSupported())
        for (const FormatRow& r : kFormats)
            if (!r.assimp_id)
                v.push_back({r.ext, r.name, r.hierarchy});
    return v;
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

namespace {

// The scene Assimp read as a glTF document for importGltfDocument.
void sceneToGltf(const aiScene& scene, Gltf* g)
{
    BinBuilder bb;
    Json root = Json::object(), asset = Json::object();
    asset.set("version", "2.0");
    root.set("asset", asset);

    Json materials = Json::array(), textures = Json::array(), images = Json::array();
    for (unsigned i = 0; i < scene.mNumMaterials; ++i) {
        const aiMaterial& am = *scene.mMaterials[i];
        aiString name, file;
        am.Get(AI_MATKEY_NAME, name);
        Json mat = Json::object(), pbr = Json::object();
        mat.set("name", std::string(name.C_Str()));
        if (am.GetTexture(aiTextureType_BASE_COLOR, 0, &file) == aiReturn_SUCCESS ||
            am.GetTexture(aiTextureType_DIFFUSE, 0, &file) == aiReturn_SUCCESS) {
            Json im = Json::object();
            const aiTexture* inside = scene.GetEmbeddedTexture(file.C_Str());
            if (inside && inside->mHeight == 0) {
                // a picture file stored in the model
                Json view = Json::object();
                while (bb.bin.size() % 4)
                    bb.bin.push_back(0);
                view.set("buffer", 0);
                view.set("byteOffset", bb.bin.size());
                view.set("byteLength", size_t(inside->mWidth));
                const uint8_t* d = reinterpret_cast<const uint8_t*>(inside->pcData);
                bb.bin.insert(bb.bin.end(), d, d + inside->mWidth);
                bb.views.push(view);
                im.set("bufferView", bb.views.size() - 1);
                std::string n = inside->mFilename.C_Str();
                for (char& c : n)
                    if (c == '\\')
                        c = '/';
                if (!n.empty() && n[0] != '*')
                    im.set("name", baseName(n));
            } else {
                // percent signs in file names are not escapes here
                std::string uri;
                for (const char* p = file.C_Str(); *p; ++p)
                    uri += *p == '%' ? std::string("%25") : std::string(1, *p == '\\' ? '/' : *p);
                im.set("uri", uri);
            }
            images.push(im);
            Json tx = Json::object(), ref = Json::object();
            tx.set("source", images.size() - 1);
            textures.push(tx);
            ref.set("index", textures.size() - 1);
            pbr.set("baseColorTexture", ref);
        }
        mat.set("pbrMetallicRoughness", pbr);
        materials.push(mat);
    }

    // one glTF primitive for each Assimp mesh
    std::vector<Json> prims(scene.mNumMeshes);
    for (unsigned i = 0; i < scene.mNumMeshes; ++i) {
        const aiMesh& am = *scene.mMeshes[i];
        if (!am.HasPositions() || !(am.mPrimitiveTypes & aiPrimitiveType_TRIANGLE))
            continue;
        const size_t nv = am.mNumVertices;
        std::vector<float> pos, nrm, uv, col;
        for (size_t v = 0; v < nv; ++v) {
            pos.insert(pos.end(), {float(am.mVertices[v].x), float(am.mVertices[v].y), float(am.mVertices[v].z)});
            if (am.HasNormals())
                nrm.insert(nrm.end(), {float(am.mNormals[v].x), float(am.mNormals[v].y), float(am.mNormals[v].z)});
            if (am.HasTextureCoords(0)) // Assimp counts v from the bottom
                uv.insert(uv.end(), {float(am.mTextureCoords[0][v].x), float(1 - am.mTextureCoords[0][v].y)});
            if (am.HasVertexColors(0))
                col.insert(col.end(), {float(am.mColors[0][v].r), float(am.mColors[0][v].g),
                                       float(am.mColors[0][v].b), float(am.mColors[0][v].a)});
        }
        std::vector<uint32_t> idx;
        for (unsigned f = 0; f < am.mNumFaces; ++f)
            if (am.mFaces[f].mNumIndices == 3)
                idx.insert(idx.end(), am.mFaces[f].mIndices, am.mFaces[f].mIndices + 3);
        if (idx.empty())
            continue;
        Json at = Json::object(), prim = Json::object();
        at.set("POSITION", bb.add(pos.data(), pos.size() * 4, 5126, nv, "VEC3", 0));
        if (!nrm.empty())
            at.set("NORMAL", bb.add(nrm.data(), nrm.size() * 4, 5126, nv, "VEC3", 0));
        if (!uv.empty())
            at.set("TEXCOORD_0", bb.add(uv.data(), uv.size() * 4, 5126, nv, "VEC2", 0));
        if (!col.empty())
            at.set("COLOR_0", bb.add(col.data(), col.size() * 4, 5126, nv, "VEC4", 0));
        prim.set("attributes", at);
        prim.set("indices", bb.add(idx.data(), idx.size() * 4, 5125, idx.size(), "SCALAR", 0));
        prim.set("material", int(am.mMaterialIndex));
        prims[i] = prim;
    }

    std::vector<Json> nodes;
    Json meshes = Json::array();
    std::function<int(const aiNode&)> add = [&](const aiNode& an) {
        const size_t self = nodes.size();
        nodes.push_back(Json());
        Json n = Json::object(), mat = Json::array(), children = Json::array(), pr = Json::array();
        n.set("name", std::string(an.mName.C_Str()));
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r)
                mat.push(double(an.mTransformation[r][c]));
        n.set("matrix", mat);
        for (unsigned i = 0; i < an.mNumMeshes; ++i) {
            if (prims[an.mMeshes[i]].isObject())
                pr.push(prims[an.mMeshes[i]]);
            if (scene.mMeshes[an.mMeshes[i]]->HasBones())
                n.set("skin", 0);
        }
        if (pr.size()) {
            Json mesh = Json::object();
            mesh.set("primitives", pr);
            meshes.push(mesh);
            n.set("mesh", meshes.size() - 1);
        }
        for (unsigned i = 0; i < an.mNumChildren; ++i)
            children.push(add(*an.mChildren[i]));
        if (children.size())
            n.set("children", children);
        for (unsigned i = 0; i < scene.mNumCameras; ++i)
            if (scene.mCameras[i]->mName == an.mName)
                n.set("camera", 0);
        for (unsigned i = 0; i < scene.mNumLights; ++i)
            if (scene.mLights[i]->mName == an.mName)
                n.set("camera", 0); // left out like a camera
        nodes[self] = n;
        return int(self);
    };
    add(*scene.mRootNode);
    Json jn = Json::array();
    for (const Json& n : nodes)
        jn.push(n);
    root.set("nodes", jn);
    Json animations = Json::array();
    for (unsigned a = 0; a < scene.mNumAnimations; ++a) {
        const aiAnimation& an = *scene.mAnimations[a];
        const double ticks = an.mTicksPerSecond > 0 ? an.mTicksPerSecond : 25;
        Json ja = Json::object(), channels = Json::array(), samplers = Json::array();
        ja.set("name", std::string(an.mName.C_Str()));
        for (unsigned c = 0; c < an.mNumChannels; ++c) {
            const aiNodeAnim& na = *an.mChannels[c];
            int target = -1;
            for (size_t i = 0; i < nodes.size() && target < 0; ++i)
                if (nodes[i]["name"].str() == na.mNodeName.C_Str())
                    target = int(i);
            if (target < 0)
                continue;
            auto channel = [&](const char* what, const std::vector<float>& times, const std::vector<float>& values,
                               const char* type) {
                if (times.empty())
                    return;
                Json s = Json::object(), ch = Json::object(), t = Json::object();
                s.set("input", bb.add(times.data(), times.size() * 4, 5126, times.size(), "SCALAR", 0));
                s.set("output", bb.add(values.data(), values.size() * 4, 5126, times.size(), type, 0));
                samplers.push(s);
                t.set("node", target);
                t.set("path", what);
                ch.set("sampler", samplers.size() - 1);
                ch.set("target", t);
                channels.push(ch);
            };
            std::vector<float> times, values;
            for (unsigned k = 0; k < na.mNumPositionKeys; ++k) {
                times.push_back(float(na.mPositionKeys[k].mTime / ticks));
                const aiVector3D& v = na.mPositionKeys[k].mValue;
                values.insert(values.end(), {float(v.x), float(v.y), float(v.z)});
            }
            channel("translation", times, values, "VEC3");
            times.clear();
            values.clear();
            for (unsigned k = 0; k < na.mNumRotationKeys; ++k) {
                times.push_back(float(na.mRotationKeys[k].mTime / ticks));
                const aiQuaternion& q = na.mRotationKeys[k].mValue;
                values.insert(values.end(), {float(q.x), float(q.y), float(q.z), float(q.w)});
            }
            channel("rotation", times, values, "VEC4");
            times.clear();
            values.clear();
            for (unsigned k = 0; k < na.mNumScalingKeys; ++k) {
                times.push_back(float(na.mScalingKeys[k].mTime / ticks));
                const aiVector3D& v = na.mScalingKeys[k].mValue;
                values.insert(values.end(), {float(v.x), float(v.y), float(v.z)});
            }
            channel("scale", times, values, "VEC3");
        }
        ja.set("channels", channels);
        ja.set("samplers", samplers);
        animations.push(ja);
    }
    if (animations.size())
        root.set("animations", animations);
    root.set("meshes", meshes);
    root.set("materials", materials);
    root.set("textures", textures);
    root.set("images", images);
    root.set("bufferViews", bb.views);
    root.set("accessors", bb.accessors);
    g->j = root;
    g->buffers.assign(1, bb.bin);
}

} // namespace

bool exportModel(const TglModel& model, const std::string& out_path, const TextureSource& textures,
                 std::string* error, const std::vector<NamedAnimation>& animations)
{
    const std::string e = extension(out_path);
    const fs::path out(out_path);
    const std::string dir = out.parent_path().empty() ? "." : out.parent_path().string();
    const std::string name = out.stem().string();
    if (e == ".gltf")
        return exportGltf(model, dir, name, textures, error, animations);
    if (e == ".glb")
        return exportGlb(model, out_path, textures, error, animations);
    const FormatRow* row = rowOf(out_path);
    if (e == ".obj")
        return exportObj(model, out_path, textures, error);
    if (!row || !row->assimp_id) {
        if (error)
            *error = out_path + ": models cannot be written in this format";
        return false;
    }
    TempDir tmp;
    if (tmp.path.empty()) {
        if (error)
            *error = "cannot create a temporary folder";
        return false;
    }
    if (!exportGltf(model, tmp.path.string(), name, textures, error, animations))
        return false;
    const fs::path gltf = tmp.path / (name + ".gltf");
    std::error_code ec;
    fs::create_directories(dir, ec);
    // the PNG textures go next to the output, where the file refers to them
    for (const auto& f : fs::directory_iterator(tmp.path, ec))
        if (f.path().extension() == ".png")
            fs::copy_file(f.path(), fs::path(dir) / f.path().filename(), fs::copy_options::overwrite_existing, ec);

    Assimp::Importer imp;
    if (!imp.ReadFile(gltf.string(), 0)) {
        if (error)
            *error = std::string("reading the glTF back: ") + imp.GetErrorString();
        return false;
    }
    // Several exporters treat the root node as the scene and lose its name,
    // so the model hangs under a node made for that.
    std::unique_ptr<aiScene> scene(imp.GetOrphanedScene());
    if (model.nodes.size() > 1 && model.findNode(scene->mRootNode->mName.C_Str()) < 0) {
        scene->mRootNode->mName.Set(kModelRootName); // the reader's own top node
    } else {
        aiNode* top = new aiNode(kModelRootName);
        top->mNumChildren = 1;
        top->mChildren = new aiNode*[1];
        top->mChildren[0] = scene->mRootNode;
        scene->mRootNode->mParent = top;
        scene->mRootNode = top;
    }
    if (!animations.empty()) { // FBX time mode 6 = 30 frames per second, the game's; editors take it over
        aiMetadata* meta = aiMetadata::Alloc(1);
        meta->Set(0, "TimeMode", int32_t(6));
        aiMetadata::Dealloc(scene->mMetaData);
        scene->mMetaData = meta;
    }
    Assimp::Exporter exp;
    if (exp.Export(scene.get(), row->assimp_id, out_path) != aiReturn_SUCCESS) {
        if (error)
            *error = std::string("writing ") + out_path + ": " + exp.GetErrorString();
        return false;
    }
    return true;
}

// Reads a file with Assimp into a glTF document.
static bool readScene(const std::string& path, Gltf* g, bool* scene_root, std::string* error)
{
    Assimp::Importer imp;
    imp.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    imp.SetPropertyBool(AI_CONFIG_IMPORT_NO_SKELETON_MESHES, true);
    imp.SetPropertyBool(AI_CONFIG_IMPORT_COLLADA_USE_COLLADA_NAMES, true); // the names people see, not the ids
    imp.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
    const aiScene* scene = imp.ReadFile(path, aiProcess_ValidateDataStructure | aiProcess_Triangulate |
                                                  aiProcess_SortByPType);
    if (!scene || !scene->mRootNode) {
        *error = path + ": " + imp.GetErrorString();
        return false;
    }
    // Assimp puts everything under one root node; when it holds no geometry
    // it is the file's scene, not a part.
    *scene_root = scene->mRootNode->mNumMeshes == 0;
    sceneToGltf(*scene, g);
    g->dir = dirName(path).empty() ? "." : dirName(path);
    return true;
}

bool loadModelDocument(const std::string& path, Gltf* out, std::string* error)
{
    const std::string e = extension(path);
    if (e == ".gltf" || e == ".glb")
        return out->load(path, error);
    bool scene_root = false;
    if (!rowOf(path)) {
        *error = path + ": unknown model format";
        return false;
    }
    return readScene(path, out, &scene_root, error);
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
    Gltf g;
    bool scene_root = false;
    std::string err;
    if (!readScene(path, &g, &scene_root, &err)) {
        out->errors.push_back(err);
        return false;
    }
    ModelImportOptions opt = options ? *options : ModelImportOptions();
    opt.flat = !row->hierarchy;
    opt.no_normals = e == ".stl" || e == ".3ds";
    opt.no_colour_alpha = e == ".obj" || e == ".ply" || e == ".dae";
    if (scene_root)
        opt.wrapper_node = g.j["nodes"][size_t(0)]["name"].str();
    return importGltfDocument(g, original, out, opt);
}

#else

bool exportModel(const TglModel& model, const std::string& out_path, const TextureSource& textures,
                 std::string* error, const std::vector<NamedAnimation>& animations)
{
    const std::string e = extension(out_path);
    const fs::path out(out_path);
    if (e == ".gltf")
        return exportGltf(model, out.parent_path().empty() ? "." : out.parent_path().string(), out.stem().string(),
                          textures, error, animations);
    if (e == ".glb")
        return exportGlb(model, out_path, textures, error, animations);
    if (e == ".obj")
        return exportObj(model, out_path, textures, error);
    if (error)
        *error = out_path + ": this build converts models to glTF (.gltf, .glb) only";
    return false;
}

bool loadModelDocument(const std::string& path, Gltf* out, std::string* error)
{
    const std::string e = extension(path);
    if (e == ".gltf" || e == ".glb")
        return out->load(path, error);
    *error = path + ": this build reads glTF (.gltf, .glb) models only";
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
