// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_SHADER_H
#define MC2_MK_SHADER_H

// Shader compilation for mods (F4), the in-process equivalent of
// scripts/build_shaders.py: every .vert/.frag pair is compiled per variant
// (base, alpha_test) to SPIR-V, the two stages are linked to check their
// interface, and Metal (MSL) is produced with SPIRV-Cross. shaders.txt lists
// the sampler and uniform buffer slots the SDL3 GPU backend needs.
//
// A mod must ship a complete shaders/compiled set (shaders.txt names every
// program), so the sources are the mod's shaders/ folder over the game's.
// The sources are also what -renderer gl compiles at run time.
//
// Built only when the studio is built with MC2_MODSTUDIO_SHADERS (needs
// glslang and SPIRV-Cross); shaderCompilerAvailable() says so.

#include "mk_util.h"

namespace mc2mk {

struct ShaderBuildResult {
    int stages = 0, msl = 0;
    std::vector<std::string> errors;
    std::vector<std::string> notes;
    bool ok() const { return errors.empty() && stages > 0; }
};

bool shaderCompilerAvailable();

// `source_dirs`: searched in order for programs and #include files (the
// mod's shaders/ first, then the game's). Writes <out_dir>/shaders.txt,
// spirv/ and msl/.
ShaderBuildResult buildShaders(const std::vector<std::string>& source_dirs, const std::string& out_dir);

// Expands #include the way GameOS does (next to the including file, then the
// source directories).
bool expandIncludes(const std::string& file, const std::vector<std::string>& source_dirs, std::string* out,
                    std::string* error);

} // namespace mc2mk

#endif
