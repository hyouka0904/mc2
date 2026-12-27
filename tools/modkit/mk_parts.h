// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_PARTS_H
#define MC2_MK_PARTS_H

// Matching a model made elsewhere with the original it replaces (F16): which
// part is which, and the data most file formats cannot hold.

#include "mk_model.h"

namespace mc2mk {

// Helper parts the game leaves out of a model's bounds (mclib/msl.cpp).
bool isHelperPart(const std::string& id);

// What a part is for, from its name and place in the model: "weapon point",
// "effect point", "joint", "shape"...
std::string partRole(const TglModel& model, size_t node);

struct FilePart {
    std::string name;
    bool geometry = false;
};

// For each part of the file the original part it replaces (-1 = none).
// `how` gets "same name", "mapped" or "similar name". Unknown names in the
// part map are reported in `problems`.
std::vector<int> matchParts(const std::vector<FilePart>& parts, const TglModel& original,
                            const ModelImportOptions& options, std::vector<std::string>* how,
                            std::vector<std::string>* problems);

// How alike two part names are, 0..1 ("Left_Arm_Gun.001" ~ "weapon_leftarm").
double partNameSimilarity(const std::string& a, const std::string& b);

struct LostData {
    bool colours = true; // the file had no vertex colours
    bool alpha = false;  // colours without their alpha
    bool normals = false;
    bool uv = false;
    bool textures = false;
    double tolerance = 1e-4; // how far a point may be off
    std::vector<uint32_t> same_texture; // texture -> the first with the same file
};
// Gives a part that still has the original's corners the data the file could
// not hold. A part that did not change becomes the original's part exactly.
// Returns whether it did.
bool restorePart(const TglNode& original, const LostData& lost, TglNode* part);

} // namespace mc2mk

#endif
