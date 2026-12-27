// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_STUDIO_PREVIEW3D_H
#define MC2_STUDIO_PREVIEW3D_H

// Model preview (F3): draws a .tgl model into an SDL texture with
// SDL_RenderGeometry (painter's algorithm, simple lighting), so it works on
// every SDL renderer without a 3D API.

#include "mk_anim.h"
#include "mk_model.h"

#include <SDL3/SDL.h>

#include <map>

namespace studio {

class ModelPreview {
public:
    ~ModelPreview();
    void setModel(SDL_Renderer* r, const mc2mk::TglModel& model, const std::map<std::string, mc2mk::Image>& textures);
    void clear();
    bool empty() const { return model_.nodes.empty(); }

    // The pose to draw (mc2mk::poseAt); empty = the rest shape.
    void setPose(const std::vector<mc2mk::PartPose>& pose) { pose_ = pose; }

    // Renders at w x h; returns the texture to show (owned by the preview).
    SDL_Texture* render(SDL_Renderer* r, int w, int h);

    float yaw = 0.6f, pitch = 0.35f, zoom = 1.0f;
    bool textured = true, wireframe = false, show_joints = false;
    bool show_helpers = false; // spotlight cones, line-of-sight and _PAB helper parts
    int highlight = -1; // node index drawn in a highlight colour

private:
    mc2mk::TglModel model_;
    std::vector<mc2mk::PartPose> pose_;
    std::vector<SDL_Texture*> textures_; // per model texture, may be null
    SDL_Texture* target_ = nullptr;
    int tw_ = 0, th_ = 0;
    float center_[3] = {0, 0, 0}, radius_ = 1;
};

} // namespace studio

#endif
