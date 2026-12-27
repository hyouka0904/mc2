// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_LINKS_H
#define MC2_MK_LINKS_H

// Which game files belong together (F16): the .ini of a 'Mech, vehicle or
// building names its model, the simpler model drawn far away, the one that
// throws the shadow and the wreck, and its animations carry its name
// (mclib/mech3d.cpp, gvactor.cpp, bdactor.cpp).

#include "mk_fst.h"

namespace mc2mk {

// The model an animation belongs to: the game puts the animation's name after
// that of the model's .ini, whose FileName0 names the model ("" when none).
std::string modelForAnimation(const std::string& agl_path, const GameFiles& game);
// The same for every animation of the game: .agl path -> .tgl path.
std::map<std::string, std::string> animationModels(const GameFiles& game);

// A model the game draws in place of another one.
struct ModelVariant {
    enum Kind { Far, Shadow, Wreck };
    std::string path;
    Kind kind = Far;
    float distance = 0; // of a far one: drawn from this far away
};
// Only the variants the game has files for.
std::vector<ModelVariant> modelVariants(const std::string& tgl_path, const GameFiles& game);

// Writes `model` (the new file of `tgl_path`) also as its far and shadow
// models into a mod, or the game would show the old shape at most camera
// distances. A variant the mod changed itself stays; `previous` is the mod's
// earlier file of `tgl_path`, to tell its copies from such changes.
bool writeVariants(const std::string& mod_dir, const std::string& tgl_path, const Bytes& model,
                   const Bytes& previous, const GameFiles& game, std::vector<ModelVariant>* written,
                   std::string* error);

} // namespace mc2mk

#endif
