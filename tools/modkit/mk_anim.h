// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_ANIM_H
#define MC2_MK_ANIM_H

// Animations (F16): the game's .agl files and glTF / FBX / Collada.
//
// .agl (mclib/msl.cpp, _TG_Animation; little endian):
//   u32 0xBADDECAF, u32 track count,
//   tracks: char part[25], u32 shape id (0xFFFFFFFF), u32 frames,
//     f32 frames per second, f32 ticks per frame, u32 rotation bytes,
//     u32 position bytes, frames * quaternion {x, y, z, w},
//     frames * point {x, y, z}
// A rotation is relative to the parent part (the part's rest shape has none)
// and a position is the part's centre in its parent's space; a part without
// positions stays at its relative centre.

#include "mk_model.h"

#include <array>

namespace mc2mk {

struct AglTrack {
    std::string id;
    uint32_t shape_id = 0xFFFFFFFF;
    uint32_t frames = 0;
    float frame_rate = 30;
    float tick_rate = 160;
    std::vector<std::array<float, 4> > rot; // x, y, z, w; empty = none
    std::vector<std::array<float, 3> > pos; // empty = none
};

struct AglAnimation {
    std::vector<AglTrack> tracks;
    uint32_t frames() const { return tracks.empty() ? 0 : tracks[0].frames; }
    float frameRate() const { return tracks.empty() ? 30.0f : tracks[0].frame_rate; }
    float seconds() const;
    int findTrack(const std::string& id) const;
};

bool readAgl(const Bytes& data, AglAnimation* out, std::string* error);
Bytes writeAgl(const AglAnimation& anim);

// The model in the pose of one frame: every part's rotation (row vectors,
// 3x3) and centre in model space. For previews.
struct PartPose {
    float rot[9];
    float center[3];
};
std::vector<PartPose> poseAt(const TglModel& model, const AglAnimation& anim, uint32_t frame);

// The parts an animation moves that `model` does not have.
std::vector<std::string> missingParts(const TglModel& model, const AglAnimation& anim);

struct AnimationImport {
    AglAnimation anim;
    std::vector<std::string> errors, warnings;
    std::vector<std::string> names; // animations in the file
};

// Reads an animation from a model file (made from an export of `model`, or
// one whose parts match it, see ModelImportOptions) at the frame rate of
// `original` (30 without one). Samples that did not change keep the
// original's exact values. `name` picks one of several animations.
bool importAnimation(const std::string& path, const TglModel& model, const AglAnimation* original,
                     AnimationImport* out, const ModelImportOptions* options = nullptr,
                     const std::string& name = std::string());

} // namespace mc2mk

#endif
