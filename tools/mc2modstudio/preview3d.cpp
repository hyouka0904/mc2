// SPDX-License-Identifier: GPL-3.0-only
#include "preview3d.h"

#include "mk_parts.h"

#include <algorithm>
#include <cmath>

namespace studio {

ModelPreview::~ModelPreview()
{
    clear();
    if (target_)
        SDL_DestroyTexture(target_);
}

void ModelPreview::clear()
{
    for (SDL_Texture* t : textures_)
        if (t)
            SDL_DestroyTexture(t);
    textures_.clear();
    model_ = mc2mk::TglModel();
    pose_.clear();
    highlight = -1;
}

void ModelPreview::setModel(SDL_Renderer* r, const mc2mk::TglModel& model,
                            const std::map<std::string, mc2mk::Image>& textures)
{
    clear();
    model_ = model;
    for (const mc2mk::TglTexture& t : model_.textures) {
        SDL_Texture* tex = nullptr;
        auto it = textures.find(t.fileName());
        if (it != textures.end() && !it->second.empty()) {
            tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, it->second.w, it->second.h);
            if (tex) {
                SDL_UpdateTexture(tex, nullptr, it->second.rgba.data(), it->second.w * 4);
                SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
            }
        }
        textures_.push_back(tex);
    }
    float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    bool any = false;
    for (const mc2mk::TglNode& n : model_.nodes)
        for (const mc2mk::TglVertex& v : mc2mk::isHelperPart(n.id) ? std::vector<mc2mk::TglVertex>() : n.vertices)
            for (int k = 0; k < 3; ++k) {
                const float p = v.pos[k] + n.center[k];
                mn[k] = std::min(mn[k], p);
                mx[k] = std::max(mx[k], p);
                any = true;
            }
    if (!any)
        for (int k = 0; k < 3; ++k)
            mn[k] = mx[k] = 0;
    radius_ = 1;
    for (int k = 0; k < 3; ++k) {
        center_[k] = (mn[k] + mx[k]) * 0.5f;
        radius_ = std::max(radius_, (mx[k] - mn[k]) * 0.5f);
    }
}

namespace {
struct Tri {
    float depth;
    SDL_Vertex v[3];
    int tex;
};
} // namespace

SDL_Texture* ModelPreview::render(SDL_Renderer* r, int w, int h)
{
    w = std::max(w, 16);
    h = std::max(h, 16);
    if (!target_ || tw_ != w || th_ != h) {
        if (target_)
            SDL_DestroyTexture(target_);
        target_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
        tw_ = w;
        th_ = h;
    }
    if (!target_)
        return nullptr;
    SDL_Texture* prev = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, target_);
    SDL_SetRenderDrawColor(r, 38, 42, 50, 255);
    SDL_RenderClear(r);

    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const float dist = radius_ * 3.0f / std::max(0.05f, zoom);
    const float focal = float(std::min(w, h)) * 1.2f;
    // light from the viewer's upper left
    const float light[3] = {-0.4f, 0.8f, -0.45f};

    auto project = [&](const float* p, float* sx, float* sy2, float* depth) {
        // game space is left-handed: x right, y up, z forward
        const float x = p[0] - center_[0], y = p[1] - center_[1], z = p[2] - center_[2];
        const float x1 = cy * x - sy * z, z1 = sy * x + cy * z;
        const float y2 = cp * y - sp * z1, z2 = sp * y + cp * z1;
        const float zc = z2 + dist;
        *depth = zc;
        const float inv = focal / std::max(0.01f, zc);
        *sx = w * 0.5f + x1 * inv;
        *sy2 = h * 0.5f - y2 * inv;
        return zc > 0.01f;
    };

    const bool posed = pose_.size() == model_.nodes.size();
    // a point or direction of a part in model space
    auto turned = [&](size_t ni, const float* v, float* out) {
        for (int k = 0; k < 3; ++k)
            out[k] = posed ? v[0] * pose_[ni].rot[k] + v[1] * pose_[ni].rot[3 + k] + v[2] * pose_[ni].rot[6 + k] : v[k];
    };
    auto centre = [&](size_t ni) { return posed ? pose_[ni].center : model_.nodes[ni].center; };

    std::vector<Tri> tris;
    for (size_t ni = 0; ni < model_.nodes.size(); ++ni) {
        const mc2mk::TglNode& n = model_.nodes[ni];
        if (!show_helpers && mc2mk::isHelperPart(n.id) && int(ni) != highlight)
            continue;
        for (const mc2mk::TglTriangle& t : n.triangles) {
            Tri tri;
            float d[3];
            bool ok = true;
            for (int k = 0; k < 3; ++k) {
                const mc2mk::TglVertex& v = n.vertices[t.v[k]];
                float p[3];
                turned(ni, v.pos, p);
                for (int e = 0; e < 3; ++e)
                    p[e] += centre(ni)[e];
                ok = project(p, &tri.v[k].position.x, &tri.v[k].position.y, &d[k]) && ok;
                tri.v[k].tex_coord.x = t.uv[k * 2];
                tri.v[k].tex_coord.y = t.uv[k * 2 + 1];
            }
            if (!ok)
                continue;
            float nrm[3];
            turned(ni, t.normal, nrm);
            float lum = 0.35f + 0.65f * std::max(0.0f, nrm[0] * light[0] + nrm[1] * light[1] + nrm[2] * light[2]);
            float rr = lum, gg = lum, bb = lum;
            if (int(ni) == highlight) {
                rr = std::min(1.0f, lum + 0.4f);
                gg *= 0.7f;
                bb *= 0.4f;
            }
            const bool has_tex = textured && t.texture < textures_.size() && textures_[t.texture];
            for (SDL_Vertex& v : tri.v)
                v.color = has_tex ? SDL_FColor{rr, gg, bb, 1} : SDL_FColor{rr * 0.75f, gg * 0.8f, bb * 0.9f, 1};
            tri.tex = has_tex ? int(t.texture) : -1;
            tri.depth = (d[0] + d[1] + d[2]) / 3;
            tris.push_back(tri);
        }
    }
    std::sort(tris.begin(), tris.end(), [](const Tri& a, const Tri& b) { return a.depth > b.depth; });
    // batch consecutive triangles that share a texture
    std::vector<SDL_Vertex> batch;
    int batch_tex = -2;
    auto flush = [&]() {
        if (!batch.empty())
            SDL_RenderGeometry(r, batch_tex >= 0 ? textures_[size_t(batch_tex)] : nullptr, batch.data(),
                               int(batch.size()), nullptr, 0);
        batch.clear();
    };
    if (!wireframe || textured)
        for (const Tri& t : tris) {
            if (t.tex != batch_tex) {
                flush();
                batch_tex = t.tex;
            }
            batch.insert(batch.end(), t.v, t.v + 3);
        }
    flush();
    if (wireframe) {
        SDL_SetRenderDrawColor(r, 120, 230, 140, 255);
        for (const Tri& t : tris) {
            const SDL_FPoint pts[4] = {{t.v[0].position.x, t.v[0].position.y},
                                       {t.v[1].position.x, t.v[1].position.y},
                                       {t.v[2].position.x, t.v[2].position.y},
                                       {t.v[0].position.x, t.v[0].position.y}};
            SDL_RenderLines(r, pts, 4);
        }
    }
    if (show_joints) {
        for (size_t ni = 0; ni < model_.nodes.size(); ++ni) {
            float x, y, d;
            if (!project(centre(ni), &x, &y, &d))
                continue;
            const bool hl = int(ni) == highlight;
            SDL_SetRenderDrawColor(r, hl ? 255 : 240, hl ? 80 : 200, 40, 255);
            const SDL_FRect box = {x - 2, y - 2, 5, 5};
            SDL_RenderFillRect(r, &box);
        }
    }
    SDL_SetRenderTarget(r, prev);
    return target_;
}

} // namespace studio
