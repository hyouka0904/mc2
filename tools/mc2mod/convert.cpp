// SPDX-License-Identifier: GPL-3.0-only
// mc2mod conversion commands (F2-F4): textures, models, fonts, sounds,
// packet files, shaders, game archives and mod packages. See usage below.

#include "convert.h"

#include "mk_anim.h"
#include "mk_assimp.h"
#include "mk_audio.h"
#include "mk_font.h"
#include "mk_fst.h"
#include "mk_image.h"
#include "mk_links.h"
#include "mk_model.h"
#include "mk_pak.h"
#include "mk_project.h"
#include "mk_shader.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace fs = std::filesystem;
using namespace mc2mk;

namespace {

struct Args {
    std::vector<std::string> pos;
    std::map<std::string, std::string> opt;
    bool has(const std::string& k) const { return opt.count(k) != 0; }
    std::string get(const std::string& k, const std::string& def = std::string()) const
    {
        auto it = opt.find(k);
        return it == opt.end() ? def : it->second;
    }
};

// Options take a value except for the listed flags; --map may repeat.
Args parse(int argc, char** argv, int first)
{
    static const char* const flags[] = {"--fit", "--fill-missing", "--no-auto-map", "--keep-size", "--parts"};
    Args a;
    for (int i = first; i < argc; ++i) {
        const std::string s = argv[i];
        if (s.size() > 2 && s.compare(0, 2, "--") == 0) {
            bool flag = false;
            for (const char* f : flags)
                flag = flag || s == f;
            if (flag)
                a.opt[s] = "1";
            else if (i + 1 < argc && a.opt.count(s) && s == "--map")
                a.opt[s] += std::string("\n") + argv[++i];
            else if (i + 1 < argc)
                a.opt[s] = argv[++i];
            else
                a.opt[s] = "";
        } else {
            a.pos.push_back(s);
        }
    }
    return a;
}

int fail(const std::string& msg)
{
    printf("error: %s\n", msg.c_str());
    return 1;
}

// A source is a file, or a game path with --game <dir>.
bool readSource(const Args& a, const std::string& src, Bytes* out, std::string* err)
{
    if (a.has("--game")) {
        GameFiles gf;
        if (!gf.scan(a.get("--game"), err))
            return false;
        return gf.read(src, out, err);
    }
    return readFile(src, out, err);
}

int textureCmd(const Args& a)
{
    std::string err;
    if (a.pos.size() == 3 && a.pos[0] == "export") {
        Bytes data;
        Image img;
        if (!readSource(a, a.pos[1], &data, &err) || !decodeImage(a.pos[1], data, &img, &err))
            return fail(err);
        const std::string oe = extension(a.pos[2]);
        const std::vector<std::string> can = exportImageExtensions();
        if (std::find(can.begin(), can.end(), oe) == can.end())
            return fail(a.pos[2] + ": textures are exported as .png, .tga, .psd or .bmp");
        Bytes enc;
        if (!encodeImage(a.pos[2], img, nullptr, &enc, &err) || !writeFile(a.pos[2], enc, &err))
            return fail(err);
        printf("%s -> %s (%dx%d%s)\n", a.pos[1].c_str(), a.pos[2].c_str(), img.w, img.h,
               img.hasAlpha() ? ", alpha" : "");
        return 0;
    }
    if (a.pos.size() == 3 && a.pos[0] == "import") {
        // import <picture> <out.tga|.txm|.bmp> [--like <original>] [--keep-size]
        Bytes in, like;
        Image img, orig;
        if (!readFile(a.pos[1], &in, &err) || !decodeImage(a.pos[1], in, &img, &err))
            return fail(err);
        const bool has_like = a.has("--like");
        if (has_like) {
            Args la = a;
            if (!readSource(la, a.get("--like"), &like, &err) || !decodeImage(a.get("--like"), like, &orig, &err))
                return fail(err);
        }
        std::vector<std::string> warnings;
        if (!a.has("--keep-size"))
            img = fitForGame(a.pos[2], img, has_like ? &orig : nullptr, &warnings);
        const std::vector<std::string> problems = checkReplacement(a.pos[2], orig, img, &warnings);
        for (const std::string& w : warnings)
            printf("warning: %s\n", w.c_str());
        if (!problems.empty()) {
            for (const std::string& p : problems)
                printf("error: %s\n", p.c_str());
            return 1;
        }
        Bytes out;
        if (!encodeImage(a.pos[2], img, has_like ? &like : nullptr, &out, &err) || !writeFile(a.pos[2], out, &err))
            return fail(err);
        printf("%s -> %s (%dx%d)\n", a.pos[1].c_str(), a.pos[2].c_str(), img.w, img.h);
        return 0;
    }
    if (a.pos.size() == 3 && (a.pos[0] == "export-dir" || a.pos[0] == "import-dir")) {
        // batch: every image in a folder (recursively)
        const bool exp = a.pos[0] == "export-dir";
        const std::string ext = a.get("--ext", ".tga");
        const std::vector<std::string> readable = importImageExtensions();
        int done = 0, bad = 0;
        std::error_code ec;
        for (auto it = fs::recursive_directory_iterator(a.pos[1], ec); it != fs::recursive_directory_iterator();
             it.increment(ec)) {
            if (!it->is_regular_file(ec))
                continue;
            const std::string src = it->path().string();
            const std::string rel = fs::relative(it->path(), a.pos[1], ec).generic_string();
            if (exp ? imageFormatOf(src) == ImageFormat::Unknown || imageFormatOf(src) == ImageFormat::Png
                    : std::find(readable.begin(), readable.end(), extension(src)) == readable.end())
                continue;
            const std::string dst = joinPath(a.pos[2], exp ? replaceExtension(rel, ".png") : replaceExtension(rel, ext));
            Bytes data, like, out;
            Image img;
            const std::string like_path = a.has("--like-dir") ? joinPath(a.get("--like-dir"), replaceExtension(rel, ext))
                                                              : std::string();
            const bool has_like = !like_path.empty() && readFile(like_path, &like);
            bool ok = readFile(src, &data, &err) && decodeImage(src, data, &img, &err);
            if (ok && exp)
                ok = writeFile(dst, encodePng(img), &err);
            if (ok && !exp && !a.has("--keep-size")) {
                Image orig;
                const bool known = has_like && decodeImage(like_path, like, &orig, nullptr);
                std::vector<std::string> notes;
                img = fitForGame(dst, img, known ? &orig : nullptr, &notes);
                for (const std::string& n : notes)
                    printf("warning: %s: %s\n", rel.c_str(), n.c_str());
            }
            if (ok && !exp)
                ok = encodeImage(dst, img, has_like ? &like : nullptr, &out, &err) && writeFile(dst, out, &err);
            if (ok) {
                ++done;
            } else {
                ++bad;
                printf("error: %s: %s\n", rel.c_str(), err.c_str());
            }
        }
        printf("%d converted, %d failed\n", done, bad);
        return bad ? 1 : 0;
    }
    return 2;
}

TextureSource gameTextures(const GameFiles* gf, const std::string& dir)
{
    return [gf, dir](const std::string& name, Image* out) {
        Bytes b;
        if (!dir.empty() && readFile(joinPath(dir, name), &b))
            return decodeTga(b, out, nullptr, nullptr);
        if (!gf)
            return false;
        for (const char* size : {"128", "256", "64", "32"})
            if (gf->read(std::string("data/tgl/") + size + "/" + name, &b))
                return decodeTga(b, out, nullptr, nullptr);
        return false;
    };
}

// --map "Gun_L=weapon_leftarm" or --map parts.txt (one "new = original" a line)
bool readPartMap(const std::string& text, std::map<std::string, std::string>* out, std::string* err)
{
    for (const std::string& item : split(text, '\n')) {
        std::string body = item;
        std::error_code ec;
        if (fs::is_regular_file(item, ec) && !readText(item, &body, err))
            return false;
        for (const std::string& raw : split(body, '\n')) {
            const std::string l = trim(raw);
            if (l.empty() || l[0] == '#')
                continue;
            const size_t eq = l.rfind('=');
            if (eq == std::string::npos) {
                *err = "--map: \"" + l + "\" is neither a file nor <new part>=<original part>";
                return false;
            }
            (*out)[trim(l.substr(0, eq))] = trim(l.substr(eq + 1));
        }
    }
    return true;
}

bool importOptions(const Args& a, ModelImportOptions* o, std::string* err)
{
    if (a.has("--map") && !readPartMap(a.get("--map"), &o->part_map, err))
        return false;
    o->auto_map = !a.has("--no-auto-map");
    o->fill_missing = a.has("--fill-missing");
    o->fit = a.has("--fit");
    o->turn = atoi(a.get("--turn", "0").c_str());
    const std::string pivots = a.get("--pivots", "file");
    if (pivots != "file" && pivots != "original") {
        *err = "--pivots must be file or original";
        return false;
    }
    o->original_centres = pivots == "original";
    return true;
}

void printParts(const GltfImport& imp)
{
    for (const PartMatch& p : imp.parts)
        printf("part: %-24s %-16s <- %s (%s)\n", p.original.empty() ? "(new)" : p.original.c_str(), p.role.c_str(),
               p.file.empty() ? "-" : p.file.c_str(), p.how.c_str());
}

int modelCmd(const Args& a)
{
    std::string err;
    GameFiles gf;
    const bool game = a.has("--game");
    if (game && !gf.scan(a.get("--game"), &err))
        return fail(err);
    if (a.pos.size() == 3 && a.pos[0] == "export") {
        Bytes data;
        TglModel m;
        if (!(game ? gf.read(a.pos[1], &data, &err) : readFile(a.pos[1], &data, &err)) || !readTgl(data, &m, &err))
            return fail(err);
        // a file name with a model extension, or a folder (glTF, --format fbx)
        std::string out = a.pos[2];
        if (!isModelFile(out)) {
            std::string f = a.get("--format", "gltf");
            out = joinPath(out, stem(a.pos[1]) + (f[0] == '.' ? f : "." + f));
        }
        if (!exportModel(m, out, gameTextures(game ? &gf : nullptr, a.get("--textures")), &err))
            return fail(err);
        printf("%s -> %s (%zu parts, %zu triangles, %zu textures)\n", a.pos[1].c_str(), out.c_str(), m.nodes.size(),
               m.triangleCount(), m.textures.size());
        return 0;
    }
    if (a.pos.size() == 3 && a.pos[0] == "import") {
        // import <model file> <out.tgl> [--like <original.tgl>] [--textures-out <dir>]
        // import <model file> <mod_dir> --game <dir> --as <data/tgl/x.tgl>
        TglModel orig;
        bool has_orig = false;
        const std::string like = a.has("--as") ? a.get("--as") : a.get("--like");
        if (!like.empty()) {
            Bytes data;
            if (!(game ? gf.read(like, &data, &err) : readFile(like, &data, &err)) || !readTgl(data, &orig, &err))
                return fail("original model: " + err);
            has_orig = true;
        }
        ModelImportOptions opt;
        if (!importOptions(a, &opt, &err))
            return fail(err);
        GltfImport imp;
        importModel(a.pos[1], has_orig ? &orig : nullptr, &imp, &opt);
        if (a.has("--parts"))
            printParts(imp);
        for (const std::string& w : imp.warnings)
            printf("warning: %s\n", w.c_str());
        if (!imp.errors.empty()) {
            for (const std::string& e : imp.errors)
                printf("error: %s\n", e.c_str());
            return 1;
        }
        std::string out = a.pos[2], tex_dir = a.get("--textures-out");
        if (a.has("--as")) {
            out = contentPath(a.pos[2], a.get("--as"));
            tex_dir = contentPath(a.pos[2], dirName(mc2mod::normalizePath(a.get("--as"))) + "/128");
        }
        Bytes previous;
        readFile(out, &previous);
        const Bytes data = writeTgl(imp.model);
        if (!writeFile(out, data, &err))
            return fail(err);
        if (game && a.has("--as") && !a.has("--only-this") && !(has_orig && diffModels(orig, imp.model).empty())) {
            const std::string as = mc2mod::normalizePath(a.get("--as"));
            std::vector<ModelVariant> also;
            if (!writeVariants(a.pos[2], as, data, previous, gf, &also, &err))
                return fail(err);
            for (const ModelVariant& v : also)
                printf("also written: %s (%s)\n", v.path.c_str(),
                       v.kind == ModelVariant::Shadow ? "the shadow" : "seen from far away");
            for (const ModelVariant& v : modelVariants(as, gf))
                if (v.kind == ModelVariant::Wreck)
                    printf("note: the wreck is another model: %s\n", v.path.c_str());
        }
        std::vector<std::string> written, notes;
        if (!tex_dir.empty()) {
            const std::string from = dirName(mc2mod::normalizePath(a.get("--as"))) + "/128/";
            OriginalTexture game_texture = [&](const std::string& name, Bytes* tga) {
                return game && a.has("--as") && gf.read(from + name, tga);
            };
            if (!writeImportedTextures(imp.textures, tex_dir, game_texture, &written, &notes, &err))
                return fail(err);
        }
        for (const std::string& n : notes)
            printf("warning: %s\n", n.c_str());
        if (a.has("--parts") && has_orig) {
            const std::string d = diffModels(orig, imp.model);
            printf("first difference: %s\n", d.empty() ? "none" : d.c_str());
        }
        printf("%s -> %s (%zu parts, %zu triangles, %zu textures written%s)\n", a.pos[1].c_str(), out.c_str(),
               imp.model.nodes.size(), imp.model.triangleCount(), written.size(),
               has_orig && diffModels(orig, imp.model).empty() ? "; same as the original" : "");
        return 0;
    }
    if (a.pos.size() == 1 && a.pos[0] == "formats") {
        for (const ModelFormat& f : modelExportFormats())
            printf("%-6s %s%s\n", f.ext.c_str(), f.name.c_str(), f.hierarchy ? "" : " [no part tree]");
        return 0;
    }
    if (a.pos.size() == 2 && a.pos[0] == "info") {
        Bytes data;
        TglModel m;
        if (!(game ? gf.read(a.pos[1], &data, &err) : readFile(a.pos[1], &data, &err)) || !readTgl(data, &m, &err))
            return fail(err);
        for (const TglTexture& t : m.textures)
            printf("texture %s%s\n", t.fileName().c_str(), t.alpha ? " (alpha)" : "");
        const std::vector<PartInfo> parts = requiredParts(m);
        for (size_t i = 0; i < m.nodes.size(); ++i)
            printf("%-6s %-24s parent %-24s %5zu triangles  %s\n", m.nodes[i].shape ? "shape" : "joint",
                   m.nodes[i].id.c_str(), m.nodes[i].parent.c_str(), m.nodes[i].triangles.size(),
                   parts[i].role.c_str());
        return 0;
    }
    return 2;
}

int animCmd(const Args& a)
{
    std::string err;
    GameFiles gf;
    const bool game = a.has("--game");
    if (game && !gf.scan(a.get("--game"), &err))
        return fail(err);
    auto read = [&](const std::string& p, Bytes* out) { return game ? gf.read(p, out, &err) : readFile(p, out, &err); };
    auto readAnim = [&](const std::string& p, AglAnimation* out) {
        Bytes data;
        return read(p, &data) && readAgl(data, out, &err);
    };
    // --model, or the game's model of that name
    auto readModel = [&](const std::string& agl, TglModel* out) {
        std::string m = a.get("--model");
        if (m.empty() && game)
            m = modelForAnimation(mc2mod::normalizePath(agl), gf);
        if (m.empty()) {
            err = agl + ": which model does it move? Give --model <file.tgl>";
            return false;
        }
        Bytes data;
        return read(m, &data) && readTgl(data, out, &err);
    };
    if (a.pos.size() == 2 && a.pos[0] == "info") {
        AglAnimation an;
        if (!readAnim(a.pos[1], &an))
            return fail(err);
        printf("%u frames, %g frames per second, %.2f s\n", an.frames(), an.frameRate(), an.seconds());
        for (const AglTrack& t : an.tracks)
            printf("%-24s%s%s\n", t.id.c_str(), t.rot.empty() ? "" : " rotation", t.pos.empty() ? "" : " position");
        return 0;
    }
    if (a.pos.size() == 3 && a.pos[0] == "export") {
        AglAnimation an;
        TglModel m;
        if (!readAnim(a.pos[1], &an) || !readModel(a.pos[1], &m))
            return fail(err);
        if (!an.frames())
            return fail(a.pos[1] + ": an empty animation (0 frames)");
        for (const std::string& p : missingParts(m, an))
            printf("warning: the model has no part %s; its movement is left out\n", p.c_str());
        std::string out = a.pos[2];
        if (!isModelFile(out)) {
            const std::string f = a.get("--format", "gltf");
            out = joinPath(out, stem(a.pos[1]) + (f[0] == '.' ? f : "." + f));
        }
        if (extension(out) != ".gltf" && extension(out) != ".glb" && extension(out) != ".fbx")
            return fail("animations are written as .gltf, .glb or .fbx");
        if (!exportModel(m, out, gameTextures(game ? &gf : nullptr, a.get("--textures")), &err,
                         {NamedAnimation{stem(a.pos[1]), &an}}))
            return fail(err);
        printf("%s -> %s (%zu moving parts, %u frames)\n", a.pos[1].c_str(), out.c_str(), an.tracks.size(), an.frames());
        return 0;
    }
    if (a.pos.size() == 3 && a.pos[0] == "import") {
        // import <model file> <out.agl> [--like <original.agl>] --model <file.tgl>
        // import <model file> <mod_dir> --game <dir> --as <data/tgl/name.agl>
        const std::string like = a.has("--as") ? a.get("--as") : a.get("--like");
        AglAnimation orig;
        TglModel m;
        const bool has_orig = !like.empty() && readAnim(like, &orig);
        if (!like.empty() && !has_orig && !a.has("--as"))
            return fail("original animation: " + err);
        if (!readModel(like.empty() ? a.pos[2] : like, &m))
            return fail(err);
        ModelImportOptions opt;
        if (!importOptions(a, &opt, &err))
            return fail(err);
        AnimationImport imp;
        importAnimation(a.pos[1], m, has_orig ? &orig : nullptr, &imp, &opt, a.get("--name"));
        for (const std::string& w : imp.warnings)
            printf("warning: %s\n", w.c_str());
        for (const std::string& e : imp.errors)
            printf("error: %s\n", e.c_str());
        if (!imp.errors.empty())
            return 1;
        const std::string out = a.has("--as") ? contentPath(a.pos[2], a.get("--as")) : a.pos[2];
        const Bytes data = writeAgl(imp.anim);
        if (!writeFile(out, data, &err))
            return fail(err);
        printf("%s -> %s (%zu moving parts, %u frames%s)\n", a.pos[1].c_str(), out.c_str(), imp.anim.tracks.size(),
               imp.anim.frames(), has_orig && data == writeAgl(orig) ? "; same as the original" : "");
        return 0;
    }
    return 2;
}

std::vector<uint32_t> charsFrom(const Args& a, std::string* err)
{
    std::string text = a.get("--text");
    if (a.has("--chars")) {
        std::string file;
        if (!readText(a.get("--chars"), &file, err))
            return {};
        text += file;
    }
    return charactersOf(text);
}

int fontCmd(const Args& a)
{
    std::string err;
    const int face = atoi(a.get("--face", "0").c_str());
    if (a.pos.size() == 4 && a.pos[0] == "bake") {
        BitmapFont f;
        const std::vector<uint32_t> extra = charsFrom(a, &err);
        if (!bakeFont(a.pos[1], atoi(a.pos[2].c_str()), face, extra, &f, &err) || !saveFont(a.pos[3], f, &err))
            return fail(err);
        printf("%s: %zu characters, %dx%d atlas\n", a.pos[3].c_str(), f.glyphs.size() + f.unicode.size(), f.atlas.w,
               f.atlas.h);
        return 0;
    }
    if (a.pos.size() == 4 && a.pos[0] == "extend") {
        BitmapFont orig, f;
        std::vector<uint32_t> missing;
        if (!loadFont(a.pos[1], &orig, &err))
            return fail(err);
        if (!extendFont(orig, a.pos[2], face, charsFrom(a, &err), &f, &missing, &err) || !saveFont(a.pos[3], f, &err))
            return fail(err);
        for (uint32_t cp : missing)
            printf("warning: the font has no U+%04X\n", cp);
        printf("%s: %zu extra characters, %dx%d atlas\n", a.pos[3].c_str(), f.unicode.size(), f.atlas.w, f.atlas.h);
        return 0;
    }
    if (a.pos.size() == 4 && a.pos[0] == "preview") {
        BitmapFont f;
        if (!loadFont(a.pos[1], &f, &err))
            return fail(err);
        if (!writeFile(a.pos[3], encodePng(renderText(f, a.pos[2])), &err))
            return fail(err);
        return 0;
    }
    return 2;
}

int soundCmd(const Args& a)
{
    std::string err;
    if (a.pos.size() == 3 && a.pos[0] == "convert") {
        int channels = atoi(a.get("--channels", "0").c_str()), rate = atoi(a.get("--rate", "0").c_str());
        if (a.has("--like")) {
            Bytes like;
            AudioFormat f;
            if (!readSource(a, a.get("--like"), &like, &err))
                return fail(err);
            if (probeWav(like, &f)) {
                channels = f.channels;
                rate = f.rate;
            }
        }
        Bytes in, out;
        AudioFormat src;
        if (!readFile(a.pos[1], &in, &err) || !convertToWav(in, a.pos[1], channels, rate, &out, &src, &err) ||
            !writeFile(a.pos[2], out, &err))
            return fail(err);
        AudioFormat dst;
        probeWav(out, &dst);
        printf("%s -> %s (%d ch, %d Hz, %.2f s)\n", a.pos[1].c_str(), a.pos[2].c_str(), dst.channels, dst.rate,
               dst.seconds);
        return 0;
    }
    if (a.pos.size() == 2 && a.pos[0] == "info") {
        Bytes in;
        AudioFormat f;
        if (!readSource(a, a.pos[1], &in, &err))
            return fail(err);
        if (!probeWav(in, &f))
            return fail("not a WAV file");
        printf("%s: %s, %d ch, %d Hz, %d bits, %.2f s\n", a.pos[1].c_str(),
               f.codec == 1 ? "PCM" : f.codec == 2 ? "MS-ADPCM" : "other", f.channels, f.rate, f.bits, f.seconds);
        return 0;
    }
    return 2;
}

int pakCmd(const Args& a)
{
    std::string err;
    if (a.pos.size() == 3 && a.pos[0] == "unpack") {
        if (!unpackPak(a.pos[1], a.pos[2], &err))
            return fail(err);
        printf("unpacked %s into %s (see pak.txt)\n", a.pos[1].c_str(), a.pos[2].c_str());
        return 0;
    }
    if (a.pos.size() == 3 && a.pos[0] == "pack") {
        if (!packPak(a.pos[1], a.pos[2], &err))
            return fail(err);
        printf("packed %s\n", a.pos[2].c_str());
        return 0;
    }
    return 2;
}

int shadersCmd(const Args& a)
{
    if (a.pos.size() != 2 || a.pos[0] != "build")
        return 2;
    // build <mod_dir> --game <dir>: the mod's content/shaders over the game's
    std::vector<std::string> dirs;
    const std::string mod_src = joinPath(a.pos[1], "content/shaders");
    std::error_code ec;
    if (fs::is_directory(mod_src, ec))
        dirs.push_back(mod_src);
    if (a.has("--game"))
        dirs.push_back(joinPath(a.get("--game"), "shaders"));
    if (a.has("--source"))
        dirs.push_back(a.get("--source"));
    const ShaderBuildResult r = buildShaders(dirs, joinPath(mod_src, "compiled"));
    for (const std::string& n : r.notes)
        printf("note: %s\n", n.c_str());
    for (const std::string& e : r.errors)
        printf("error: %s\n", e.c_str());
    printf("built %d SPIR-V and %d MSL shader stages\n", r.stages, r.msl);
    return r.ok() ? 0 : 1;
}

int fstCmd(const Args& a)
{
    std::string err;
    if (a.pos.size() >= 2 && a.pos[0] == "list") {
        GameFiles gf;
        if (!gf.scan(a.pos[1], &err))
            return fail(err);
        const std::string filter = a.pos.size() > 2 ? lower(a.pos[2]) : std::string();
        for (const auto& kv : gf.files()) {
            if (!filter.empty() && kv.first.find(filter) == std::string::npos)
                continue;
            const GameFiles::File& f = kv.second;
            printf("%-10s %9llu  %s%s\n", assetKindName(assetKind(kv.first)), (unsigned long long)f.size,
                   kv.first.c_str(), f.loose.empty() ? (" [" + baseName(gf.archives()[f.archive]->path()) + "]").c_str()
                                                     : "");
        }
        return 0;
    }
    if (a.pos.size() == 4 && a.pos[0] == "extract") {
        GameFiles gf;
        Bytes data;
        if (!gf.scan(a.pos[1], &err) || !gf.read(a.pos[2], &data, &err) || !writeFile(a.pos[3], data, &err))
            return fail(err);
        return 0;
    }
    return 2;
}

int addCmd(const Args& a)
{
    // add <game_dir> <mod_dir> <game_path>...
    if (a.pos.size() < 3)
        return 2;
    std::string err;
    GameFiles gf;
    if (!gf.scan(a.pos[0], &err))
        return fail(err);
    for (size_t i = 2; i < a.pos.size(); ++i) {
        if (!addGameFile(gf, a.pos[1], a.pos[i], &err))
            return fail(err);
        printf("added %s\n", contentPath(a.pos[1], a.pos[i]).c_str());
    }
    return 0;
}

int checkCmd(const Args& a)
{
    if (a.pos.empty())
        return 2;
    const std::string mods = a.pos.size() > 1 ? a.pos[1] : dirName(a.pos[0]);
    const CheckResult r = checkMod(a.pos[0], mods);
    for (const std::string& w : r.warnings)
        printf("warning: %s\n", w.c_str());
    for (const std::string& e : r.errors)
        printf("error: %s\n", e.c_str());
    if (r.errors.empty())
        printf("ok: %s\n", a.pos[0].c_str());
    return r.errors.empty() ? 0 : 1;
}

int packageCmd(const Args& a)
{
    if (a.pos.size() != 2)
        return 2;
    const CheckResult r = checkMod(a.pos[0], dirName(a.pos[0]));
    for (const std::string& e : r.errors)
        printf("error: %s\n", e.c_str());
    if (!r.errors.empty())
        return 1;
    std::string err;
    const std::string eula = a.has("--game") ? findEula(a.get("--game")) : std::string();
    if (!packageZip(a.pos[0], a.pos[1], eula, &err))
        return fail(err);
    printf("wrote %s%s\n", a.pos[1].c_str(),
           !eula.empty() ? " (with EULA.txt: the original art may only be shared non-commercially)"
                                             : "");
    return 0;
}

} // namespace

const char* convertUsage()
{
    return "  mc2mod check <mod_dir> [mods_dir]          manifest, files, game text, dependencies\n"
           "  mc2mod add <game_dir> <mod_dir> <game_path>...\n"
           "                                              copy game files into a mod\n"
           "  mc2mod package <mod_dir> <out.mc2mod> [--game <dir>]\n"
           "  mc2mod fst list <game_dir> [filter]\n"
           "  mc2mod fst extract <game_dir> <game_path> <out_file>\n"
           "  mc2mod texture export <in.tga|.txm|.bmp> <out.png|.tga|.psd|.bmp>   (--game <dir>: game path)\n"
           "  mc2mod texture import <picture> <out.tga|.txm|.bmp> [--like <original>] [--keep-size]\n"
           "                                              .png .tga .psd .jpg .bmp .gif .webp .dds\n"
           "  mc2mod texture export-dir|import-dir <in_dir> <out_dir> [--ext .tga] [--like-dir <dir>]\n"
           "  mc2mod model info <in.tgl> [--game <dir>] | model formats\n"
           "  mc2mod model export <in.tgl> <out file|out_dir> [--format fbx] [--game <dir>] [--textures <dir>]\n"
           "  mc2mod model import <model> <out.tgl> [--like <original.tgl>] [--textures-out <dir>] [options]\n"
           "  mc2mod model import <model> <mod_dir> --game <dir> --as <data/tgl/name.tgl> [options]\n"
           "       options: --map <new>=<original>|<file> (repeatable), --no-auto-map, --fill-missing, --fit,\n"
           "                --turn <degrees>, --pivots file|original, --parts (list the matches),\n"
           "                --only-this (leave the far and shadow models as they are)\n"
           "  mc2mod anim info <in.agl> [--game <dir>]\n"
           "  mc2mod anim export <in.agl> <out file|out_dir> [--model <file.tgl>] [--format fbx] [--game <dir>]\n"
           "  mc2mod anim import <model> <out.agl> [--like <original.agl>] --model <file.tgl> [options]\n"
           "  mc2mod anim import <model> <mod_dir> --game <dir> --as <data/tgl/name.agl> [options]\n"
           "       options: --name <animation in the file>, --map, --fit, --turn as for models\n"
           "  mc2mod font bake <font.ttf> <size> <out.glyph> [--chars <utf8.txt>] [--text <chars>] [--face N]\n"
           "  mc2mod font extend <game.glyph> <font.ttf> <out.glyph> --chars <utf8.txt>\n"
           "  mc2mod font preview <font.glyph> <text> <out.png>\n"
           "  mc2mod sound convert <in.wav|.ogg|.mp3|.flac> <out.wav> [--channels N] [--rate HZ] [--like <orig.wav>]\n"
           "  mc2mod sound info <file.wav>\n"
           "  mc2mod pak unpack <in.pak> <dir> | pak pack <dir> <out.pak>\n"
           "  mc2mod shaders build <mod_dir> --game <dir>   compile shaders/compiled for the mod\n";
}

int runConvertCommand(const std::string& cmd, int argc, char** argv)
{
    const Args a = parse(argc, argv, 2);
    if (cmd == "texture")
        return textureCmd(a);
    if (cmd == "model")
        return modelCmd(a);
    if (cmd == "anim")
        return animCmd(a);
    if (cmd == "font")
        return fontCmd(a);
    if (cmd == "sound")
        return soundCmd(a);
    if (cmd == "pak")
        return pakCmd(a);
    if (cmd == "shaders")
        return shadersCmd(a);
    if (cmd == "fst")
        return fstCmd(a);
    if (cmd == "add")
        return addCmd(a);
    if (cmd == "check")
        return checkCmd(a);
    if (cmd == "package")
        return packageCmd(a);
    return -1;
}
