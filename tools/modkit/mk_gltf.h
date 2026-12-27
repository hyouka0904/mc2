// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_GLTF_H
#define MC2_MK_GLTF_H

// Reading glTF 2.0 files; internal to the mod kit (mk_model.cpp for models,
// mk_anim.cpp for animations).

#include "mk_image.h"
#include "mk_json.h"
#include "mk_util.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>

namespace mc2mk {

struct Mat4 {
    double m[16]; // column-major
    static Mat4 identity()
    {
        Mat4 r;
        for (int i = 0; i < 16; ++i)
            r.m[i] = (i % 5 == 0) ? 1 : 0;
        return r;
    }
    Mat4 operator*(const Mat4& b) const
    {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int rr = 0; rr < 4; ++rr) {
                double s = 0;
                for (int k = 0; k < 4; ++k)
                    s += m[k * 4 + rr] * b.m[c * 4 + k];
                r.m[c * 4 + rr] = s;
            }
        return r;
    }
    void point(const double* in, double* out) const
    {
        for (int r = 0; r < 3; ++r)
            out[r] = m[r] * in[0] + m[4 + r] * in[1] + m[8 + r] * in[2] + m[12 + r];
    }
    void dir(const double* in, double* out) const
    {
        for (int r = 0; r < 3; ++r)
            out[r] = m[r] * in[0] + m[4 + r] * in[1] + m[8 + r] * in[2];
    }
};

inline Mat4 nodeMatrix(const Json& n)
{
    Mat4 r = Mat4::identity();
    if (n["matrix"].isArray() && n["matrix"].size() == 16) {
        for (int i = 0; i < 16; ++i)
            r.m[i] = n["matrix"][i].num();
        return r;
    }
    double t[3] = {0, 0, 0}, q[4] = {0, 0, 0, 1}, s[3] = {1, 1, 1};
    for (int i = 0; i < 3; ++i) {
        t[i] = n["translation"][i].num(0);
        s[i] = n["scale"][i].num(1);
    }
    for (int i = 0; i < 4; ++i)
        q[i] = n["rotation"][i].num(i == 3 ? 1 : 0);
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double rot[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                           2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                           2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    for (int c = 0; c < 3; ++c)
        for (int rr = 0; rr < 3; ++rr)
            r.m[c * 4 + rr] = rot[c * 3 + rr] * s[c];
    r.m[12] = t[0];
    r.m[13] = t[1];
    r.m[14] = t[2];
    return r;
}

inline bool base64(const std::string& in, Bytes* out)
{
    static int8_t table[256];
    static bool ready = false;
    if (!ready) {
        memset(table, -1, sizeof(table));
        const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i)
            table[(unsigned char)a[i]] = int8_t(i);
        ready = true;
    }
    out->clear();
    uint32_t acc = 0;
    int bits = 0;
    for (unsigned char c : in) {
        if (c == '=' || c == '\n' || c == '\r')
            continue;
        if (table[c] < 0)
            return false;
        acc = (acc << 6) | uint32_t(table[c]);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out->push_back(uint8_t(acc >> bits));
        }
    }
    return true;
}

struct Gltf {
    Json j;
    std::vector<Bytes> buffers;
    std::string dir;

    bool load(const std::string& path, std::string* error)
    {
        dir = dirName(path);
        Bytes file;
        if (!readFile(path, &file, error))
            return false;
        std::string text;
        Bytes glb_bin;
        if (file.size() >= 12 && !memcmp(file.data(), "glTF", 4)) {
            Reader r(file);
            r.pos = 12;
            while (r.left() >= 8) {
                const uint32_t len = r.u32(), type = r.u32();
                if (len > r.left())
                    break;
                if (type == 0x4E4F534A) // JSON
                    text.assign(file.begin() + r.pos, file.begin() + r.pos + len);
                else if (type == 0x004E4942) // BIN
                    glb_bin.assign(file.begin() + r.pos, file.begin() + r.pos + len);
                r.pos += len;
            }
        } else {
            text.assign(file.begin(), file.end());
        }
        if (!Json::parse(text, &j, error))
            return false;
        if (j["asset"]["version"].str().compare(0, 1, "2") != 0) {
            if (error)
                *error = "glTF: only glTF 2.0 is supported";
            return false;
        }
        for (const Json& b : j["buffers"].items()) {
            Bytes data;
            const std::string uri = b["uri"].str();
            if (uri.empty()) {
                data = glb_bin;
            } else if (uri.compare(0, 5, "data:") == 0) {
                const size_t comma = uri.find(',');
                if (comma == std::string::npos || !base64(uri.substr(comma + 1), &data)) {
                    if (error)
                        *error = "glTF: bad embedded buffer";
                    return false;
                }
            } else if (!readFile(joinPath(dir, uriDecode(uri)), &data, error)) {
                return false;
            }
            buffers.push_back(std::move(data));
        }
        return true;
    }

    static std::string uriDecode(const std::string& s)
    {
        std::string o;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '%' && i + 2 < s.size()) {
                o += char(strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
                i += 2;
            } else {
                o += s[i];
            }
        }
        return o;
    }

    bool view(int index, const uint8_t** data, size_t* size, size_t* stride) const
    {
        const Json& v = j["bufferViews"][size_t(index)];
        const size_t b = size_t(v["buffer"].integer(-1));
        if (b >= buffers.size())
            return false;
        const size_t off = size_t(v["byteOffset"].num(0)), len = size_t(v["byteLength"].num(0));
        if (off + len > buffers[b].size())
            return false;
        *data = buffers[b].data() + off;
        *size = len;
        *stride = size_t(v["byteStride"].num(0));
        return true;
    }

    // Reads an accessor as doubles (normalized integers scaled to 0..1).
    bool accessor(int index, int want_comps, std::vector<double>* out) const
    {
        const Json& a = j["accessors"][size_t(index)];
        if (!a.isObject())
            return false;
        static const std::map<std::string, int> comps = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}};
        auto ci = comps.find(a["type"].str());
        if (ci == comps.end())
            return false;
        const int nc = ci->second;
        if (want_comps && nc != want_comps)
            return false;
        const int ct = a["componentType"].integer();
        const size_t csize = (ct == 5120 || ct == 5121) ? 1 : (ct == 5122 || ct == 5123) ? 2 : 4;
        const size_t count = size_t(a["count"].num(0));
        const bool norm = a["normalized"].boolean();
        out->assign(count * nc, 0.0);
        if (!a.has("bufferView"))
            return true; // all zeros (sparse not supported)
        const uint8_t* d;
        size_t size, stride;
        if (!view(a["bufferView"].integer(), &d, &size, &stride))
            return false;
        const size_t off = size_t(a["byteOffset"].num(0));
        if (!stride)
            stride = csize * nc;
        if (count && off + (count - 1) * stride + csize * nc > size)
            return false;
        for (size_t i = 0; i < count; ++i)
            for (int c = 0; c < nc; ++c) {
                const uint8_t* p = d + off + i * stride + c * csize;
                double v = 0;
                switch (ct) {
                case 5126: { float f; memcpy(&f, p, 4); v = f; break; }
                case 5125: { uint32_t u; memcpy(&u, p, 4); v = u; break; }
                case 5123: { uint16_t u; memcpy(&u, p, 2); v = norm ? u / 65535.0 : u; break; }
                case 5122: { int16_t s; memcpy(&s, p, 2); v = norm ? std::max(s / 32767.0, -1.0) : s; break; }
                case 5121: v = norm ? p[0] / 255.0 : p[0]; break;
                case 5120: v = norm ? std::max(int8_t(p[0]) / 127.0, -1.0) : int8_t(p[0]); break;
                default: return false;
                }
                (*out)[i * nc + c] = v;
            }
        return true;
    }

    // An image of the file. Pictures kept outside it are looked for at their
    // path, next to `dir` and in the folders exporters use.
    bool image(int index, Image* out, std::string* error) const
    {
        const Json& im = j["images"][size_t(index)];
        Bytes data;
        const std::string uri = uriDecode(im["uri"].str());
        if (im.has("bufferView")) {
            const uint8_t* d;
            size_t size, stride;
            if (!view(im["bufferView"].integer(), &d, &size, &stride))
                return false;
            data.assign(d, d + size);
        } else if (uri.compare(0, 5, "data:") == 0) {
            const size_t comma = uri.find(',');
            if (comma == std::string::npos || !base64(uri.substr(comma + 1), &data))
                return false;
        } else {
            std::string rel = uri;
            for (char& c : rel)
                if (c == '\\')
                    c = '/';
            const std::string name = baseName(rel);
            bool found = false;
            for (const std::string& p : {joinPath(dir, rel), rel, joinPath(dir, name), joinPath(dir, "textures/" + name),
                                         joinPath(dir, "Textures/" + name), joinPath(dir, "maps/" + name),
                                         joinPath(dir, "../textures/" + name)})
                if (!found)
                    found = readFile(p, &data);
            if (!found) {
                if (error)
                    *error = "texture " + name + " not found; put it next to the model";
                return false;
            }
        }
        return decodeAnyImage(uri.compare(0, 5, "data:") ? uri : std::string(), data, out, error);
    }
};

// Collects binary data with its views and accessors.
struct BinBuilder {
    Bytes bin;
    Json views = Json::array();
    Json accessors = Json::array();

    int add(const void* data, size_t bytes, int components_type, size_t count, const char* type, int target,
            const float* minv = nullptr, const float* maxv = nullptr, int ncomp = 0)
    {
        while (bin.size() % 4)
            bin.push_back(0);
        Json view = Json::object();
        view.set("buffer", 0);
        view.set("byteOffset", bin.size());
        view.set("byteLength", bytes);
        if (target)
            view.set("target", target);
        const uint8_t* p = static_cast<const uint8_t*>(data);
        bin.insert(bin.end(), p, p + bytes);
        views.push(view);
        Json acc = Json::object();
        acc.set("bufferView", views.size() - 1);
        acc.set("componentType", components_type);
        acc.set("count", count);
        acc.set("type", type);
        if (minv && maxv) {
            Json mn = Json::array(), mx = Json::array();
            for (int i = 0; i < ncomp; ++i) {
                mn.push(double(minv[i]));
                mx.push(double(maxv[i]));
            }
            acc.set("min", mn);
            acc.set("max", mx);
        }
        accessors.push(acc);
        return int(accessors.size() - 1);
    }
};

// Parents and world matrices of the file's nodes.
struct GltfNodes {
    std::vector<int> parent;
    std::vector<Mat4> world;

    void resolve(const Gltf& g)
    {
        const Json& nodes = g.j["nodes"];
        const size_t nn = nodes.size();
        parent.assign(nn, -1);
        world.assign(nn, Mat4::identity());
        for (size_t i = 0; i < nn; ++i)
            for (const Json& c : nodes[i]["children"].items()) {
                const int ci = c.integer(-1);
                if (ci >= 0 && size_t(ci) < nn)
                    parent[size_t(ci)] = int(i);
            }
        std::vector<int> state(nn, 0);
        std::function<void(size_t)> one = [&](size_t i) {
            if (state[i] == 2)
                return;
            if (state[i] == 1) // cycle
                parent[i] = -1;
            state[i] = 1;
            const Mat4 local = nodeMatrix(nodes[i]);
            if (parent[i] >= 0) {
                one(size_t(parent[i]));
                world[i] = parent[i] >= 0 ? world[size_t(parent[i])] * local : local;
            } else {
                world[i] = local;
            }
            state[i] = 2;
        };
        for (size_t i = 0; i < nn; ++i)
            one(i);
    }
};

// Any model file as a glTF document (mk_assimp.cpp).
bool loadModelDocument(const std::string& path, Gltf* out, std::string* error);

struct TglModel;
struct GltfImport;
struct ModelImportOptions;
bool importGltfDocument(const Gltf& g, const TglModel* original, GltfImport* out, const ModelImportOptions& options);

} // namespace mc2mk

#endif
