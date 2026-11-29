// SPDX-License-Identifier: GPL-3.0-only
#include "mk_shader.h"

#include <algorithm>
#include <filesystem>
#include <regex>
#include <map>
#include <set>

#if MC2_MODKIT_SHADERS
#include <glslang/Include/glslang_c_interface.h>
#include <glslang/Public/resource_limits_c.h>
#include <spirv_cross_c.h>
#endif

namespace fs = std::filesystem;

namespace mc2mk {

static bool exists(const std::string& p)
{
    std::error_code ec;
    return fs::is_regular_file(p, ec);
}

static bool expandRec(const std::string& file, const std::vector<std::string>& dirs, std::set<std::string>& seen,
                      std::string* out, std::string* error)
{
    if (seen.count(file)) {
        if (error)
            *error = "recursive #include of " + file;
        return false;
    }
    std::string text;
    if (!readText(file, &text, error))
        return false;
    static const std::regex inc(R"(^\s*#include\s*[<"]([^>"]+)[>"])");
    seen.insert(file);
    for (const std::string& line : split(text, '\n')) {
        std::smatch m;
        if (std::regex_search(line, m, inc)) {
            std::string target = joinPath(dirName(file), m[1]);
            for (size_t i = 0; !exists(target) && i < dirs.size(); ++i)
                target = joinPath(dirs[i], m[1]);
            if (!exists(target)) {
                if (error)
                    *error = file + ": cannot find #include \"" + std::string(m[1]) + "\"";
                return false;
            }
            std::string sub;
            if (!expandRec(target, dirs, seen, &sub, error))
                return false;
            *out += sub;
            if (!sub.empty() && sub.back() != '\n')
                *out += '\n';
        } else {
            *out += line;
            *out += '\n';
        }
    }
    seen.erase(file);
    return true;
}

bool expandIncludes(const std::string& file, const std::vector<std::string>& dirs, std::string* out,
                    std::string* error)
{
    std::set<std::string> seen;
    out->clear();
    return expandRec(file, dirs, seen, out, error);
}

#if MC2_MODKIT_SHADERS

bool shaderCompilerAvailable()
{
    return true;
}

namespace {

// Must match struct gos_render::PerDraw (render/shader_params.h, std140)
const size_t kPerDrawSize = 384;

struct GlslangProcess {
    GlslangProcess() { glslang_initialize_process(); }
    ~GlslangProcess() { glslang_finalize_process(); }
};

glslang_shader_t* compileStage(glslang_stage_t stage, const std::string& code, std::string* log)
{
    glslang_input_t in = {};
    in.language = GLSLANG_SOURCE_GLSL;
    in.stage = stage;
    in.client = GLSLANG_CLIENT_VULKAN;
    in.client_version = GLSLANG_TARGET_VULKAN_1_0;
    in.target_language = GLSLANG_TARGET_SPV;
    in.target_language_version = GLSLANG_TARGET_SPV_1_0;
    in.code = code.c_str();
    in.default_version = 450;
    in.default_profile = GLSLANG_NO_PROFILE;
    in.messages = (glslang_messages_t)(GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT);
    in.resource = glslang_default_resource();
    glslang_shader_t* sh = glslang_shader_create(&in);
    if (!glslang_shader_preprocess(sh, &in) || !glslang_shader_parse(sh, &in)) {
        *log = std::string(glslang_shader_get_info_log(sh)) + glslang_shader_get_info_debug_log(sh);
        glslang_shader_delete(sh);
        return nullptr;
    }
    return sh;
}

struct Reflection {
    unsigned samplers = 0, ubos = 0;
    std::string per_draw_error;
};

bool reflectAndMsl(const std::vector<uint32_t>& spv, Reflection* refl, std::string* msl, std::string* error)
{
    spvc_context ctx = nullptr;
    if (spvc_context_create(&ctx) != SPVC_SUCCESS) {
        *error = "SPIRV-Cross: no context";
        return false;
    }
    bool ok = false;
    spvc_parsed_ir ir = nullptr;
    spvc_compiler comp = nullptr;
    if (spvc_context_parse_spirv(ctx, spv.data(), spv.size(), &ir) == SPVC_SUCCESS &&
        spvc_context_create_compiler(ctx, SPVC_BACKEND_MSL, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &comp) ==
            SPVC_SUCCESS) {
        spvc_resources res = nullptr;
        spvc_compiler_create_shader_resources(comp, &res);
        const spvc_reflected_resource* list = nullptr;
        size_t count = 0;
        // slots, not counts: SDL GPU binds slot i at binding i
        spvc_resources_get_resource_list_for_type(res, SPVC_RESOURCE_TYPE_SAMPLED_IMAGE, &list, &count);
        for (size_t i = 0; i < count; ++i)
            refl->samplers =
                std::max(refl->samplers, 1 + spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding));
        spvc_resources_get_resource_list_for_type(res, SPVC_RESOURCE_TYPE_UNIFORM_BUFFER, &list, &count);
        for (size_t i = 0; i < count; ++i) {
            refl->ubos = std::max(refl->ubos, 1 + spvc_compiler_get_decoration(comp, list[i].id, SpvDecorationBinding));
            const char* name = spvc_compiler_get_name(comp, list[i].base_type_id);
            if (name && std::string(name) == "PerDraw") {
                size_t size = 0;
                spvc_compiler_get_declared_struct_size(comp, spvc_compiler_get_type_handle(comp, list[i].base_type_id),
                                                       &size);
                if (size != kPerDrawSize)
                    refl->per_draw_error = "PerDraw is " + std::to_string(size) + " bytes, expected " +
                                           std::to_string(kPerDrawSize) + " (render/shader_params.h)";
            }
        }
        spvc_compiler_options opts = nullptr;
        spvc_compiler_create_compiler_options(comp, &opts);
        spvc_compiler_options_set_uint(opts, SPVC_COMPILER_OPTION_MSL_VERSION, 20000);
        spvc_compiler_install_compiler_options(comp, opts);
        const char* src = nullptr;
        if (spvc_compiler_compile(comp, &src) == SPVC_SUCCESS && src) {
            *msl = src;
            ok = true;
        }
    }
    if (!ok)
        *error = std::string("SPIRV-Cross: ") + spvc_context_get_last_error_string(ctx);
    spvc_context_destroy(ctx);
    return ok;
}

} // namespace

ShaderBuildResult buildShaders(const std::vector<std::string>& dirs, const std::string& out_dir)
{
    static GlslangProcess process;
    ShaderBuildResult r;
    // programs: every .vert with a .frag, first directory wins
    std::map<std::string, std::string> vert, frag;
    for (const std::string& d : dirs) {
        std::error_code ec;
        for (const auto& de : fs::directory_iterator(d, ec)) {
            const std::string p = de.path().string();
            if (endsWith(p, ".vert") && !vert.count(stem(p)))
                vert[stem(p)] = p;
            else if (endsWith(p, ".frag") && !frag.count(stem(p)))
                frag[stem(p)] = p;
        }
    }
    if (vert.empty()) {
        r.errors.push_back("no shader programs (.vert/.frag) found");
        return r;
    }
    static const std::pair<const char*, const char*> variants[] = {{"base", ""}, {"alpha_test", "ALPHA_TEST"}};
    std::string manifest;
    for (const auto& prog : vert) {
        auto f = frag.find(prog.first);
        if (f == frag.end()) {
            r.errors.push_back(prog.first + ": no matching .frag");
            continue;
        }
        for (const auto& var : variants) {
            const std::string base = prog.first + "." + var.first;
            glslang_program_t* linked = glslang_program_create();
            std::vector<glslang_shader_t*> shaders;
            bool stage_ok = true;
            struct StageOut {
                const char* ext;
                const char* name;
                glslang_stage_t stage;
                std::string path;
            } stages[] = {{"vert", "vertex", GLSLANG_STAGE_VERTEX, prog.second},
                          {"frag", "fragment", GLSLANG_STAGE_FRAGMENT, f->second}};
            for (StageOut& st : stages) {
                std::string body, err, log;
                if (!expandIncludes(st.path, dirs, &body, &err)) {
                    r.errors.push_back(err);
                    stage_ok = false;
                    continue;
                }
                std::string code = "#version 450\n#define ";
                code += st.stage == GLSLANG_STAGE_VERTEX ? "GOS_VERTEX_SHADER\n" : "GOS_FRAGMENT_SHADER\n";
                if (*var.second)
                    code += std::string("#define ") + var.second + " 1\n";
                code += body;
                glslang_shader_t* sh = compileStage(st.stage, code, &log);
                if (!sh) {
                    r.errors.push_back(base + " (" + st.name + "): compile failed:\n" + trim(log));
                    stage_ok = false;
                    continue;
                }
                // a program of its own to produce this stage's SPIR-V
                glslang_program_t* single = glslang_program_create();
                glslang_program_add_shader(single, sh);
                if (!glslang_program_link(single, GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT)) {
                    r.errors.push_back(base + " (" + st.name + "): " + trim(glslang_program_get_info_log(single)));
                    glslang_program_delete(single);
                    glslang_shader_delete(sh);
                    stage_ok = false;
                    continue;
                }
                glslang_program_SPIRV_generate(single, st.stage);
                std::vector<uint32_t> spv(glslang_program_SPIRV_get_size(single));
                glslang_program_SPIRV_get(single, spv.data());
                if (const char* msg = glslang_program_SPIRV_get_messages(single))
                    if (*msg)
                        r.notes.push_back(base + " (" + st.name + "): " + trim(msg));
                glslang_program_delete(single);
                std::string werr;
                const std::string spv_rel = "spirv/" + base + "." + st.ext + ".spv";
                if (!writeFile(joinPath(out_dir, spv_rel), spv.data(), spv.size() * 4, &werr)) {
                    r.errors.push_back(werr);
                    glslang_shader_delete(sh);
                    stage_ok = false;
                    continue;
                }
                ++r.stages;
                Reflection refl;
                std::string msl, merr;
                if (reflectAndMsl(spv, &refl, &msl, &merr)) {
                    if (writeText(joinPath(out_dir, "msl/" + base + "." + st.ext + ".metal"), msl, &werr))
                        ++r.msl;
                    else
                        r.errors.push_back(werr);
                    manifest += base + " " + st.name + " " + std::to_string(refl.samplers) + " " +
                                std::to_string(refl.ubos) + "\n";
                    if (!refl.per_draw_error.empty())
                        r.errors.push_back(base + " (" + st.name + "): " + refl.per_draw_error);
                } else {
                    r.errors.push_back(base + " (" + st.name + "): " + merr);
                }
                // a fresh shader object for the cross-stage link below
                glslang_shader_delete(sh);
                shaders.push_back(compileStage(st.stage, code, &log));
                if (shaders.back())
                    glslang_program_add_shader(linked, shaders.back());
            }
            if (stage_ok &&
                !glslang_program_link(linked, GLSLANG_MSG_SPV_RULES_BIT | GLSLANG_MSG_VULKAN_RULES_BIT))
                r.errors.push_back(base + ": link failed (vertex outputs and fragment inputs must match):\n" +
                                   trim(glslang_program_get_info_log(linked)));
            glslang_program_delete(linked);
            for (glslang_shader_t* s : shaders)
                if (s)
                    glslang_shader_delete(s);
        }
    }
    // shaders.txt lines are sorted like build_shaders.py writes them
    std::vector<std::string> lines = split(manifest, '\n');
    lines.erase(std::remove(lines.begin(), lines.end(), std::string()), lines.end());
    std::sort(lines.begin(), lines.end());
    std::string sorted;
    for (const std::string& l : lines)
        sorted += l + "\n";
    std::string werr;
    if (!writeText(joinPath(out_dir, "shaders.txt"), sorted, &werr))
        r.errors.push_back(werr);
    r.notes.push_back("no DXIL: releases use Vulkan on Windows, so a mod must not ship shaders/compiled/dxil");
    return r;
}

#else

bool shaderCompilerAvailable()
{
    return false;
}

ShaderBuildResult buildShaders(const std::vector<std::string>&, const std::string&)
{
    ShaderBuildResult r;
    r.errors.push_back("this build has no shader compiler (MC2_MODSTUDIO_SHADERS=OFF)");
    return r;
}

#endif

} // namespace mc2mk
