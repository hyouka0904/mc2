// SPDX-License-Identifier: GPL-3.0-only
#include "gos_mods.h"
#include "gos_env.h"

#include "mod_system.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>
#include <set>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstring>
#include <stdio.h>
#include <string>

namespace {

struct ActiveMods {
    mc2mod::LoadOrder order;
    mc2mod::Overlay overlay;
    std::string game_summary;  // mc2mod::gamePartSummary
    // mc2mod::gamePartHash reads every game-part file: only on first use
    // (LAN games), so single player never pays for it
    bool game_hash_known = false;
    uint32_t game_hash = 0;
};

// What Options > Mods shows and changes
struct ModState {
    mc2mod::ModRegistry registry; // owns the manifests the load order points to
    mc2mod::ModChoices choices;
    bool command_line = false;
    std::string user_dir;
    std::vector<gos_ModInfo> installed;
};

std::unique_ptr<ActiveMods> g_mods;

void activate(std::unique_ptr<ActiveMods> a)
{
    a->game_summary = mc2mod::gamePartSummary(a->order, a->overlay);
    g_mods = std::move(a);
}

ModState g_state;

std::string joinPath(const std::string& dir, const char* name)
{
    return dir.empty() ? std::string(name) : dir + "/" + name;
}

void listInstalled()
{
    std::set<std::string> active;
    if (g_mods)
        for (const mc2mod::ModManifest* m : g_mods->order.mods)
            active.insert(m->id);
    std::vector<gos_ModInfo> mods;
    for (const mc2mod::ModManifest* m : g_state.registry.all()) {
        gos_ModInfo i;
        i.id = m->id;
        i.name = m->name.empty() ? m->id : m->name;
        i.names = m->names;
        i.descriptions = m->descriptions;
        i.version = m->version.toString();
        i.author = m->author;
        i.description = m->description;
        i.source = m->package.empty() ? m->dir : m->package;
        i.on = g_state.command_line ? active.count(m->id) != 0 : g_state.choices.isOn(*m);
        i.active = active.count(m->id) != 0;
        for (const mc2mod::Dependency& d : m->dependencies)
            if (!d.optional)
                i.needs.push_back(d.id);
        mods.push_back(i);
    }
    std::stable_sort(mods.begin(), mods.end(), [](const gos_ModInfo& a, const gos_ModInfo& b) {
        return a.name < b.name;
    });
    std::set<std::string> listed;
    for (const mc2mod::ModRegistry::Problem& p : g_state.registry.problems()) {
        if (!listed.insert(p.source).second)
            continue;
        gos_ModInfo i;
        i.name = std::filesystem::u8path(p.source).filename().u8string();
        i.source = p.source;
        i.problem = p.reason;
        mods.push_back(i);
    }
    g_state.installed = std::move(mods);
}

std::string errorsText(const std::vector<std::string>& errors)
{
    std::string text;
    for (const std::string& e : errors)
        text += "  " + e + "\n";
    return text;
}

} // namespace

bool gos_ModsInit(const char* mods_dir, const char* modpack_file, const char* user_dir, std::string* report)
{
    g_mods.reset();
    g_state = ModState();
    std::unique_ptr<ActiveMods> a(new ActiveMods());
    const std::string dir = mods_dir ? mods_dir : "";
    const bool have_pack = modpack_file && *modpack_file;
    std::error_code ec;
    g_state.user_dir = user_dir ? user_dir : "";
    g_state.command_line = !dir.empty() || have_pack;
    mc2mod::ModRegistry& reg = g_state.registry;
    if (!g_state.user_dir.empty())
        reg.setPackageCache(joinPath(g_state.user_dir, "mods-cache"));

    if (!g_state.command_line) {
        // the game's mods folder, then the player's (which wins on the same id)
        if (std::filesystem::is_directory("mods", ec))
            reg.scan("mods");
        const std::string user_mods = gos_ModsUserFolder();
        if (!user_mods.empty()) {
            std::filesystem::create_directories(std::filesystem::u8path(user_mods), ec);
            if (std::filesystem::is_directory(std::filesystem::u8path(user_mods), ec))
                reg.scan(user_mods);
        }
        if (!g_state.user_dir.empty())
            mc2mod::ModChoices::load(joinPath(g_state.user_dir, "mods.cfg"), &g_state.choices, nullptr);
        a->order = mc2mod::resolveLoadOrder(reg, mc2mod::selectChosen(reg, g_state.choices));
        std::string text;
        if (!reg.errors().empty())
            text += "Mods that cannot be used (skipped):\n" + errorsText(reg.errors());
        for (const std::string& n : reg.notes())
            text += "  " + n + "\n";
        if (!a->order.ok()) {
            // never keep the game from starting: run without mods, Options > Mods
            // shows why
            text += "The chosen mods cannot be used together, starting without mods:\n" +
                    errorsText(a->order.errors);
            a->order.mods.clear();
        }
        a->overlay.build(a->order);
        if (!a->order.mods.empty())
            text += mc2mod::describe(a->order, a->overlay);
        if (report)
            *report = text.empty() ? "no mods\n" : text;
        if (!a->order.mods.empty())
            activate(std::move(a));
        listInstalled();
        return true;
    }

    mc2mod::ModpackManifest pack;
    std::vector<std::string> errors;
    if (have_pack && !mc2mod::ModpackManifest::load(modpack_file, &pack, &errors)) {
        if (report) {
            *report = "";
            for (const std::string& e : errors) *report += e + "\n";
        }
        listInstalled();
        return false;
    }

    if (!dir.empty())
        reg.scan(dir);
    if (have_pack && std::filesystem::is_directory(pack.local_mods_dir, ec))
        reg.scan(pack.local_mods_dir); // the pack's own mods win

    const mc2mod::Selection sel = have_pack ? mc2mod::selectModpack(pack) : mc2mod::selectEnabled(reg);
    a->order = mc2mod::resolveLoadOrder(reg, sel);
    for (const std::string& e : reg.errors())
        a->order.errors.push_back(e);
    a->overlay.build(a->order);

    if (report) {
        *report = have_pack ? "Modpack " + pack.id + " " + pack.version.toString() + "\n" : std::string();
        for (const std::string& n : reg.notes())
            *report += "  " + n + "\n";
        *report += mc2mod::describe(a->order, a->overlay);
    }
    const bool ok = a->order.ok();
    if (ok && !a->order.mods.empty())
        activate(std::move(a));
    listInstalled();
    return ok;
}

void gos_ModsShutdown()
{
    g_mods.reset();
}

bool gos_ModsActive()
{
    return g_mods != nullptr;
}

bool gos_ModsFromCommandLine()
{
    return g_state.command_line;
}

const std::vector<gos_ModInfo>& gos_ModsInstalled()
{
    return g_state.installed;
}

std::string gos_ModsUserFolder()
{
    return g_state.user_dir.empty() ? std::string() : joinPath(g_state.user_dir, "mods");
}

std::string gos_ModsGameSummary()
{
    return g_mods ? g_mods->game_summary : std::string();
}

uint32_t gos_ModsGameHash()
{
    if (!g_mods)
        return 0;
    if (!g_mods->game_hash_known) {
        g_mods->game_hash = mc2mod::gamePartHash(g_mods->overlay);
        g_mods->game_hash_known = true;
    }
    return g_mods->game_hash;
}

std::vector<std::string> gos_ModsCheckChoice(const std::map<std::string, bool>& on)
{
    mc2mod::ModChoices c = g_state.choices;
    for (const auto& kv : on)
        c.on[kv.first] = kv.second;
    return mc2mod::resolveLoadOrder(g_state.registry, mc2mod::selectChosen(g_state.registry, c)).errors;
}

bool gos_ModsSaveChoice(const std::map<std::string, bool>& on, std::string* error)
{
    if (g_state.user_dir.empty()) {
        if (error)
            *error = "no user folder";
        return false;
    }
    mc2mod::ModChoices c = g_state.choices;
    for (const auto& kv : on)
        c.on[kv.first] = kv.second;
    if (!c.save(joinPath(g_state.user_dir, "mods.cfg"), error))
        return false;
    g_state.choices = c;
    for (gos_ModInfo& i : g_state.installed)
        if (!i.id.empty() && on.count(i.id))
            i.on = on.at(i.id);
    return true;
}

bool gos_IsBadGamePath(const char* path)
{
    if (!path)
        return false;
    // Absolute paths are the user's (saves, settings, mods, -datapath) and
    // may hold any characters; game data is named relative to the game
    // directory, and every name the game ships is ASCII.
    if (path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':'))
        return false;
    for (const unsigned char* c = (const unsigned char*)path; *c; ++c)
        if (*c >= 0x80)
            return true;
    return false;
}

void gos_CheckGamePath(const char* path)
{
    if (!gos_IsBadGamePath(path))
        return;
    // Translated text used as a file name: the file is never found in a
    // translated game (the zh-TW pilot pictures were looked up by the
    // Chinese name). Reported once per path; the tests fail on it.
    static std::mutex lock;
    static std::set<std::string> seen;
    std::lock_guard<std::mutex> guard(lock);
    if (seen.insert(path).second)
        fprintf(stderr, "[l10n] non-ASCII game file path: %s\n", path);
}

// MC2_TEST_MOD_FILES=1 (tests): the first time the game opens a mod's file,
// "[mods] file: <game path> from <mod id>" on stderr, so a test sees that
// every kind of mod file was really used
static void logModFile(const char* game_path, const mc2mod::Overlay::Entry& e)
{
    static const bool on = [] {
        const char* v = gos_Env(GosEnv::TEST_MOD_FILES);
        return v && *v && strcmp(v, "0") != 0;
    }();
    if (!on)
        return;
    static std::mutex lock;
    static std::set<std::string> seen;
    std::lock_guard<std::mutex> guard(lock);
    const std::string key = mc2mod::normalizePath(game_path);
    if (seen.insert(key).second)
        fprintf(stderr, "[mods] file: %s from %s\n", key.c_str(), e.mod_id.c_str());
}

static gos_GeneratedFileProvider g_generated = nullptr;

void gos_SetGeneratedFileProvider(gos_GeneratedFileProvider provider)
{
    g_generated = provider;
}

const char* gos_ModResolvePath(const char* game_path)
{
    // every game file lookup passes here (File::open, fileExists, gos_ModPathOr)
    gos_CheckGamePath(game_path);
    if (g_generated && game_path && strstr(game_path, "gen1_")) {
        const std::string normal = mc2mod::normalizePath(game_path);
        if (const char* made = g_generated(normal.c_str()))
            return made;
    }
    if (!g_mods || !game_path)
        return nullptr;
    const mc2mod::Overlay::Entry* e = g_mods->overlay.find(game_path);
    if (e)
        logModFile(game_path, *e);
    return e ? e->real_path.c_str() : nullptr;
}

std::vector<std::string> gos_ModFilesFor(const char* game_path)
{
    if (!g_mods || !game_path)
        return {};
    const mc2mod::Overlay::Entry* e = g_mods->overlay.find(game_path);
    return e ? e->layers : std::vector<std::string>();
}

std::vector<std::string> gos_ModPathsUnder(const char* prefix)
{
    std::vector<std::string> out;
    if (!g_mods || !prefix)
        return out;
    const std::string p = mc2mod::normalizePath(prefix);
    for (auto it = g_mods->overlay.files().lower_bound(p);
         it != g_mods->overlay.files().end() && it->first.compare(0, p.size(), p) == 0; ++it)
        out.push_back(it->first);
    return out;
}
