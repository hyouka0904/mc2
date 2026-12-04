// SPDX-License-Identifier: GPL-3.0-only
// mc2mod - create, check and inspect MechCommander 2 mods and modpacks.
//
//   mc2mod new <mods_dir> <id> [name...]        scaffold a new mod
//   mc2mod new-from <mods_dir> <mod> <id> [name...]  copy a mod (folder or .mc2mod) as a new one
//   mc2mod new-pack <modpack.ini> <id> <mod[=req]>...
//                                               write a modpack manifest
//   mc2mod validate <mod_dir|package.mc2mod>... check mods (exit 1 on errors),
//                                               game text included; lists
//                                               each file's part (client:
//                                               display only, game: must
//                                               match in LAN games)
//   mc2mod install <package.mc2mod> <mods_dir>  check a package and copy it in
//   mc2mod list <mods_dir>                      installed mods (folders, packages),
//                                               client / game file counts
//   mc2mod resolve <mods_dir> [--pack <modpack.ini>]
//                                               load order, file overrides,
//                                               problems (exit 1 on errors)
//   mc2mod which <mods_dir> <game_path> [--pack <modpack.ini>]
//                                               which mod provides a file
//
// and the conversion commands of convert.cpp (textures, models, fonts,
// sounds, packet files, shaders, archives, packages): mc2mod without
// arguments lists them.
//
// Exit status: 0 ok, 1 problems found, 2 usage error.

#include "convert.h"
#include "mk_text.h"
#include "mod_system.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace mc2mod;

static int usage()
{
    fprintf(stderr,
            "usage:\n"
            "  mc2mod new <mods_dir> <id> [name...]\n"
            "  mc2mod new-from <mods_dir> <mod folder|.mc2mod> <id> [name...]\n"
            "  mc2mod new-pack <modpack.ini> <id> <mod[=requirement]>...\n"
            "  mc2mod validate <mod_dir|package.mc2mod>...\n"
            "  mc2mod install <package.mc2mod> <mods_dir>\n"
            "  mc2mod list <mods_dir>\n"
            "  mc2mod resolve <mods_dir> [--pack <modpack.ini>]\n"
            "  mc2mod which <mods_dir> <game_path> [--pack <modpack.ini>]\n"
            "%s",
            convertUsage());
    return 2;
}

static void printErrors(const std::vector<std::string>& errors)
{
    for (const std::string& e : errors)
        printf("error: %s\n", e.c_str());
}

static const char* partName(ModPart p)
{
    return p == ModPart::Client ? "client" : "game";
}

static void partCounts(const ModManifest& m, size_t* client, size_t* game)
{
    *client = *game = 0;
    for (const ModFileInfo& f : classifyMod(m))
        ++(f.info.part == ModPart::Client ? *client : *game);
}

// Which files must match in LAN games (game part) and why
static void printParts(const ModManifest& m)
{
    size_t client = 0, game = 0;
    for (const ModFileInfo& f : classifyMod(m)) {
        printf("part: %-6s %s (%s)\n", partName(f.info.part), f.path.c_str(), f.info.reason.c_str());
        ++(f.info.part == ModPart::Client ? client : game);
    }
    printf("parts: %zu client, %zu game%s\n", client, game,
           game ? " (the game files must match in LAN games)" : " (only changes what the player sees and hears)");
}

// Builds registry + load order for resolve / which. Returns false on errors.
static bool load(const std::string& mods_dir, const char* pack_path, ModRegistry* reg, LoadOrder* order,
                 std::string* pack_label)
{
    ModpackManifest pack;
    std::vector<std::string> errors;
    if (pack_path && !ModpackManifest::load(pack_path, &pack, &errors)) {
        printErrors(errors);
        return false;
    }
    reg->scan(mods_dir);
    if (pack_path) {
        std::error_code ec;
        if (std::filesystem::is_directory(pack.local_mods_dir, ec))
            reg->scan(pack.local_mods_dir); // the pack's own mods win
        *pack_label = "modpack " + pack.id + " " + pack.version.toString();
    }
    *order = resolveLoadOrder(*reg, pack_path ? selectModpack(pack) : selectEnabled(*reg));
    for (const std::string& e : reg->errors())
        order->errors.push_back(e);
    return order->ok();
}

static const char* option(int argc, char** argv, const char* name)
{
    for (int i = 0; i + 1 < argc; ++i)
        if (!strcmp(argv[i], name))
            return argv[i + 1];
    return nullptr;
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return usage();
    const std::string cmd = argv[1];
    const int converted = runConvertCommand(cmd, argc, argv);
    if (converted == 2)
        return usage();
    if (converted >= 0)
        return converted;

    if (cmd == "new" && argc >= 4) {
        std::string name;
        for (int i = 4; i < argc; ++i)
            name += (name.empty() ? "" : " ") + std::string(argv[i]);
        std::string err;
        if (!createModSkeleton(argv[2], argv[3], name, &err)) {
            printf("error: %s\n", err.c_str());
            return 1;
        }
        printf("created %s/%s (edit mod.ini, put files under content/)\n", argv[2], argv[3]);
        return 0;
    }

    if (cmd == "new-from" && argc >= 5) {
        std::string name;
        for (int i = 5; i < argc; ++i)
            name += (name.empty() ? "" : " ") + std::string(argv[i]);
        std::error_code ec;
        const std::string cache = (std::filesystem::temp_directory_path(ec) / "mc2mod-packages").string();
        std::string err;
        if (!createModFromTemplate(argv[2], argv[3], argv[4], name, cache, &err)) {
            printf("error: %s\n", err.c_str());
            return 1;
        }
        printf("created %s/%s from %s\n", argv[2], argv[4], argv[3]);
        return 0;
    }

    if (cmd == "new-pack" && argc >= 5) {
        std::vector<std::string> mods(argv + 4, argv + argc);
        std::string err;
        if (!createModpack(argv[2], argv[3], "", mods, &err)) {
            printf("error: %s\n", err.c_str());
            return 1;
        }
        printf("created %s with %zu mods\n", argv[2], mods.size());
        return 0;
    }

    if (cmd == "validate" && argc >= 3) {
        int bad = 0;
        for (int i = 2; i < argc; ++i) {
            std::string dir = argv[i];
            std::vector<std::string> errors;
            if (isPackageFile(dir)) {
                // unpacked into a scratch cache, then checked like a folder
                const std::string cache = (std::filesystem::temp_directory_path() / "mc2mod-validate").string();
                if (!unpackPackage(argv[i], cache, &dir, &errors)) {
                    printErrors(errors);
                    ++bad;
                    continue;
                }
            }
            errors = validateMod(dir);
            std::vector<std::string> counts;
            for (const std::string& e : mc2mk::checkModText(dir, &counts))
                errors.push_back(e);
            for (const std::string& c : counts)
                printf("text: %s\n", c.c_str());
            if (errors.empty()) {
                ModManifest m;
                std::vector<std::string> ignore;
                ModManifest::load(dir, &m, &ignore);
                printParts(m);
                printf("ok: %s (%s %s)\n", argv[i], m.id.c_str(), m.version.toString().c_str());
            } else {
                printErrors(errors);
                ++bad;
            }
        }
        return bad ? 1 : 0;
    }

    if (cmd == "install" && argc == 4) {
        std::vector<std::string> errors;
        ModManifest m;
        if (!isPackageFile(argv[2]) || !checkPackage(argv[2], &m, nullptr, &errors)) {
            if (errors.empty())
                errors.push_back(std::string(argv[2]) + ": not a " MC2MOD_PACKAGE_EXT " file");
            printErrors(errors);
            return 1;
        }
        std::error_code ec;
        std::filesystem::create_directories(argv[3], ec);
        const std::filesystem::path to = std::filesystem::path(argv[3]) / (m.id + MC2MOD_PACKAGE_EXT);
        std::filesystem::copy_file(argv[2], to, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            printf("error: cannot copy to %s: %s\n", to.string().c_str(), ec.message().c_str());
            return 1;
        }
        printf("installed %s %s as %s\n", m.id.c_str(), m.version.toString().c_str(), to.string().c_str());
        return 0;
    }

    if (cmd == "list" && argc == 3) {
        ModRegistry reg;
        reg.scan(argv[2]);
        for (const ModManifest* m : reg.all()) {
            size_t client = 0, game = 0;
            partCounts(*m, &client, &game);
            printf("%-24s %-10s %s  [client %zu, game %zu]%s%s\n", m->id.c_str(), m->version.toString().c_str(),
                   m->name.c_str(), client, game, m->enabled ? "" : "  [disabled]",
                   m->package.empty() ? "" : "  [package]");
        }
        for (const std::string& n : reg.notes())
            printf("note: %s\n", n.c_str());
        printErrors(reg.errors());
        return reg.errors().empty() ? 0 : 1;
    }

    if ((cmd == "resolve" && argc >= 3) || (cmd == "which" && argc >= 4)) {
        ModRegistry reg;
        LoadOrder order;
        std::string label;
        const bool ok = load(argv[2], option(argc, argv, "--pack"), &reg, &order, &label);
        Overlay overlay;
        overlay.build(order);
        if (cmd == "which") {
            const Overlay::Entry* e = overlay.find(argv[3]);
            if (!e) {
                printf("%s: not provided by any mod (game file)\n", argv[3]);
            } else {
                const PartInfo part = classifyModFile(argv[3], e->real_path);
                printf("%s: %s (%s), %s part: %s", argv[3], e->mod_id.c_str(), e->real_path.c_str(),
                       partName(part.part), part.reason.c_str());
                for (const std::string& o : e->overridden)
                    printf(", overrides %s", o.c_str());
                printf("\n");
            }
            return ok ? 0 : 1;
        }
        if (!label.empty())
            printf("%s\n", label.c_str());
        printf("%s", describe(order, overlay).c_str());
        return ok ? 0 : 1;
    }

    return usage();
}
