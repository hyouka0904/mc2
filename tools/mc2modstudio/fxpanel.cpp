// SPDX-License-Identifier: GPL-3.0-only
#include "fxpanel.h"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace fs = std::filesystem;
using namespace mc2mk;

namespace studio {

static const char* const kSlots[] = {"Flight", "Flash", "Hit", "Miss"};

static std::string* slotOf(FxWeapon* w, int i)
{
    std::string* s[] = {&w->flight, &w->flash, &w->hit, &w->miss};
    return s[i];
}

FxPanel::~FxPanel()
{
    clearTextures();
    if (target_)
        SDL_DestroyTexture(target_);
}

void FxPanel::clearTextures()
{
    for (auto& t : textures_)
        if (t.second)
            SDL_DestroyTexture(t.second);
    textures_.clear();
}

void FxPanel::setGame(const GameFiles* game)
{
    game_ = game;
    loaded_ = false;
    weapon_ = -1;
    fx_ = FxGame();
}

void FxPanel::setMod(const std::string& mod_dir)
{
    mod_dir_ = mod_dir;
    mod_effects_.clear();
    clearTextures();
    std::error_code ec;
    if (!mod_dir.empty())
        for (const fs::directory_entry& f :
             fs::directory_iterator(fs::u8path(joinPath(mod_dir, "content/data/effects")), ec)) {
            const std::string path = f.path().u8string();
            Bytes data;
            FxLibrary lib;
            if (extension(path) == ".fx" && lower(baseName(path)) != "mc2.fx" && readFile(path, &data) &&
                readFx(data, &lib, nullptr) && !lib.effects.empty())
                mod_effects_.push_back(lib.effects[0].name);
        }
    std::sort(mod_effects_.begin(), mod_effects_.end());
    if (weapon_ >= 0) { // what the mod says now
        const int w = weapon_;
        weapon_ = -1;
        if (size_t(w) < fx_.weapons.size()) {
            edit_ = fx_.weapons[size_t(w)];
            std::string err;
            if (!mod_dir.empty() && !readModWeapon(mod_dir, &edit_, &err))
                log(2, err);
            saved_ = edit_;
            weapon_ = w;
        }
    }
}

void FxPanel::load()
{
    if (loaded_ || !game_)
        return;
    loaded_ = true;
    error_.clear();
    fx_.load(*game_, &error_);
}

void FxPanel::show(const FxLibrary& lib)
{
    lib_ = lib;
    clearTextures();
    // how long it lasts and how much room it takes
    FxPlayer p;
    p.start(lib_, seed_);
    std::vector<FxTriangle> tris;
    std::vector<float> reach;
    double seen = 0;
    const float camera[3] = {0, 100, -100};
    while (!p.finished() && p.time() < 20) {
        p.advance(1.0 / 15);
        p.draw(camera, &tris);
        if (!tris.empty())
            seen = p.time(); // many go on for long with nothing to see
        for (const FxTriangle& t : tris)
            for (const float* q : t.pos)
                reach.push_back(std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]));
        if (reach.size() > 2000000)
            break;
    }
    length_ = std::max(seen + 0.1, 0.2);
    radius_ = 5;
    if (!reach.empty()) { // without the few pieces that fly far away
        const size_t at = reach.size() * 97 / 100;
        std::nth_element(reach.begin(), reach.begin() + std::ptrdiff_t(at), reach.end());
        radius_ = std::max(reach[at], 1.0f);
    }
    restart();
}

void FxPanel::restart()
{
    player_.start(lib_, seed_, speed_);
}

void FxPanel::open(const std::string& effect)
{
    load();
    folder_.clear();
    pictures_.clear();
    own_textures_.clear();
    name_ = effect;
    FxLibrary lib;
    Bytes data;
    std::string err;
    const std::string mod_file = joinPath(joinPath(mod_dir_, "content"), fxFileName(effect));
    std::error_code ec;
    if (!mod_dir_.empty() && fs::exists(fs::u8path(mod_file), ec)) {
        if (!readFile(mod_file, &data, &err) || !readFx(data, &lib, &err))
            log(2, err);
    } else {
        lib = fxSubtree(fx_.lib, fx_.lib.find(effect));
    }
    if (lib.effects.empty() && !effect.empty())
        log(2, std::string(tr("No such effect: ", "沒有這個特效：")) + effect);
    show(lib);
}

void FxPanel::hold(double seconds)
{
    playing_ = false;
    restart();
    player_.advance(seconds);
}

// ------------------------------------------------------------------ files

void FxPanel::chosen(Dialog d, const std::string& path)
{
    std::string err;
    if (d == ExportTo) {
        std::string leaf;
        for (unsigned char c : name_)
            leaf += isalnum(c) || c == '_' || c == '-' ? char(c) : '_';
        const std::string dir = joinPath(path, leaf);
        std::error_code ec;
        if (fs::exists(fs::u8path(joinPath(dir, "effect.txt")), ec))
            return log(2, std::string(tr("There is already an exported effect here: ", "這裡已經有匯出的特效：")) + dir);
        if (!exportFx(lib_, 0, dir, fxTextures(game_, mod_dir_), &err))
            return log(2, err);
        log(0, std::string(tr("Exported to ", "已匯出到 ")) + dir +
                   tr(". Edit the files there; the preview follows every change.", "。修改裡面的檔案，預覽會跟著更新。"));
        openFolder(dir);
    } else if (d == ImportFrom) {
        openFolder(path);
    } else if (d == Sheet) {
        folder_.clear();
        pictures_ = {path};
        if (seq_.columns < 1)
            seq_.columns = seq_.rows = 4;
        if (seq_.name.empty() || seq_.name == "New_Effect")
            seq_.name = stem(path);
        makeSequence();
    } else {
        openFolder(path);
    }
}

void FxPanel::openFolder(const std::string& dir)
{
    load();
    std::error_code ec;
    if (fs::exists(fs::u8path(joinPath(dir, "effect.txt")), ec)) {
        pictures_.clear();
        folder_ = dir;
        folder_stamp_.clear();
        folder_checked_ = 0;
        name_ = baseName(dir);
        checkFolder();
        return;
    }
    std::vector<std::string> found;
    const std::vector<std::string> can = importImageExtensions();
    for (const fs::directory_entry& f : fs::directory_iterator(fs::u8path(dir), ec)) {
        const std::string p = f.path().u8string();
        if (std::find(can.begin(), can.end(), extension(p)) != can.end())
            found.push_back(p);
    }
    if (found.empty())
        return log(2, std::string(tr("Neither effect.txt nor pictures in ", "裡面沒有 effect.txt 也沒有圖片：")) + dir);
    std::sort(found.begin(), found.end());
    folder_.clear();
    pictures_ = found;
    seq_.columns = seq_.rows = 0;
    if (seq_.name.empty() || seq_.name == "New_Effect")
        seq_.name = baseName(dir);
    makeSequence();
}

// Shows the folder again when one of its files changed
void FxPanel::checkFolder()
{
    const double now = double(SDL_GetTicks()) / 1000;
    if (folder_.empty() || (folder_checked_ > 0 && now < folder_checked_ + 0.5))
        return;
    folder_checked_ = now + 0.001;
    std::string stamp;
    std::error_code ec;
    for (const fs::directory_entry& f : fs::directory_iterator(fs::u8path(folder_), ec))
        // the cast: the count is a 128-bit integer in libc++ (macOS), which to_string does not take
        stamp += f.path().filename().u8string() +
                 std::to_string((long long)f.last_write_time(ec).time_since_epoch().count()) + "/" +
                 std::to_string(f.file_size(ec)) + ";";
    if (stamp == folder_stamp_)
        return;
    folder_stamp_ = stamp;
    folder_error_.clear();
    FxImport fx;
    if (!importFx(folder_, &fx_.lib, fxTextures(game_, ""), false, &fx, &folder_error_))
        return; // the last good state stays on the screen
    folder_fx_ = fx;
    own_textures_.clear();
    for (const ImportedTexture& t : fx.textures)
        own_textures_[t.file_name] = t.image;
    name_ = fx.lib.effects[0].name;
    show(fx.lib);
}

void FxPanel::makeSequence()
{
    seq_error_.clear();
    FxImport fx;
    if (!fxFromSequence(pictures_, seq_, &fx, &seq_error_))
        return;
    seq_fx_ = fx;
    own_textures_.clear();
    for (const ImportedTexture& t : fx.textures)
        own_textures_[t.file_name] = t.image;
    name_ = seq_.name;
    show(fx.lib);
}

void FxPanel::toMod(const FxImport& fx)
{
    std::vector<std::string> files;
    std::string err;
    if (!require_mod())
        return;
    if (!writeFxToMod(fx, mod_dir_, &files, &err))
        return log(2, err);
    for (const std::string& n : fx.notes)
        log(1, n);
    for (const std::string& f : files)
        log(0, std::string(tr("Written into the mod: ", "已寫入 Mod：")) + f);
    mod_changed();
}

// ---------------------------------------------------------------- the list

void FxPanel::drawList()
{
    load();
    if (!game_ || !error_.empty()) {
        ImGui::TextWrapped("%s", !game_ ? tr("No game folder yet: File > Game folder.", "還沒有遊戲資料夾：檔案 > 遊戲資料夾。")
                                        : error_.c_str());
        return;
    }
    if (ImGui::Button(tr("Open an effect folder...", "開啟特效資料夾...")))
        ask(ImportFrom);
    ImGui::SetItemTooltip("%s", tr("A folder exported here or with mc2mod fx export, changed or not.",
                                   "用這裡或 mc2mod fx export 匯出的資料夾。"));
    ImGui::SameLine();
    if (ImGui::Button(tr("New from pictures...", "用連續圖片新增...")))
        ask(Pictures);
    ImGui::SetItemTooltip("%s", tr("A folder of numbered pictures from EmberGen, Blender, Houdini, After Effects...",
                                   "EmberGen、Blender、Houdini、After Effects 等軟體輸出的編號圖片資料夾。"));
    ImGui::SameLine();
    if (ImGui::Button(tr("New from a sheet...", "用圖集新增...")))
        ask(Sheet);
    ImGui::SetItemTooltip("%s", tr("One picture with all frames in a grid (sprite sheet).", "一張排滿所有畫面的圖集（sprite sheet）。"));

    if (ImGui::CollapsingHeader(tr("Effects", "特效"), ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##fxfilter", tr("Search", "搜尋"), &filter_);
        ImGui::BeginChild("fxlist", ImVec2(0, ImGui::GetContentRegionAvail().y * 0.45f), ImGuiChildFlags_Borders);
        auto row = [&](const std::string& name) {
            const bool mine = std::any_of(mod_effects_.begin(), mod_effects_.end(),
                                          [&](const std::string& m) { return lower(m) == lower(name); });
            std::string used;
            for (const FxWeapon& w : fx_.weapons) {
                FxWeapon copy = w;
                for (int k = 0; k < 4; ++k)
                    if (lower(*slotOf(&copy, k)) == lower(name))
                        used += (used.empty() ? "" : ", ") + w.label;
            }
            if (lower(name + " " + used).find(lower(filter_)) == std::string::npos)
                return;
            if (mine)
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.9f, 0.6f, 1));
            if (ImGui::Selectable(name.c_str(), lower(name) == lower(name_)))
                open(name);
            if (mine)
                ImGui::PopStyleColor();
            if (!used.empty()) {
                ImGui::SetItemTooltip("%s", used.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("%s", used.c_str());
            }
        };
        for (const std::string& m : mod_effects_)
            if (!fx_.named.count(fx_.lib.find(m) >= 0 ? fx_.lib.effects[size_t(fx_.lib.find(m))].name : m))
                row(m);
        for (const std::string& n : fx_.named)
            row(n);
        ImGui::EndChild();
    }
    if (ImGui::CollapsingHeader(tr("Weapons", "武器"), ImGuiTreeNodeFlags_DefaultOpen))
        drawWeapons();
}

void FxPanel::drawWeapons()
{
    const std::string now = weapon_ >= 0 ? edit_.label : std::string(tr("Choose a weapon", "選擇武器"));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##weapon", now.c_str(), ImGuiComboFlags_HeightLarge)) {
        for (size_t i = 0; i < fx_.weapons.size(); ++i) {
            const FxWeapon& w = fx_.weapons[i];
            if (w.label.empty() || w.label == "NONE" || !w.row)
                continue;
            ImGui::PushID(int(i));
            if (ImGui::Selectable(w.label.c_str(), weapon_ == int(i))) {
                weapon_ = int(i);
                setMod(mod_dir_);
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (weapon_ < 0)
        return;
    const FxWeapon& original = fx_.weapons[size_t(weapon_)];
    ImGui::BeginChild("weapon", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()));
    static const char* const en[] = {"In flight", "Muzzle flash", "Hit", "Miss"};
    static const char* const zh[] = {"飛行中", "槍口閃光", "命中", "未命中"};
    for (int k = 0; k < 4; ++k) {
        std::string* s = slotOf(&edit_, k);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
        if (ImGui::BeginCombo(tr(en[k], zh[k]), s->c_str(), ImGuiComboFlags_HeightLarge)) {
            if (ImGui::Selectable("NONE", *s == "NONE"))
                *s = "NONE";
            std::set<std::string> names = fx_.named;
            names.insert(mod_effects_.begin(), mod_effects_.end());
            for (const std::string& n : names)
                if (ImGui::Selectable(n.c_str(), lower(n) == lower(*s)))
                    *s = n;
            ImGui::EndCombo();
        }
    }
    if (original.object > 0) {
        ImGui::SeparatorText(original.beam ? tr("Beam", "光束") : tr("Shot", "彈體"));
        for (const FxBoltKey& k : fxBoltKeys()) {
            // settings the game's own data does not have stay out of the way
            if (!original.look.count(k.name) && !edit_.look.count(k.name))
                continue;
            std::string& v = edit_.look[k.name];
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
            if (!strcmp(k.type, "ul")) {
                const uint32_t c = uint32_t(strtoul(v.c_str(), nullptr, 0));
                float rgb[3] = {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255};
                if (ImGui::ColorEdit3(k.name, rgb)) {
                    char buf[16];
                    snprintf(buf, sizeof(buf), "0x%02x%02x%02x", int(rgb[0] * 255 + 0.5f), int(rgb[1] * 255 + 0.5f),
                             int(rgb[2] * 255 + 0.5f));
                    v = buf;
                }
            } else {
                ImGui::InputText(k.name, &v);
            }
        }
    }
    ImGui::EndChild();
    if (ImGui::Button(tr("Save into the mod", "存入 Mod")) && require_mod()) {
        std::string err;
        if (writeModWeapon(mod_dir_, edit_, original, &err)) {
            log(0, original.label + tr(": saved", "：已儲存"));
            mod_changed();
        } else {
            log(2, original.label + ": " + err);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("As in the game", "恢復原版")))
        edit_ = original;
}

void FxPanel::drawSequence()
{
    bool changed = false;
    ImGui::Text("%zu %s", pictures_.size(), tr("pictures", "張圖片"));
    changed |= ImGui::InputText(tr("Name of the effect", "特效名稱"), &seq_.name);
    if (pictures_.size() == 1) {
        int grid[2] = {seq_.columns, seq_.rows};
        if (ImGui::InputInt2(tr("Columns, rows", "欄數、列數"), grid)) {
            seq_.columns = std::max(grid[0], 1);
            seq_.rows = std::max(grid[1], 1);
            changed = true;
        }
        changed |= ImGui::InputInt(tr("Pictures used (0 = all)", "使用張數（0 = 全部）"), &seq_.frames);
    }
    changed |= ImGui::InputFloat(tr("Pictures per second", "每秒張數"), &seq_.fps, 1, 5, "%.1f");
    changed |= ImGui::InputFloat(tr("Height", "高度"), &seq_.height, 1, 10, "%.1f");
    changed |= ImGui::InputFloat(tr("Raise the centre by", "中心往上移"), &seq_.up, 1, 10, "%.1f");
    changed |= ImGui::Checkbox(tr("Glow (for flames on black)", "發光疊加（黑底火焰用）"), &seq_.additive);
    if (changed)
        makeSequence();
    if (!seq_error_.empty()) {
        ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", seq_error_.c_str());
        return;
    }
    static const char* const en[] = {"In flight", "Muzzle flash", "Hit", "Miss"};
    static const char* const zh[] = {"飛行中", "槍口閃光", "命中", "未命中"};
    const std::string none = tr("(only add the effect)", "（只加入特效）");
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.4f);
    if (ImGui::BeginCombo("##seqweapon", seq_weapon_ ? fx_.weapons[size_t(seq_weapon_)].label.c_str() : none.c_str())) {
        if (ImGui::Selectable(none.c_str(), !seq_weapon_))
            seq_weapon_ = 0;
        for (size_t i = 1; i < fx_.weapons.size(); ++i)
            if (!fx_.weapons[i].label.empty() && fx_.weapons[i].label != "NONE") {
                ImGui::PushID(int(i));
                if (ImGui::Selectable(fx_.weapons[i].label.c_str(), seq_weapon_ == int(i)))
                    seq_weapon_ = int(i);
                ImGui::PopID();
            }
        ImGui::EndCombo();
    }
    if (seq_weapon_) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.4f);
        if (ImGui::BeginCombo("##seqslot", tr(en[seq_slot_], zh[seq_slot_]))) {
            for (int k = 0; k < 4; ++k)
                if (ImGui::Selectable(tr(en[k], zh[k]), k == seq_slot_))
                    seq_slot_ = k;
            ImGui::EndCombo();
        }
    }
    if (ImGui::Button(tr("Put into the mod", "放進 Mod")) && require_mod()) {
        const FxImport fx = seq_fx_;
        toMod(fx);
        if (seq_weapon_) {
            const FxWeapon& original = fx_.weapons[size_t(seq_weapon_)];
            FxWeapon w = original;
            std::string err;
            if (readModWeapon(mod_dir_, &w, &err)) {
                *slotOf(&w, seq_slot_) = seq_.name;
                if (writeModWeapon(mod_dir_, w, original, &err))
                    log(0, original.label + ": " + kSlots[seq_slot_] + " = " + seq_.name);
            }
            if (!err.empty())
                log(2, err);
            mod_changed();
        }
    }
}

// ----------------------------------------------------------------- preview

SDL_Texture* FxPanel::texture(const std::string& name, bool opaque)
{
    const std::string key = lower(name) + (opaque ? "|" : "");
    auto it = textures_.find(key);
    if (it != textures_.end())
        return it->second;
    SDL_Texture*& t = textures_[key];
    t = nullptr;
    Image img;
    const std::string file = lower(name) + ".tga";
    auto own = own_textures_.find(file);
    if (own != own_textures_.end())
        img = own->second;
    else if (!fxTextures(game_, mod_dir_)(file, &img))
        return nullptr;
    if (opaque) // the glow of "add" does not look at the picture's alpha
        for (size_t i = 3; i < img.rgba.size(); i += 4)
            img.rgba[i] = 255;
    t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h);
    if (t) {
        SDL_UpdateTexture(t, nullptr, img.rgba.data(), img.w * 4);
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    }
    return t;
}

SDL_Texture* FxPanel::render(int w, int h)
{
    w = std::max(w, 16);
    h = std::max(h, 16);
    if (!target_ || tw_ != w || th_ != h) {
        if (target_)
            SDL_DestroyTexture(target_);
        target_ = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
        tw_ = w;
        th_ = h;
    }
    if (!target_)
        return nullptr;
    SDL_Texture* prev = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, target_);
    static const uint8_t back[][3] = {{18, 20, 26}, {74, 84, 52}, {150, 132, 98}, {128, 140, 156}};
    SDL_SetRenderDrawColor(renderer, back[background_][0], back[background_][1], back[background_][2], 255);
    SDL_RenderClear(renderer);

    const float dist = radius_ * 2.6f / zoom_, focal = float(std::min(w, h)) * 1.2f;
    const float cy = std::cos(yaw_), sy = std::sin(yaw_), cp = std::cos(pitch_), sp = std::sin(pitch_);
    // x points left in effects: the camera looks along +z of its own axes
    const float dir[3] = {sy * cp, -sp, cy * cp};
    const float right[3] = {-cy, 0, sy}, up[3] = {sy * sp, cp, cy * sp};
    const float camera[3] = {-dir[0] * dist, -dir[1] * dist, -dir[2] * dist};
    auto project = [&](const float* p, SDL_FPoint* s) {
        float x = 0, y = 0, z = 0;
        for (int k = 0; k < 3; ++k) {
            const float d = p[k] - camera[k];
            x += d * right[k];
            y += d * up[k];
            z += d * dir[k];
        }
        s->x = float(w) * 0.5f + x * focal / std::max(z, 0.01f);
        s->y = float(h) * 0.5f - y * focal / std::max(z, 0.01f);
        return z > dist * 0.02f ? z : -1.0f;
    };
    if (grid_) {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 40);
        const float r = radius_ * 1.2f;
        for (int i = -5; i <= 5; ++i)
            for (int side = 0; side < 2; ++side) {
                const float at = r * float(i) / 5;
                const float a[3] = {side ? at : -r, 0, side ? -r : at}, b[3] = {side ? at : r, 0, side ? r : at};
                SDL_FPoint pa, pb;
                if (project(a, &pa) > 0 && project(b, &pb) > 0)
                    SDL_RenderLine(renderer, pa.x, pa.y, pb.x, pb.y);
            }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }

    std::vector<FxTriangle> tris;
    player_.draw(camera, &tris);
    struct Tri {
        const FxTriangle* t;
        float depth;
        SDL_FPoint p[3];
    };
    std::vector<Tri> order;
    for (const FxTriangle& t : tris) {
        Tri s;
        s.t = &t;
        s.depth = 0;
        bool ok = true;
        for (int k = 0; k < 3; ++k) {
            const float z = project(t.pos[k], &s.p[k]);
            ok = ok && z > 0;
            s.depth += z;
        }
        if (t.point) {
            s.p[1].x += 2;
            s.p[2].y += 2;
        }
        if (ok)
            order.push_back(s);
    }
    std::stable_sort(order.begin(), order.end(), [](const Tri& a, const Tri& b) {
        return a.t->priority != b.t->priority ? a.t->priority < b.t->priority : a.depth > b.depth;
    });
    std::vector<SDL_Vertex> batch;
    std::string batch_texture;
    int batch_blend = -1;
    auto flush = [&] {
        if (!batch.empty()) {
            const bool add = batch_blend == FxLook::Add || batch_blend == FxLook::AddKeep;
            SDL_Texture* t = batch_texture.empty() ? nullptr : texture(batch_texture, add || batch_blend == FxLook::Off);
            const SDL_BlendMode mode = add || batch_blend == FxLook::AlphaAdd ? SDL_BLENDMODE_ADD
                                       : batch_blend == FxLook::Alpha          ? SDL_BLENDMODE_BLEND
                                       : batch_blend == FxLook::Premultiplied  ? SDL_BLENDMODE_BLEND_PREMULTIPLIED
                                                                               : SDL_BLENDMODE_NONE;
            if (t)
                SDL_SetTextureBlendMode(t, mode);
            SDL_SetRenderDrawBlendMode(renderer, mode); // for triangles without a texture
            SDL_RenderGeometry(renderer, t, batch.data(), int(batch.size()), nullptr, 0);
        }
        batch.clear();
    };
    for (const Tri& s : order) {
        if (s.t->texture != batch_texture || s.t->blend != batch_blend) {
            flush();
            batch_texture = s.t->texture;
            batch_blend = s.t->blend;
        }
        const bool full = batch_blend != FxLook::Alpha && batch_blend != FxLook::AlphaAdd && batch_blend != FxLook::Premultiplied;
        for (int k = 0; k < 3; ++k) {
            SDL_Vertex v;
            auto c = [&](int i) { return std::min(std::max(s.t->rgba[k][i], 0.0f), 1.0f); };
            v.position = s.p[k];
            v.color = SDL_FColor{c(0), c(1), c(2), full ? 1.0f : c(3)};
            v.tex_coord = SDL_FPoint{s.t->uv[k][0], s.t->uv[k][1]};
            batch.push_back(v);
        }
    }
    flush();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderTarget(renderer, prev);
    return target_;
}

void FxPanel::drawPreview()
{
    checkFolder();
    if (lib_.effects.empty()) {
        ImGui::TextWrapped("%s", tr("Choose an effect in the list to see it. Export it to change it in other programs; "
                                    "the preview follows your changes.",
                                    "從清單選擇特效來預覽。匯出後可用其他軟體修改，預覽會跟著更新。"));
        return;
    }
    ImGui::TextUnformatted(name_.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("%zu %s, %.1f s", lib_.effects.size(), tr("parts", "個部分"), length_);
    if (!folder_.empty()) {
        ImGui::TextWrapped("%s %s", tr("Shown from", "預覽來源"), folder_.c_str());
        if (!folder_error_.empty())
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", folder_error_.c_str());
        else if (ImGui::Button(tr("Put into the mod", "放進 Mod")))
            toMod(FxImport(folder_fx_));
        ImGui::SameLine();
        if (ImGui::Button(tr("Open the folder", "開啟資料夾"))) {
            std::error_code ec;
            const std::string p = fs::absolute(fs::u8path(folder_), ec).generic_u8string();
            SDL_OpenURL(("file://" + std::string(p[0] == '/' ? "" : "/") + p).c_str());
        }
    } else if (!pictures_.empty()) {
        drawSequence();
    } else {
        if (ImGui::Button(tr("Export to change it...", "匯出來修改...")))
            ask(ExportTo);
        ImGui::SetItemTooltip("%s", tr("Writes effect.txt (settings), pictures as PNG and shapes as .glb.",
                                       "寫出 effect.txt（設定）、PNG 圖片和 .glb 模型。"));
        std::error_code ec;
        const std::string file = joinPath(joinPath(mod_dir_, "content"), fxFileName(name_));
        if (!mod_dir_.empty() && fs::exists(fs::u8path(file), ec)) {
            ImGui::SameLine();
            if (ImGui::Button(tr("Remove from mod", "從 Mod 移除"))) {
                fs::remove(fs::u8path(file), ec);
                log(0, std::string(tr("Removed from the mod: ", "已從 Mod 移除：")) + fxFileName(name_));
                mod_changed();
                if (fx_.lib.find(name_) >= 0)
                    open(name_);
            }
        }
    }
    ImGui::Separator();

    // how it plays
    if (ImGui::Button(playing_ ? tr("Pause", "暫停") : tr("Play", "播放"))) {
        playing_ = !playing_;
        if (playing_ && player_.finished())
            restart();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("Again", "重播"))) {
        ++seed_;
        restart();
        playing_ = true;
    }
    ImGui::SameLine();
    ImGui::Checkbox(tr("Repeat", "重複"), &loop_);
    ImGui::SameLine();
    float at = float(std::min(player_.time(), length_));
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##time", &at, 0, float(length_), "%.2f s")) {
        playing_ = false;
        restart();
        player_.advance(double(at));
    }
    const char* backs[] = {tr("Night", "夜晚"), tr("Grass", "草地"), tr("Sand", "沙地"), tr("Sky", "天空")};
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
    ImGui::Combo(tr("Background", "背景"), &background_, backs, 4);
    ImGui::SameLine();
    ImGui::Checkbox(tr("Ground lines", "地面格線"), &grid_);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    if (ImGui::SliderFloat(tr("Flying speed", "飛行速度"), &speed_, 0, 1000, "%.0f"))
        restart();
    ImGui::SetItemTooltip("%s", tr("Trails only show when the effect moves, as on a missile.", "尾跡類特效要移動才看得到，例如飛彈。"));
    if (playing_) {
        player_.advance(std::min(double(ImGui::GetIO().DeltaTime), 0.1));
        if (player_.finished() || player_.time() > length_ + 0.3) {
            if (loop_) {
                ++seed_;
                restart();
            } else {
                playing_ = false;
            }
        }
    }
    const float w = ImGui::GetContentRegionAvail().x;
    const float h = std::max(200.0f, ImGui::GetContentRegionAvail().y - ImGui::GetTextLineHeightWithSpacing() * 1.2f);
    if (SDL_Texture* t = render(int(w), int(h))) {
        ImGui::Image((ImTextureID)(intptr_t)t, ImVec2(w, h));
        if (ImGui::IsItemHovered()) {
            const ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                yaw_ += io.MouseDelta.x * 0.01f;
                pitch_ = std::max(-1.5f, std::min(1.5f, pitch_ + io.MouseDelta.y * 0.01f));
            }
            if (io.MouseWheel != 0)
                zoom_ = std::max(0.2f, std::min(8.0f, zoom_ * (io.MouseWheel > 0 ? 1.1f : 0.9f)));
        }
    }
    ImGui::TextDisabled("%s", tr("Drag to rotate, wheel to zoom.", "拖曳旋轉，滾輪縮放。"));
}

} // namespace studio
