// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_FXSIM_H
#define MC2_MK_FXSIM_H

// Plays an effect without the game, for the Mod Studio's preview: the
// particle maths of mclib/gosfx (particlecloud, spinningcloud, cardcloud,
// shardcloud, pointcloud, shapecloud, effectcloud, card, shape, tube,
// debriscloud) in fixed steps, giving triangles in the effect's space
// (x left, y up, z forward).

#include "mk_fx.h"

#include <memory>

namespace mc2mk {

struct FxTriangle {
    float pos[3][3];
    float uv[3][2];
    float rgba[3][4];
    std::string texture; // "" = plain colour
    int blend = 0;       // FxLook::Blend
    int priority = 0;    // drawn from 0 up, over everything before
    bool point = false;  // pos[0] only: one pixel
};

class FxPlayer {
public:
    FxPlayer();
    ~FxPlayer();
    // Plays effect 0 of `lib`. `speed` moves it forward (z) as a shot flies.
    void start(const FxLibrary& lib, uint32_t random_seed = 1, float speed = 0);
    void advance(double seconds); // in steps of 1/60 s
    double time() const { return time_; }
    bool finished() const;
    // Triangles seen from `camera` (cards turn to it), relative to where the
    // effect is now.
    void draw(const float camera[3], std::vector<FxTriangle>* out) const;

    struct Node;
    struct World;

private:
    FxLibrary lib_;
    std::unique_ptr<World> world_;
    std::unique_ptr<Node> root_;
    double time_ = 0, rest_ = 0;
    float speed_ = 0;
};

} // namespace mc2mk

#endif
