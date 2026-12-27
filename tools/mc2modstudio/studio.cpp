// SPDX-License-Identifier: GPL-3.0-only
// The mod studio's interface (F1-F4). Layout: menu bar, notices (updates,
// game version), the mod panel on the left, the game file browser in the
// middle, the selected file on the right and the log at the bottom.

#include "studio.h"

#include "mk_anim.h"
#include "mk_assimp.h"
#include "mk_parts.h"
#include "fxpanel.h"
#include "preview3d.h"

#include "mc2_version.h"
#include "mk_audio.h"
#include "mk_font.h"
#include "mk_fst.h"
#include "mk_image.h"
#include "mk_json.h"
#include "mk_links.h"
#include "mk_model.h"
#include "mk_pak.h"
#include "mk_project.h"
#include "mk_shader.h"
#include "mk_text.h"
#include "string_table.h"
#include "update/gos_update.h"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>

namespace fs = std::filesystem;
using namespace mc2mk;

namespace studio {

// ------------------------------------------------------------- language

static bool g_zh = false;
// Every interface text is given in both languages where it is used.
static const char* L(const char* en, const char* zh)
{
    return g_zh ? zh : en;
}
static std::string LS(const char* en, const char* zh)
{
    return L(en, zh);
}

// The setting is "auto" (as the system), "en" or "zh-TW"; "" when the text is none of them
static std::string languageSetting(const std::string& s)
{
    if (s == "zh" || s == "zh-TW" || s == "zh-tw")
        return "zh-TW";
    return s == "en" || s == "auto" ? s : std::string();
}

// The first language of the system: Chinese or, for every other one, English
static std::string systemLanguage()
{
    int n = 0;
    SDL_Locale** loc = SDL_GetPreferredLocales(&n);
    const bool zh = loc && n > 0 && loc[0]->language && !strcmp(loc[0]->language, "zh");
    SDL_free(loc);
    return zh ? "zh-TW" : "en";
}

// ----------------------------------------------------------------- app

enum class DialogPurpose {
    None, GameDir, ModsDir, ExportPng, ImportImage, ExportModel, ImportModel, ExportAnim, ImportAnim, ImportSound, ExportFile, BakeTtf,
    ExtendTtf, CharsFile, PakUnpack, PakPack, PackageZip, FxExport, FxFolder, FxPictures, FxSheet
};

struct LogLine {
    int level; // 0 info, 1 warning, 2 error
    std::string text;
};

struct Selected {
    std::string path; // game path
    AssetKind kind = AssetKind::Other;
    bool in_mod = false, in_game = false;
    Bytes game_data, mod_data;
    // images
    Image game_img, mod_img;
    SDL_Texture* game_tex = nullptr;
    SDL_Texture* mod_tex = nullptr;
    std::string image_error;
    // text
    std::string text, text_saved;
    std::vector<std::string> text_notes;
    // models
    TglModel model;
    std::string model_error;
    // animations: of an .agl file, or the one playing on a model
    AglAnimation anim;
    std::string anim_path, anim_model;     // game paths
    std::vector<std::string> model_anims;  // the .agl files that move this model
    std::vector<std::string> anim_missing; // parts it moves that the model lacks
    float anim_time = 0;
    bool anim_playing = true;
    // fonts
    BitmapFont font;
    bool font_ok = false;
    std::string font_sample = "MechCommander 2 - 0123456789";
    SDL_Texture* font_tex = nullptr;
    std::string font_rendered;
    // sound
    AudioFormat sound;
    bool sound_ok = false;
};

// A model being imported: shown before it is written into the mod when parts
// have to be matched or something needs a look.
struct ModelImport {
    std::string file; // "" = none
    bool has_original = false;
    TglModel original;
    ModelImportOptions options;
    GltfImport result;
    bool variants = true; // also as the far and shadow models
};

class App {
public:
    App(SDL_Window* w, SDL_Renderer* r, const Options& o);
    ~App();
    void draw();
    void drop(const std::string& path);
    void applyLanguage(); // from the setting and the system
    bool quit = false;

private:
    // settings
    void loadSettings();
    void setLanguage(const char* setting);
    void saveSettings();
    std::string settingsPath() const;
    // game and mods
    void openGame(const std::string& dir);
    void scanMods();
    void openMod(const std::string& id);
    void refreshModFiles();
    void select(const std::string& path);
    void clearSelection();
    void reloadSelection() { const std::string p = sel_.path; select(p); }
    // panels
    void drawMenu();
    void drawNotices();
    void drawModPanel();
    void drawBrowser();
    void drawInspector();
    void drawLog();
    void drawNewModPopup();
    void drawImage(const char* title, SDL_Texture* tex, const Image& img, float max_w);
    void drawTexturePanel();
    void drawModelPanel();
    void drawTextPanel();
    void drawFontPanel();
    void drawSoundPanel();
    void drawShaderPanel();
    void drawPakPanel();
    // game text (F7)
    void drawGameText();
    void loadTextLayer();
    bool saveModText(std::string* error);
    bool setModText(const std::string& name, const std::string& text);
    std::string modTextPath() const;
    // actions
    void log(int level, const std::string& text);
    void openDialog(DialogPurpose p, bool save, bool folder, const char* filter_name, const char* patterns,
                    const std::string& default_name = std::string());
    void handleDialog(DialogPurpose p, const std::string& path);
    bool requireMod();
    void addToMod(const std::string& game_path);
    void removeFromMod(const std::string& game_path);
    void importImage(const std::string& file);
    void startModelImport(const std::string& file);
    void rerunModelImport();
    void finishModelImport();
    void drawModelImport();
    void importAnim(const std::string& file);
    void playAnim(const std::string& agl);
    void drawAnimControls();
    void drawAnimPanel();
    void drawPreview(float share);
    void exportModelTo(const std::string& file, bool with_animation);
    void importSound(const std::string& file);
    void saveText();
    void checkModNow();
    void buildShadersNow();
    void launchGame();
    void packageMod(const std::string& zip);
    SDL_Texture* makeTexture(const Image& img);
    bool readCurrent(const std::string& game_path, Bytes* out); // mod first, then game
    std::map<std::string, Image> modelTextures(const TglModel& m);
    void playSound(const Bytes& data);

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    Options opts_;
    std::string game_dir_, mods_dir_, user_dir_;
    std::string lang_ = "auto"; // see languageSetting()
    bool cjk_font_ = false;
    GameFiles game_;
    bool game_ok_ = false;
    std::string game_version_;
    std::vector<std::string> all_paths_; // game files + mod-only files, sorted
    // mods
    std::vector<mc2mod::ModManifest> mods_;
    std::string mod_id_, mod_dir_;
    mc2mod::ModManifest manifest_;
    std::set<std::string> mod_files_;
    // client / game part of each mod file (mc2mod::classifyModFile)
    std::map<std::string, mc2mod::PartInfo> mod_parts_;
    CheckResult check_;
    bool check_done_ = false;
    std::string new_id_, new_name_;
    bool new_from_kit_ = false;
    std::string starterKit() const;
    bool createMod(const std::string& id, const std::string& name, bool from_kit);
    bool open_new_popup_ = false;
    // browser
    std::string filter_;
    int kind_filter_ = 0; // 0 = all, else AssetKind + 1
    bool only_mod_ = false;
    Selected sel_;
    ModelPreview preview_;
    ModelImport import_;
    int model_format_ = 0;            // index into the formats of the export buttons
    std::map<std::string, std::string> anim_models_; // .agl -> .tgl of the game
    bool anim_models_ready_ = false;
    float img_zoom_ = 1.0f;
    int bake_size_ = 14;
    std::string extra_chars_;
    // game text: the language being changed, the game's own text in it and
    // the mod's entries (name -> text)
    bool text_tab_ = false;
    std::vector<std::string> text_langs_;
    std::string text_lang_ = "en", text_loaded_for_, text_filter_, text_sel_, text_edit_;
    std::map<std::string, std::string> game_text_, mod_text_;
    std::vector<std::string> text_file_problems_;
    // effects (F17)
    FxPanel fx_;
    bool fx_tab_ = false, fx_shown_ = false;
    void setUpEffects();
    // log
    std::vector<LogLine> log_;
    // dialogs (results arrive from SDL, possibly on another thread)
    std::mutex dlg_mutex_;
    std::vector<std::pair<DialogPurpose, std::string> > dlg_results_;
    std::string dlg_patterns_; // keeps the filter strings alive
    std::string dlg_name_;
    // updates
    bool update_started_ = false;
    bool update_hidden_ = false;
    // audio
    SDL_AudioStream* audio_ = nullptr;
    int frame_ = 0;
};

// ------------------------------------------------------------- settings

static std::string userDir()
{
    if (const char* env = SDL_getenv("MC2_USER_DIR"))
        return env;
    char* pref = SDL_GetPrefPath("", "MechCommander2");
    std::string dir = pref ? pref : ".";
    SDL_free(pref);
    while (dir.size() > 1 && (dir.back() == '/' || dir.back() == '\\'))
        dir.pop_back();
    return dir;
}

std::string App::settingsPath() const
{
    return joinPath(user_dir_, "modstudio.json");
}

void App::loadSettings()
{
    std::string text;
    Json j;
    if (!readText(settingsPath(), &text) || !Json::parse(text, &j, nullptr))
        return;
    if (j["language"].isString()) {
        const std::string l = languageSetting(j["language"].str());
        lang_ = l.empty() ? "auto" : l;
    } else if (j["lang"].isString()) {
        // older versions: the language of the first start was kept like a
        // chosen one: only one that differs from the system was chosen
        const std::string l = languageSetting(j["lang"].str());
        lang_ = l.empty() || l == systemLanguage() ? "auto" : l;
    }
    if (!opts_.screenshot.empty())
        return; // the same picture whatever was open last
    game_dir_ = j["game_dir"].str();
    mods_dir_ = j["mods_dir"].str();
    mod_id_ = j["mod"].str();
}

// Without a font for it Chinese would be boxes: English then, but the
// setting stays
void App::applyLanguage()
{
    g_zh = cjk_font_ && (lang_ == "auto" ? systemLanguage() : lang_) == "zh-TW";
}

void App::setLanguage(const char* setting)
{
    lang_ = setting;
    applyLanguage();
    saveSettings();
}

void App::saveSettings()
{
    if (!opts_.screenshot.empty())
        return;
    Json j = Json::object();
    j.set("game_dir", game_dir_);
    j.set("mods_dir", mods_dir_);
    j.set("mod", mod_id_);
    j.set("language", lang_);
    writeText(settingsPath(), j.dump(true) + "\n");
}

// --------------------------------------------------------------- set up

App::App(SDL_Window* w, SDL_Renderer* r, const Options& o) : window_(w), renderer_(r), opts_(o)
{
    setUpEffects();
    user_dir_ = userDir();
    std::error_code ec;
    fs::create_directories(user_dir_, ec);
    loadSettings();
    if (!opts_.lang.empty())
        lang_ = languageSetting(opts_.lang).empty() ? "en" : languageSetting(opts_.lang);
    const bool want_zh = (lang_ == "auto" ? systemLanguage() : lang_) == "zh-TW";

    // UI font with Chinese characters from the system, if there is one
    ImGuiIO& io = ImGui::GetIO();
    static const char* const cjk[] = {"C:/Windows/Fonts/msjh.ttc", "C:/Windows/Fonts/msjh.ttf",
                                      "C:/Windows/Fonts/mingliu.ttc",
                                      "/System/Library/Fonts/PingFang.ttc",
                                      "/System/Library/Fonts/STHeiti Medium.ttc",
                                      "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                                      "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
                                      "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
                                      "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
                                      "/usr/share/fonts/wenquanyi/wqy-microhei/wqy-microhei.ttc"};
    if (opts_.screenshot.empty() || want_zh)
        for (const char* p : cjk)
            if (fs::exists(p, ec) && io.Fonts->AddFontFromFileTTF(p, 17.0f)) {
                cjk_font_ = true;
                break;
            }
    if (!cjk_font_) {
        io.Fonts->AddFontDefault();
        if (want_zh)
            log(1, "No Chinese font found on this system: the interface is in English.");
    }
    applyLanguage();
    if (!opts_.screenshot.empty())
        fprintf(stderr, "interface language: %s\n", g_zh ? "zh-TW" : "en");

    // where the game is: next to the studio, else the last one used
    if (!opts_.game_dir.empty())
        game_dir_ = opts_.game_dir;
    if (game_dir_.empty() || findGameDataDir(game_dir_).empty()) {
        const char* base = SDL_GetBasePath();
        const std::string found = base ? findGameDataDir(base) : std::string();
        if (!found.empty())
            game_dir_ = found;
    }
    if (!opts_.mods_dir.empty())
        mods_dir_ = opts_.mods_dir;
    if (mods_dir_.empty())
        mods_dir_ = joinPath(user_dir_, "mods");
    fs::create_directories(mods_dir_, ec);
    if (!game_dir_.empty())
        openGame(game_dir_);
    else
        log(1, LS("Choose the game folder (File > Game folder).", "請選擇遊戲資料夾（檔案 > 遊戲資料夾）。"));
    scanMods();
    if (!opts_.new_from_kit.empty())
        createMod(opts_.new_from_kit, "", true);
    if (!opts_.open_mod.empty())
        mod_id_ = opts_.open_mod;
    if (!mod_id_.empty())
        openMod(mod_id_);
    if (!opts_.select.empty())
        select(opts_.select);
    if (!opts_.fx.empty()) {
        fx_tab_ = fx_shown_ = true;
        fx_.open(opts_.fx);
    }
    if (!opts_.import_file.empty())
        drop(opts_.import_file);
    if (opts_.fx_time >= 0)
        fx_.hold(opts_.fx_time);
    if (!opts_.text_lang.empty()) {
        text_tab_ = true;
        text_lang_ = opts_.text_lang;
        text_filter_ = opts_.text_search;
        loadTextLayer();
        if (!opts_.set_text.empty()) {
            const size_t eq = opts_.set_text.find('=');
            if (eq != std::string::npos)
                setModText(opts_.set_text.substr(0, eq), opts_.set_text.substr(eq + 1));
        }
    }

    if (opts_.update_check && !gos_update::disabledByEnvironment()) {
        gos_update::Config cfg;
        cfg.currentVersion = MC2_VERSION;
        cfg.statePath = joinPath(user_dir_, "update.ini");
        gos_update::startCheck(cfg);
        update_started_ = true;
    }
}

App::~App()
{
    clearSelection();
    if (audio_)
        SDL_DestroyAudioStream(audio_);
    saveSettings();
}

void App::log(int level, const std::string& text)
{
    log_.push_back(LogLine{level, text});
    if (log_.size() > 500)
        log_.erase(log_.begin());
    fprintf(stderr, "%s%s\n", level == 2 ? "error: " : level == 1 ? "warning: " : "", text.c_str());
}

void App::openGame(const std::string& dir)
{
    std::string err;
    game_ok_ = game_.scan(dir, &err);
    if (!game_ok_) {
        log(2, err);
        return;
    }
    anim_models_ready_ = false;
    game_dir_ = dir;
    size_t archives = game_.archives().size();
    log(0, LS("Game folder: ", "遊戲資料夾：") + dir + " (" + std::to_string(game_.files().size()) +
               LS(" files, ", " 個檔案，") + std::to_string(archives) + LS(" archives)", " 個封存檔）"));
    game_version_ = gameVersion(dir);
    if (game_version_.empty())
        log(1, LS("The game executable (mc2) was not found or did not start; launching is disabled.",
                  "找不到遊戲執行檔（mc2）或無法執行，不能從工具啟動遊戲。"));
    else if (game_version_ != MC2_VERSION)
        log(1, LS("The game is version ", "遊戲版本是 ") + game_version_ + LS(", the studio ", "，工具是 ") +
                   MC2_VERSION + LS(". Checks may not match what the game does.", "。檢查結果可能和遊戲實際行為不同。"));
    fx_.setGame(&game_);
    refreshModFiles();
}

void App::scanMods()
{
    mods_.clear();
    mc2mod::ModRegistry reg;
    reg.scan(mods_dir_);
    for (const mc2mod::ModManifest* m : reg.all())
        mods_.push_back(*m);
    for (const std::string& e : reg.errors())
        log(1, e);
}

void App::openMod(const std::string& id)
{
    for (const mc2mod::ModManifest& m : mods_)
        if (m.id == id) {
            mod_id_ = id;
            mod_dir_ = m.dir;
            manifest_ = m;
            check_done_ = false;
            refreshModFiles();
            saveSettings();
            return;
        }
    log(1, LS("Mod not found: ", "找不到 Mod：") + id);
    mod_id_.clear();
    mod_dir_.clear();
}

void App::refreshModFiles()
{
    mod_files_.clear();
    mod_parts_.clear();
    if (!mod_dir_.empty())
        for (const std::string& p : modFiles(mod_dir_)) {
            mod_files_.insert(p);
            mod_parts_[p] = mc2mod::classifyModFile(p, joinPath(joinPath(mod_dir_, "content"), p));
        }
    std::set<std::string> all;
    for (const auto& kv : game_.files())
        all.insert(kv.first);
    all.insert(mod_files_.begin(), mod_files_.end());
    all_paths_.assign(all.begin(), all.end());
    fx_.setMod(mod_dir_);
}

void App::setUpEffects()
{
    fx_.renderer = renderer_;
    fx_.tr = [](const char* en, const char* zh) { return L(en, zh); };
    fx_.log = [this](int level, const std::string& text) { log(level, text); };
    fx_.require_mod = [this] { return requireMod(); };
    fx_.mod_changed = [this] { refreshModFiles(); };
    fx_.ask = [this](FxPanel::Dialog d) {
        if (d == FxPanel::Sheet)
            openDialog(DialogPurpose::FxSheet, false, false, L("Pictures", "圖片"),
                       "png;tga;psd;jpg;jpeg;bmp;gif;webp;dds");
        else
            openDialog(d == FxPanel::ExportTo ? DialogPurpose::FxExport
                       : d == FxPanel::Pictures ? DialogPurpose::FxPictures : DialogPurpose::FxFolder,
                       false, true, nullptr, nullptr);
    };
}

bool App::readCurrent(const std::string& p, Bytes* out)
{
    if (mod_files_.count(p) && readFile(contentPath(mod_dir_, p), out))
        return true;
    return game_ok_ && game_.read(p, out);
}

SDL_Texture* App::makeTexture(const Image& img)
{
    if (img.empty())
        return nullptr;
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, img.w, img.h);
    if (t) {
        SDL_UpdateTexture(t, nullptr, img.rgba.data(), img.w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
    }
    return t;
}

void App::clearSelection()
{
    for (SDL_Texture* t : {sel_.game_tex, sel_.mod_tex, sel_.font_tex})
        if (t)
            SDL_DestroyTexture(t);
    sel_ = Selected();
    import_ = ModelImport();
    preview_.clear();
}

std::map<std::string, Image> App::modelTextures(const TglModel& m)
{
    std::map<std::string, Image> out;
    const std::string dir = dirName(sel_.path);
    for (const TglTexture& t : m.textures) {
        const std::string name = t.fileName();
        for (const char* size : {"/128/", "/256/", "/64/"}) {
            Bytes b;
            Image img;
            if (readCurrent(dir + size + name, &b) && decodeTga(b, &img, nullptr, nullptr)) {
                out[name] = img;
                break;
            }
        }
    }
    return out;
}

void App::select(const std::string& path)
{
    clearSelection();
    sel_.path = mc2mod::normalizePath(path);
    sel_.kind = assetKind(sel_.path);
    sel_.in_mod = mod_files_.count(sel_.path) != 0;
    sel_.in_game = game_ok_ && game_.find(sel_.path);
    if (sel_.in_game)
        game_.read(sel_.path, &sel_.game_data);
    if (sel_.in_mod)
        readFile(contentPath(mod_dir_, sel_.path), &sel_.mod_data);
    const Bytes& cur = sel_.in_mod ? sel_.mod_data : sel_.game_data;
    const std::string ext = extension(sel_.path);
    std::string err;
    if (imageFormatOf(sel_.path) != ImageFormat::Unknown && sel_.kind != AssetKind::Font) {
        if (sel_.in_game && decodeImage(sel_.path, sel_.game_data, &sel_.game_img, &err))
            sel_.game_tex = makeTexture(sel_.game_img);
        else if (sel_.in_game)
            sel_.image_error = err;
        if (sel_.in_mod && decodeImage(sel_.path, sel_.mod_data, &sel_.mod_img, &err))
            sel_.mod_tex = makeTexture(sel_.mod_img);
        else if (sel_.in_mod)
            sel_.image_error = err;
    } else if (ext == ".tgl") {
        if (readTgl(cur, &sel_.model, &err))
            preview_.setModel(renderer_, sel_.model, modelTextures(sel_.model));
        else
            sel_.model_error = err;
        if (!anim_models_ready_ && game_ok_) {
            anim_models_ = animationModels(game_);
            anim_models_ready_ = true;
        }
        for (const auto& kv : anim_models_)
            if (kv.second == sel_.path)
                sel_.model_anims.push_back(kv.first);
    } else if (ext == ".agl") {
        sel_.anim_model = game_ok_ ? modelForAnimation(sel_.path, game_) : std::string();
        Bytes b;
        if (!sel_.anim_model.empty() && readCurrent(sel_.anim_model, &b) && readTgl(b, &sel_.model, &err))
            preview_.setModel(renderer_, sel_.model, modelTextures(sel_.model));
        playAnim(sel_.path);
    } else if (ext == ".glyph" || (ext == ".bmp" && sel_.kind == AssetKind::Font)) {
        const std::string gp = replaceExtension(sel_.path, ".glyph");
        Bytes g, b;
        sel_.font_ok = readCurrent(gp, &g) && parseGlyphFile(g, &sel_.font, &err) &&
                       readCurrent(replaceExtension(sel_.path, ".bmp"), &b) && decodeBmp(b, &sel_.font.atlas, &err);
        if (sel_.font_ok)
            bake_size_ = std::max(6, int(sel_.font.line_skip) - 2);
    } else if (ext == ".wav") {
        sel_.sound_ok = probeWav(cur, &sel_.sound);
    } else if (sel_.kind == AssetKind::Text || sel_.kind == AssetKind::Script || sel_.kind == AssetKind::Mission ||
               (sel_.kind == AssetKind::Shader && (ext == ".vert" || ext == ".frag" || ext == ".hglsl" ||
                                                   ext == ".glsl" || ext == ".txt"))) {
        sel_.text.assign(cur.begin(), cur.end());
        sel_.text_saved = sel_.text;
    }
}

// --------------------------------------------------------------- dialogs

struct DialogCtx {
    App* app;
    DialogPurpose purpose;
    std::mutex* m;
    std::vector<std::pair<DialogPurpose, std::string> >* results;
};

static void SDLCALL onDialog(void* userdata, const char* const* files, int)
{
    DialogCtx* c = static_cast<DialogCtx*>(userdata);
    if (files && files[0]) {
        std::lock_guard<std::mutex> lock(*c->m);
        c->results->push_back(std::make_pair(c->purpose, std::string(files[0])));
    }
    delete c;
}

void App::openDialog(DialogPurpose p, bool save, bool folder, const char* filter_name, const char* patterns,
                     const std::string& default_name)
{
    DialogCtx* c = new DialogCtx{this, p, &dlg_mutex_, &dlg_results_};
    dlg_patterns_ = patterns ? patterns : "";
    static SDL_DialogFileFilter filter;
    static std::string fname;
    fname = filter_name ? filter_name : "";
    filter.name = fname.c_str();
    filter.pattern = dlg_patterns_.c_str();
    dlg_name_ = default_name;
    const char* loc = default_name.empty() ? nullptr : dlg_name_.c_str();
    if (folder)
        SDL_ShowOpenFolderDialog(onDialog, c, window_, loc, false);
    else if (save)
        SDL_ShowSaveFileDialog(onDialog, c, window_, patterns ? &filter : nullptr, patterns ? 1 : 0, loc);
    else
        SDL_ShowOpenFileDialog(onDialog, c, window_, patterns ? &filter : nullptr, patterns ? 1 : 0, loc, false);
}

void App::drop(const std::string& path)
{
    std::error_code ec;
    if (fs::is_directory(fs::u8path(path), ec)) { // an effect, or its pictures
        fx_tab_ = fx_shown_ = true;
        fx_.openFolder(path);
        return;
    }
    // A dropped file is imported into the selected asset.
    if (sel_.path.empty())
        return log(1, LS("Select a game file first, then drop the new version on the window.",
                         "請先選擇一個遊戲檔案，再把新檔案拖進視窗。"));
    const std::string ext = extension(path), target = extension(sel_.path);
    const std::vector<std::string> pictures = importImageExtensions();
    if (std::find(pictures.begin(), pictures.end(), ext) != pictures.end() &&
        imageFormatOf(sel_.path) != ImageFormat::Unknown)
        importImage(path);
    else if (isModelFile(path) && target == ".tgl")
        startModelImport(path);
    else if (isModelFile(path) && target == ".agl")
        importAnim(path);
    else if (target == ".wav" && (ext == ".wav" || ext == ".ogg" || ext == ".mp3" || ext == ".flac"))
        importSound(path);
    else
        log(1, LS("This kind of file cannot replace the selected one: ", "這種檔案不能取代選取的檔案：") + baseName(path));
}

bool App::requireMod()
{
    if (!mod_dir_.empty())
        return true;
    log(2, LS("Create or open a mod first (left panel).", "請先建立或開啟一個 Mod（左側）。"));
    return false;
}

void App::handleDialog(DialogPurpose p, const std::string& path)
{
    std::string err;
    switch (p) {
    case DialogPurpose::GameDir:
        openGame(path);
        saveSettings();
        break;
    case DialogPurpose::ModsDir:
        mods_dir_ = path;
        scanMods();
        mod_id_.clear();
        mod_dir_.clear();
        refreshModFiles();
        saveSettings();
        break;
    case DialogPurpose::ExportPng: {
        const Image& img = sel_.in_mod ? sel_.mod_img : sel_.game_img;
        const std::vector<std::string> can = exportImageExtensions();
        const std::string to = std::find(can.begin(), can.end(), extension(path)) == can.end() ? path + ".png" : path;
        Bytes data;
        if (encodeImage(to, img, nullptr, &data, &err) && writeFile(to, data, &err))
            log(0, LS("Exported ", "已匯出 ") + to);
        else
            log(2, err);
        break;
    }
    case DialogPurpose::ImportImage: importImage(path); break;
    case DialogPurpose::ExportModel: exportModelTo(path, false); break;
    case DialogPurpose::ExportAnim: exportModelTo(path, true); break;
    case DialogPurpose::ImportModel: startModelImport(path); break;
    case DialogPurpose::ImportAnim: importAnim(path); break;
    case DialogPurpose::ImportSound: importSound(path); break;
    case DialogPurpose::ExportFile: {
        const Bytes& d = sel_.in_mod ? sel_.mod_data : sel_.game_data;
        if (writeFile(path, d, &err))
            log(0, LS("Saved ", "已儲存 ") + path);
        else
            log(2, err);
        break;
    }
    case DialogPurpose::BakeTtf:
    case DialogPurpose::ExtendTtf: {
        if (!requireMod())
            break;
        BitmapFont out;
        std::vector<uint32_t> missing;
        std::vector<uint32_t> chars = charactersOf(extra_chars_);
        const bool ok = p == DialogPurpose::BakeTtf
                            ? bakeFont(path, bake_size_, 0, chars, &out, &err)
                            : extendFont(sel_.font, path, 0, chars, &out, &missing, &err);
        if (!ok) {
            log(2, err);
            break;
        }
        for (uint32_t cp : missing) {
            char buf[64];
            snprintf(buf, sizeof(buf), "U+%04X", cp);
            log(1, LS("The font has no character ", "字型裡沒有這個字：") + std::string(buf));
        }
        const std::string gp = replaceExtension(sel_.path, ".glyph");
        if (saveFont(contentPath(mod_dir_, gp), out, &err)) {
            log(0, LS("Font written into the mod: ", "字型已寫入 Mod：") + gp + " + .bmp");
            refreshModFiles();
            reloadSelection();
        } else {
            log(2, err);
        }
        break;
    }
    case DialogPurpose::CharsFile: {
        std::string text;
        if (readText(path, &text, &err)) {
            extra_chars_ += text;
            log(0, std::to_string(charactersOf(text).size()) + LS(" characters added from ", " 個字取自 ") + path);
        } else {
            log(2, err);
        }
        break;
    }
    case DialogPurpose::PakUnpack:
        if (writeFile(joinPath(path, "_in.pak"), sel_.in_mod ? sel_.mod_data : sel_.game_data, &err) &&
            unpackPak(joinPath(path, "_in.pak"), path, &err)) {
            fs::remove(joinPath(path, "_in.pak"));
            log(0, LS("Unpacked into ", "已拆開到 ") + path + LS(" (edit, then pack again)", "（修改後再重包）"));
        } else {
            log(2, err);
        }
        break;
    case DialogPurpose::PakPack:
        if (requireMod() && packPak(path, contentPath(mod_dir_, sel_.path), &err)) {
            log(0, LS("Packed into the mod: ", "已重包進 Mod：") + sel_.path);
            refreshModFiles();
            reloadSelection();
        } else if (!err.empty()) {
            log(2, err);
        }
        break;
    case DialogPurpose::PackageZip: packageMod(path); break;
    case DialogPurpose::FxExport: fx_.chosen(FxPanel::ExportTo, path); break;
    case DialogPurpose::FxFolder: fx_.chosen(FxPanel::ImportFrom, path); break;
    case DialogPurpose::FxPictures: fx_.chosen(FxPanel::Pictures, path); break;
    case DialogPurpose::FxSheet: fx_.chosen(FxPanel::Sheet, path); break;
    default: break;
    }
}

// ---------------------------------------------------------------- actions

void App::addToMod(const std::string& game_path)
{
    if (!requireMod())
        return;
    std::string err;
    if (addGameFile(game_, mod_dir_, game_path, &err)) {
        log(0, LS("Added to the mod: ", "已加入 Mod：") + game_path);
        refreshModFiles();
        if (game_path == sel_.path)
            reloadSelection();
    } else {
        log(2, err);
    }
}

void App::removeFromMod(const std::string& game_path)
{
    std::error_code ec;
    if (fs::remove(contentPath(mod_dir_, game_path), ec)) {
        log(0, LS("Removed from the mod: ", "已從 Mod 移除：") + game_path);
        refreshModFiles();
        reloadSelection();
    }
}

void App::importImage(const std::string& file)
{
    if (!requireMod())
        return;
    Bytes in, out;
    Image img;
    std::string err;
    if (!readFile(file, &in, &err) || !decodeImage(file, in, &img, &err))
        return log(2, err);
    std::vector<std::string> warnings;
    img = fitForGame(sel_.path, img, sel_.in_game ? &sel_.game_img : nullptr, &warnings);
    const std::vector<std::string> problems = checkReplacement(sel_.path, sel_.game_img, img, &warnings);
    for (const std::string& w : warnings)
        log(1, w);
    if (!problems.empty()) {
        for (const std::string& p : problems)
            log(2, p);
        return;
    }
    if (!encodeImage(sel_.path, img, sel_.in_game ? &sel_.game_data : nullptr, &out, &err) ||
        !writeFile(contentPath(mod_dir_, sel_.path), out, &err))
        return log(2, err);
    log(0, LS("Imported ", "已匯入 ") + baseName(file) + " -> " + sel_.path);
    refreshModFiles();
    reloadSelection();
}

// Reads the file and matches its parts. A model that needs no decision goes
// straight into the mod; otherwise the import panel opens.
void App::startModelImport(const std::string& file)
{
    if (!requireMod())
        return;
    import_ = ModelImport();
    import_.file = file;
    import_.has_original = sel_.in_game && readTgl(sel_.game_data, &import_.original, nullptr);
    rerunModelImport();
    const GltfImport& r = import_.result;
    bool plain = r.errors.empty() && r.warnings.empty();
    for (const PartMatch& p : r.parts)
        plain = plain && (p.how == "same name" || !import_.has_original);
    if (plain)
        finishModelImport();
}

void App::rerunModelImport()
{
    importModel(import_.file, import_.has_original ? &import_.original : nullptr, &import_.result, &import_.options);
    if (!import_.result.model.nodes.empty()) {
        std::map<std::string, Image> tex = modelTextures(import_.result.model);
        for (const ImportedTexture& t : import_.result.textures)
            tex[t.file_name] = t.image;
        preview_.setModel(renderer_, import_.result.model, tex);
    }
}

void App::finishModelImport()
{
    const GltfImport& imp = import_.result;
    for (const std::string& w : imp.warnings)
        log(1, w);
    if (!imp.errors.empty()) {
        for (const std::string& e : imp.errors)
            log(2, e);
        log(2, LS("The model was not imported.", "模型沒有匯入。"));
        return;
    }
    std::string err;
    const Bytes data = writeTgl(imp.model);
    if (!writeFile(contentPath(mod_dir_, sel_.path), data, &err))
        return log(2, err);
    if (import_.variants && game_ok_ && import_.has_original && !diffModels(import_.original, imp.model).empty()) {
        std::vector<ModelVariant> also;
        if (!writeVariants(mod_dir_, sel_.path, data, sel_.mod_data, game_, &also, &err))
            log(2, err);
        for (const ModelVariant& v : also)
            log(0, (v.kind == ModelVariant::Shadow ? LS("Shadow model replaced too: ", "陰影模型也已替換：")
                                                   : LS("Far-away model replaced too: ", "遠景模型也已替換：")) +
                       v.path);
    }
    const std::string tex_dir = dirName(sel_.path) + "/128/";
    std::vector<std::string> written, notes;
    const OriginalTexture game_texture = [&](const std::string& name, Bytes* tga) {
        return game_ok_ && game_.read(tex_dir + name, tga);
    };
    if (!writeImportedTextures(imp.textures, contentPath(mod_dir_, dirName(sel_.path) + "/128"), game_texture, &written,
                               &notes, &err))
        log(2, err);
    for (const std::string& n : notes)
        log(1, n);
    for (const std::string& n : written)
        log(0, LS("Texture written: ", "貼圖已寫入：") + tex_dir + n);
    log(0, LS("Model imported: ", "模型已匯入：") + sel_.path + " (" + std::to_string(imp.model.triangleCount()) +
               LS(" triangles)", " 個三角形）"));
    refreshModFiles();
    reloadSelection();
}

void App::exportModelTo(const std::string& file, bool with_animation)
{
    std::string to = file, err;
    const std::vector<ModelFormat> formats = modelExportFormats();
    bool known = false;
    for (const ModelFormat& f : formats)
        known = known || extension(to) == f.ext;
    if (!known)
        to += formats[size_t(model_format_) < formats.size() ? size_t(model_format_) : 0].ext;
    const std::map<std::string, Image> all = modelTextures(sel_.model);
    const TextureSource src = [&](const std::string& name, Image* out) {
        auto it = all.find(name);
        if (it == all.end())
            return false;
        *out = it->second;
        return true;
    };
    std::vector<NamedAnimation> anims;
    if (with_animation && sel_.anim.frames())
        anims.push_back(NamedAnimation{stem(sel_.anim_path), &sel_.anim});
    if (!anims.empty() && extension(to) != ".gltf" && extension(to) != ".glb" && extension(to) != ".fbx")
        return log(2, LS("Animations are written as .gltf, .glb or .fbx.", "動畫只能匯出成 .gltf、.glb 或 .fbx。"));
    if (exportModel(sel_.model, to, src, &err, anims))
        log(0, LS("Exported ", "已匯出 ") + to +
                   LS(" (open it in Blender: File > Import)", "（用 Blender 開啟：File > Import）"));
    else
        log(2, err);
}

void App::importAnim(const std::string& file)
{
    if (!requireMod())
        return;
    if (sel_.model.nodes.empty())
        return log(2, LS("The model this animation moves was not found.", "找不到這個動畫對應的模型。"));
    AglAnimation original;
    const bool has_orig = sel_.in_game && readAgl(sel_.game_data, &original, nullptr) && original.frames();
    AnimationImport imp;
    importAnimation(file, sel_.model, has_orig ? &original : nullptr, &imp);
    for (const std::string& w : imp.warnings)
        log(1, w);
    for (const std::string& e : imp.errors)
        log(2, e);
    std::string err;
    if (!imp.errors.empty())
        return log(2, LS("The animation was not imported.", "動畫沒有匯入。"));
    if (!writeFile(contentPath(mod_dir_, sel_.path), writeAgl(imp.anim), &err))
        return log(2, err);
    log(0, LS("Animation imported: ", "動畫已匯入：") + sel_.path + " (" + std::to_string(imp.anim.frames()) +
               LS(" frames)", " 格）"));
    refreshModFiles();
    reloadSelection();
}

// Plays an animation on the shown model ("" = none).
void App::playAnim(const std::string& agl)
{
    sel_.anim = AglAnimation();
    sel_.anim_path.clear();
    sel_.anim_missing.clear();
    sel_.anim_time = 0;
    preview_.setPose({});
    Bytes b;
    std::string err;
    if (agl.empty())
        return;
    if (!readCurrent(agl, &b) || !readAgl(b, &sel_.anim, &err))
        return log(2, err.empty() ? agl : err);
    sel_.anim_path = agl;
    if (!sel_.model.nodes.empty())
        sel_.anim_missing = missingParts(sel_.model, sel_.anim);
}

void App::importSound(const std::string& file)
{
    if (!requireMod())
        return;
    Bytes in, out;
    std::string err;
    AudioFormat like;
    const bool has_like = sel_.in_game && probeWav(sel_.game_data, &like);
    AudioFormat src;
    if (!readFile(file, &in, &err) ||
        !convertToWav(in, file, has_like ? like.channels : 0, has_like ? like.rate : 22050, &out, &src, &err) ||
        !writeFile(contentPath(mod_dir_, sel_.path), out, &err))
        return log(2, err);
    log(0, LS("Sound converted into the mod: ", "音效已轉換並寫入 Mod：") + sel_.path);
    refreshModFiles();
    reloadSelection();
}

void App::saveText()
{
    if (!requireMod())
        return;
    std::string err;
    if (writeText(contentPath(mod_dir_, sel_.path), sel_.text, &err)) {
        sel_.text_saved = sel_.text;
        log(0, LS("Saved into the mod: ", "已存入 Mod：") + sel_.path);
        if (!sel_.in_mod) {
            refreshModFiles();
            sel_.in_mod = true;
        }
    } else {
        log(2, err);
    }
}

void App::checkModNow()
{
    if (!requireMod())
        return;
    check_ = checkMod(mod_dir_, mods_dir_);
    check_done_ = true;
    for (const std::string& w : check_.warnings)
        log(1, w);
    for (const std::string& e : check_.errors)
        log(2, e);
    if (check_.errors.empty())
        log(0, LS("Check passed: ", "檢查通過：") + mod_id_);
}

void App::buildShadersNow()
{
    if (!requireMod())
        return;
    std::vector<std::string> dirs;
    const std::string mod_src = joinPath(mod_dir_, "content/shaders");
    std::error_code ec;
    if (fs::is_directory(mod_src, ec))
        dirs.push_back(mod_src);
    dirs.push_back(joinPath(game_dir_, "shaders"));
    const ShaderBuildResult r = buildShaders(dirs, joinPath(mod_src, "compiled"));
    for (const std::string& e : r.errors)
        log(2, e);
    if (r.ok())
        log(0, LS("Shaders built: ", "著色器編譯完成：") + std::to_string(r.stages) + " SPIR-V, " +
                   std::to_string(r.msl) + " MSL");
    refreshModFiles();
}

void App::launchGame()
{
    if (!requireMod())
        return;
    checkModNow();
    if (!check_.errors.empty())
        return log(2, LS("Fix the errors before starting the game.", "請先修正錯誤再啟動遊戲。"));
    std::string err;
    const std::vector<std::string> cmd =
        launchCommand(game_dir_, mods_dir_, mod_id_, joinPath(user_dir_, "modstudio_test.ini"), &err);
    if (cmd.empty() || !startProcess(cmd, game_dir_, &err))
        return log(2, err);
    log(0, LS("Game started with ", "已用這個 Mod 啟動遊戲：") + mod_id_);
}

void App::packageMod(const std::string& zip)
{
    checkModNow();
    if (!check_.errors.empty())
        return;
    std::string err;
    if (packageZip(mod_dir_, zip, findEula(game_dir_), &err))
        log(0, LS("Package written: ", "已打包：") + zip +
                   LS(". Players put it into the mods folder of their user folder. It includes EULA.txt: art "
                      "from the original game may only be shared non-commercially.",
                      "。玩家把它放進使用者資料夾的 mods 資料夾即可。內含 EULA.txt：原版遊戲的美術素材只能用於非商業用途。"));
    else
        log(2, err);
}

void App::playSound(const Bytes& data)
{
    std::vector<int16_t> samples;
    int ch = 0, rate = 0;
    std::string err;
    if (!decodeAudio(data, &ch, &rate, &samples, &err))
        return log(2, err);
    if (audio_)
        SDL_DestroyAudioStream(audio_);
    SDL_AudioSpec spec = {SDL_AUDIO_S16LE, ch, rate};
    audio_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!audio_)
        return log(1, LS("No audio device: ", "沒有音效裝置：") + std::string(SDL_GetError()));
    SDL_PutAudioStreamData(audio_, samples.data(), int(samples.size() * 2));
    SDL_ResumeAudioStreamDevice(audio_);
}

// ----------------------------------------------------------------- panels

void App::drawMenu()
{
    if (!ImGui::BeginMenuBar())
        return;
    if (ImGui::BeginMenu(L("File", "檔案"))) {
        if (ImGui::MenuItem(L("New mod...", "新增 Mod...")))
            open_new_popup_ = true;
        if (ImGui::MenuItem(L("Game folder...", "遊戲資料夾...")))
            openDialog(DialogPurpose::GameDir, false, true, nullptr, nullptr, game_dir_);
        if (ImGui::MenuItem(L("Mods folder...", "Mod 資料夾...")))
            openDialog(DialogPurpose::ModsDir, false, true, nullptr, nullptr, mods_dir_);
        ImGui::Separator();
        if (ImGui::MenuItem(L("Quit", "結束")))
            quit = true;
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(L("Mod", "Mod"), !mod_dir_.empty())) {
        if (ImGui::MenuItem(L("Check", "檢查")))
            checkModNow();
        if (ImGui::MenuItem(L("Build shaders", "編譯著色器"), nullptr, false, shaderCompilerAvailable()))
            buildShadersNow();
        if (ImGui::MenuItem(L("Package (.mc2mod)...", "打包（.mc2mod）...")))
            openDialog(DialogPurpose::PackageZip, true, false, "mc2mod", "mc2mod", mod_id_ + MC2MOD_PACKAGE_EXT);
        if (ImGui::MenuItem(L("Open the mod folder", "開啟 Mod 資料夾")))
            SDL_OpenURL(("file://" + mod_dir_).c_str());
        ImGui::Separator();
        if (ImGui::MenuItem(L("Start the game with this mod", "用這個 Mod 啟動遊戲"), nullptr, false,
                            !game_version_.empty()))
            launchGame();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(L("Help", "說明"))) {
        if (ImGui::MenuItem(L("Modding guide (web)", "Mod 製作說明（網頁）")))
            SDL_OpenURL(g_zh ? "https://github.com/hyouka0904/mc2/blob/master/doc/zh-TW/modding.md"
                             : "https://github.com/hyouka0904/mc2/blob/master/doc/en/modding.md");
        if (ImGui::MenuItem(L("Check for updates now", "立即檢查更新"))) {
            gos_update::Config cfg;
            cfg.currentVersion = MC2_VERSION;
            cfg.statePath = joinPath(user_dir_, "update.ini");
            cfg.force = true;
            if (!update_started_) {
                gos_update::startCheck(cfg);
                update_started_ = true;
            } else {
                gos_update::checkNow();
            }
            update_hidden_ = false;
        }
        ImGui::Separator();
        ImGui::TextDisabled("%s %s", L("Version", "版本"), MC2_VERSION);
        ImGui::EndMenu();
    }
    // named in both languages: whoever cannot read the one shown finds it
    if (ImGui::BeginMenu(cjk_font_ ? "Language / 語言" : "Language")) {
        if (ImGui::MenuItem(L("Same as the system", "跟隨系統"), nullptr, lang_ == "auto"))
            setLanguage("auto");
        if (ImGui::MenuItem("English", nullptr, lang_ == "en"))
            setLanguage("en");
        if (ImGui::MenuItem(cjk_font_ ? "繁體中文" : "Traditional Chinese (no Chinese font found)", nullptr,
                            lang_ == "zh-TW", cjk_font_))
            setLanguage("zh-TW");
        ImGui::EndMenu();
    }
    ImGui::EndMenuBar();
}

void App::drawNotices()
{
    if (update_started_ && !update_hidden_ && gos_update::status() == gos_update::Status::Available) {
        const gos_update::Release rel = gos_update::available();
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.15f, 0.3f, 0.2f, 1));
        ImGui::BeginChild("update", ImVec2(0, ImGui::GetFrameHeightWithSpacing() * 1.6f), ImGuiChildFlags_None);
        ImGui::AlignTextToFramePadding();
        ImGui::Text(L("Version %s is available (this is %s). The game and the studio update together: start the game and "
                      "update from its main menu.",
                      "有新版本 %s（目前 %s）。遊戲和工具會一起更新：請開啟遊戲，在主選單更新。"),
                    rel.version.c_str(), MC2_VERSION);
        ImGui::SameLine();
        if (ImGui::Button(L("Start the game", "開啟遊戲")) && !game_dir_.empty()) {
            std::string err;
            if (!startProcess({findGameExecutable(game_dir_)}, game_dir_, &err))
                log(2, err);
        }
        ImGui::SameLine();
        if (ImGui::Button(L("Release page", "發行頁面")))
            SDL_OpenURL(rel.url.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("x"))
            update_hidden_ = true;
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }
    if (!game_version_.empty() && game_version_ != MC2_VERSION) {
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1),
                           L("The game (%s) and the studio (%s) are different versions; reinstall or update so they match.",
                             "遊戲（%s）和工具（%s）的版本不同，請重新安裝或更新讓兩者一致。"),
                           game_version_.c_str(), MC2_VERSION);
    }
}

// The sample mod shipped with the game (<game>/mods/starter_kit.mc2mod), or
// its source folder in a source tree; "" when neither is there.
std::string App::starterKit() const
{
    if (game_dir_.empty())
        return std::string();
    std::error_code ec;
    for (const char* rel : {"mods/starter_kit.mc2mod", "mods/starter_kit", "../examples/mods/starter_kit"}) {
        const std::string p = joinPath(game_dir_, rel);
        if (fs::exists(p, ec))
            return p;
    }
    return std::string();
}

bool App::createMod(const std::string& id, const std::string& name, bool from_kit)
{
    std::string err;
    const std::string kit = from_kit ? starterKit() : std::string();
    if (from_kit && kit.empty()) {
        log(2, LS("The Mod Starter Kit is not in the game folder (mods/starter_kit.mc2mod).",
                  "遊戲資料夾裡沒有「Mod 入門範本」（mods/starter_kit.mc2mod）。"));
        return false;
    }
    const bool ok = from_kit ? mc2mod::createModFromTemplate(mods_dir_, kit, id, name,
                                                             joinPath(user_dir_, "mods-cache"), &err)
                             : mc2mod::createModSkeleton(mods_dir_, id, name, &err);
    if (!ok) {
        log(2, err);
        return false;
    }
    scanMods();
    openMod(id);
    log(0, LS("Created ", "已建立 ") + mod_dir_ +
               (from_kit ? LS(" (see guide/README.md)", "（說明在 guide/README.md）") : std::string()));
    return true;
}

void App::drawNewModPopup()
{
    if (open_new_popup_) {
        ImGui::OpenPopup("newmod");
        open_new_popup_ = false;
        new_id_.clear();
        new_name_.clear();
    }
    if (ImGui::BeginPopupModal("newmod", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(L("New mod", "新增 Mod"));
        ImGui::InputText(L("Id (a-z, 0-9, _ - .)", "代號（a-z、0-9、_ - .）"), &new_id_);
        ImGui::InputText(L("Name", "名稱"), &new_name_);
        const bool valid = mc2mod::isValidModId(new_id_);
        if (!new_id_.empty() && !valid)
            ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s",
                               L("Use lowercase letters, digits, '_', '-' or '.'.", "只能用小寫英文字母、數字、_、- 或 .。"));
        const bool has_kit = !starterKit().empty();
        if (has_kit) {
            if (ImGui::RadioButton(L("Empty mod", "空白 Mod"), !new_from_kit_))
                new_from_kit_ = false;
            if (ImGui::RadioButton(L("Copy of the Mod Starter Kit (one example of each kind of change, with a guide)",
                                     "複製「Mod 入門範本」（每種修改各一個範例，附說明）"),
                                   new_from_kit_))
                new_from_kit_ = true;
        }
        ImGui::BeginDisabled(!valid);
        if (ImGui::Button(L("Create", "建立"))) {
            createMod(new_id_, new_name_, has_kit && new_from_kit_);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button(L("Cancel", "取消")))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

static void editDeps(const char* id, std::vector<mc2mod::Dependency>* list, bool optional_flag, bool conflicts)
{
    ImGui::PushID(id);
    for (size_t i = 0; i < list->size(); ++i) {
        mc2mod::Dependency& d = (*list)[i];
        if (conflicts == false && d.optional != optional_flag)
            continue;
        ImGui::PushID(int(i));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
        ImGui::InputText("##id", &d.id);
        ImGui::SameLine();
        std::string req = d.req.text();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - 8);
        if (ImGui::InputText("##req", &req)) {
            mc2mod::VersionReq r;
            if (mc2mod::VersionReq::parse(req, &r))
                d.req = r;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("-")) {
            list->erase(list->begin() + long(i));
            ImGui::PopID();
            break;
        }
        ImGui::PopID();
    }
    if (ImGui::SmallButton("+")) {
        mc2mod::Dependency d;
        d.optional = optional_flag;
        list->push_back(d);
    }
    ImGui::PopID();
}

void App::drawModPanel()
{
    ImGui::SeparatorText(L("Mods", "Mod 清單"));
    ImGui::TextDisabled("%s", mods_dir_.c_str());
    if (ImGui::Button(L("New mod", "新增 Mod")))
        open_new_popup_ = true;
    ImGui::SameLine();
    if (ImGui::Button(L("Refresh", "重新整理"))) {
        scanMods();
        refreshModFiles();
    }
    ImGui::BeginChild("modlist", ImVec2(0, ImGui::GetTextLineHeightWithSpacing() * 5), ImGuiChildFlags_Borders);
    for (const mc2mod::ModManifest& m : mods_) {
        const std::string label = m.id + "  " + m.version.toString() + (m.enabled ? "" : "  (off)");
        if (ImGui::Selectable(label.c_str(), m.id == mod_id_))
            openMod(m.id);
    }
    ImGui::EndChild();
    if (mod_dir_.empty()) {
        ImGui::TextWrapped("%s", L("Create a mod or pick one above. Then choose a game file in the middle and use "
                                   "\"Add to mod\" or import a new version.",
                                   "先建立或選擇上面的 Mod，再從中間選遊戲檔案，按「加入 Mod」或匯入新版本。"));
        return;
    }
    ImGui::SeparatorText(L("mod.ini", "mod.ini 設定"));
    ImGui::BeginChild("manifest", ImVec2(0, ImGui::GetContentRegionAvail().y * 0.62f));
    ImGui::TextDisabled("id: %s", manifest_.id.c_str());
    ImGui::InputText(L("Name", "名稱"), &manifest_.name);
    std::string ver = manifest_.version.toString();
    if (ImGui::InputText(L("Version", "版本"), &ver))
        mc2mod::Version::parse(ver, &manifest_.version);
    ImGui::InputText(L("Author", "作者"), &manifest_.author);
    ImGui::InputText(L("Description", "說明"), &manifest_.description);
    ImGui::InputInt(L("Priority", "優先順序"), &manifest_.priority);
    ImGui::Checkbox(L("Enabled", "啟用"), &manifest_.enabled);
    ImGui::TextUnformatted(L("Requires (id, version: *, 1.2, >=1.0, ^1.2)", "需要的 Mod（代號、版本：*、1.2、>=1.0、^1.2）"));
    editDeps("deps", &manifest_.dependencies, false, false);
    ImGui::TextUnformatted(L("Optional (load order only)", "選用（只影響載入順序）"));
    editDeps("opt", &manifest_.dependencies, true, false);
    ImGui::TextUnformatted(L("Conflicts with", "不能一起使用"));
    editDeps("conf", &manifest_.conflicts, false, true);
    if (ImGui::Button(L("Save mod.ini", "儲存 mod.ini"))) {
        CheckResult r;
        manifest_.dir = mod_dir_;
        if (saveManifest(manifest_, mods_dir_, &r)) {
            log(0, LS("Saved ", "已儲存 ") + joinPath(mod_dir_, "mod.ini"));
            scanMods();
        } else {
            log(2, LS("Not saved:", "沒有儲存："));
        }
        for (const std::string& w : r.warnings)
            log(1, w);
        for (const std::string& e : r.errors)
            log(2, e);
    }
    ImGui::SameLine();
    if (ImGui::Button(L("Check", "檢查")))
        checkModNow();
    ImGui::EndChild();
    ImGui::SeparatorText(L("Files in the mod", "Mod 裡的檔案"));
    // client files: each player may use their own; game files: everyone in a
    // LAN game must have the same (mc2mod::classifyGamePath)
    size_t game_files = 0;
    for (const auto& kv : mod_parts_)
        game_files += kv.second.part == mc2mod::ModPart::Game;
    ImGui::TextDisabled(L("%zu client (display only), %zu game (must match in LAN games)",
                          "客端（只影響畫面和聲音）%zu 個，權威（聯機時大家要一樣）%zu 個"),
                        mod_parts_.size() - game_files, game_files);
    ImGui::BeginChild("modfiles", ImVec2(0, -ImGui::GetFrameHeightWithSpacing()), ImGuiChildFlags_Borders);
    for (const std::string& p : mod_files_) {
        const bool replaces = game_ok_ && game_.find(p);
        const auto part = mod_parts_.find(p);
        const bool game = part != mod_parts_.end() && part->second.part == mc2mod::ModPart::Game;
        const std::string label = std::string(game ? L("[game] ", "[權威] ") : L("[client] ", "[客端] ")) + p +
                                  (replaces ? "" : L("  (new)", "  （新增）"));
        if (ImGui::Selectable(label.c_str(), p == sel_.path))
            select(p);
        if (part != mod_parts_.end() && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", part->second.reason.c_str());
    }
    ImGui::EndChild();
    ImGui::BeginDisabled(game_version_.empty());
    if (ImGui::Button(L("Start the game with this mod", "用這個 Mod 啟動遊戲"), ImVec2(-1, 0)))
        launchGame();
    ImGui::EndDisabled();
}

static const char* kindLabel(int k)
{
    switch (k) {
    case 0: return L("All", "全部");
    case 1: return L("Textures", "貼圖");
    case 2: return L("Models", "模型");
    case 3: return L("Animations", "動畫");
    case 4: return L("Text / data", "文字資料");
    case 5: return L("Scripts (ABL)", "腳本（ABL）");
    case 6: return L("Sounds", "音效");
    case 7: return L("Fonts", "字型");
    case 8: return L("Shaders", "著色器");
    case 9: return L("Missions", "任務");
    case 10: return L("Movies", "影片");
    default: return L("Other", "其他");
    }
}

void App::drawBrowser()
{
    bool show_text = false;
    fx_shown_ = false;
    if (ImGui::BeginTabBar("browser")) {
        if (ImGui::BeginTabItem(L("Game files", "遊戲檔案"))) {
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(L("Game text", "遊戲文字"), nullptr,
                                text_tab_ ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::EndTabItem();
            show_text = true;
            text_tab_ = false; // a request (--text) is used once
        }
        if (ImGui::BeginTabItem(L("Effects", "特效"), nullptr, fx_tab_ ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::EndTabItem();
            fx_shown_ = true;
            fx_tab_ = false;
        }
        ImGui::EndTabBar();
    }
    if (show_text) {
        drawGameText();
        return;
    }
    if (fx_shown_) {
        fx_.drawList();
        return;
    }
    if (!game_ok_) {
        ImGui::TextWrapped("%s", L("No game folder yet: File > Game folder.", "還沒有遊戲資料夾：檔案 > 遊戲資料夾。"));
        if (ImGui::Button(L("Choose the game folder", "選擇遊戲資料夾")))
            openDialog(DialogPurpose::GameDir, false, true, nullptr, nullptr);
        return;
    }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.45f);
    ImGui::InputTextWithHint("##filter", L("Search", "搜尋"), &filter_);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ImGui::BeginCombo("##kind", kindLabel(kind_filter_))) {
        for (int k = 0; k <= 11; ++k)
            if (ImGui::Selectable(kindLabel(k), k == kind_filter_))
                kind_filter_ = k;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::Checkbox(L("In mod", "Mod 中"), &only_mod_);
    const std::string f = lower(filter_);
    std::vector<const std::string*> rows;
    for (const std::string& p : all_paths_) {
        if (!f.empty() && p.find(f) == std::string::npos)
            continue;
        if (kind_filter_ && int(assetKind(p)) + 1 != kind_filter_)
            continue;
        if (only_mod_ && !mod_files_.count(p))
            continue;
        rows.push_back(&p);
    }
    ImGui::TextDisabled("%zu %s", rows.size(), L("files", "個檔案"));
    if (ImGui::BeginTable("files", 3,
                          ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                              ImGuiTableFlags_Resizable,
                          ImVec2(0, -1))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(L("Path", "路徑"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(L("Size", "大小"), ImGuiTableColumnFlags_WidthFixed, 70);
        ImGui::TableSetupColumn(L("Source", "來源"), ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;
        clip.Begin(int(rows.size()));
        while (clip.Step())
            for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
                const std::string& p = *rows[size_t(i)];
                const GameFiles::File* gf = game_.find(p);
                const bool in_mod = mod_files_.count(p) != 0;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (in_mod)
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.9f, 0.55f, 1));
                if (ImGui::Selectable(p.c_str(), p == sel_.path, ImGuiSelectableFlags_SpanAllColumns))
                    select(p);
                if (in_mod)
                    ImGui::PopStyleColor();
                ImGui::TableNextColumn();
                if (gf)
                    ImGui::Text("%s", gos_update::formatSize(int64_t(gf->size)).c_str());
                ImGui::TableNextColumn();
                if (in_mod)
                    ImGui::TextUnformatted(gf ? L("mod (replaces)", "Mod（取代）") : L("mod (new)", "Mod（新增）"));
                else if (gf && gf->loose.empty())
                    ImGui::TextUnformatted(baseName(game_.archives()[size_t(gf->archive)]->path()).c_str());
                else
                    ImGui::TextUnformatted(L("folder", "資料夾"));
            }
        ImGui::EndTable();
    }
}

// ------------------------------------------------------------- game text

std::string App::modTextPath() const
{
    return (fs::u8path(mod_dir_) / "content" / "localization" / fs::u8path(text_lang_) / "strings.txt").u8string();
}

// The game's own text in the language (its pack's strings.tsv, by number)
// and the mod's entries
void App::loadTextLayer()
{
    text_loaded_for_ = text_lang_ + "|" + mod_dir_;
    text_langs_ = textLanguages(game_dir_, mod_dir_);
    if (std::find(text_langs_.begin(), text_langs_.end(), text_lang_) == text_langs_.end())
        text_langs_.push_back(text_lang_);
    game_text_.clear();
    mod_text_.clear();
    text_file_problems_.clear();
    Bytes data;
    if (text_lang_ != "en" &&
        readFile((fs::u8path(game_dir_) / "localization" / fs::u8path(text_lang_) / "strings.tsv").u8string(), &data)) {
        for (const std::string& line : split(std::string(data.begin(), data.end()), '\n')) {
            const size_t tab = line.find('\t');
            if (tab == std::string::npos)
                continue;
            const mc2strings::Record* r = mc2strings::findId(unsigned(std::strtoul(line.c_str(), nullptr, 10)));
            std::string text = line.substr(tab + 1);
            if (!text.empty() && text.back() == '\r')
                text.pop_back();
            for (size_t pos = 0; (pos = text.find("\\n", pos)) != std::string::npos; ++pos)
                text.replace(pos, 2, 1, '\n');
            if (r)
                game_text_[r->name] = text;
        }
    }
    if (!mod_dir_.empty() && readFile(modTextPath(), &data)) {
        // entries that fail the checks stay in the list (marked) so they can be fixed
        for (const std::string& line : split(std::string(data.begin(), data.end()), '\n')) {
            const size_t tab = line.find('\t');
            if (tab == std::string::npos || line[0] == '#')
                continue;
            std::string text = line.substr(tab + 1);
            if (!text.empty() && text.back() == '\r')
                text.pop_back();
            for (size_t pos = 0; (pos = text.find("\\n", pos)) != std::string::npos; ++pos)
                text.replace(pos, 2, 1, '\n');
            mod_text_[line.substr(0, tab)] = text;
        }
        mc2mod::parseStrings(std::string(data.begin(), data.end()), gameStrings(), "strings.txt", &text_file_problems_);
    }
    text_edit_ = mod_text_.count(text_sel_) ? mod_text_[text_sel_]
                 : game_text_.count(text_sel_) ? game_text_[text_sel_] : std::string();
}

bool App::saveModText(std::string* error)
{
    std::string out = "# " + manifest_.id + ": game text in " + text_lang_ +
                      " (IDS_NAME<TAB>text, only the entries the mod changes)\n";
    for (const auto& kv : mod_text_)
        out += mc2mod::formatStringLine(kv.first, kv.second);
    std::error_code ec;
    fs::create_directories(fs::u8path(modTextPath()).parent_path(), ec);
    if (mod_text_.empty()) {
        fs::remove(fs::u8path(modTextPath()), ec);
        return true;
    }
    return writeText(modTextPath(), out, error);
}

// Sets (or with an empty text removes) the mod's entry and saves the file.
// Refused when the check fails: the game would skip the entry.
bool App::setModText(const std::string& name, const std::string& text)
{
    if (!requireMod())
        return false;
    const mc2strings::Record* r = mc2strings::findName(name.c_str());
    if (!r || !r->english) {
        log(2, name + LS(": not a game text", "：不是遊戲文字"));
        return false;
    }
    if (!text.empty()) {
        const std::string why = mc2mod::checkStringText(r->english, text);
        if (!why.empty()) {
            log(2, name + ": " + why);
            return false;
        }
        mod_text_[name] = text;
    } else {
        mod_text_.erase(name);
    }
    std::string err;
    if (!saveModText(&err)) {
        log(2, err);
        return false;
    }
    log(0, LS("Saved ", "已儲存 ") + name + " (" + text_lang_ + ")");
    refreshModFiles();
    check_done_ = false;
    loadTextLayer();
    return true;
}

void App::drawGameText()
{
    if (text_loaded_for_ != text_lang_ + "|" + mod_dir_)
        loadTextLayer();
    ImGui::SetNextItemWidth(110);
    if (ImGui::BeginCombo("##textlang", text_lang_.c_str())) {
        for (const std::string& c : text_langs_)
            if (ImGui::Selectable(c.c_str(), c == text_lang_)) {
                text_lang_ = c;
                loadTextLayer();
            }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##textfilter", L("Search names and texts", "搜尋名稱和文字"), &text_filter_);
    for (const std::string& p : text_file_problems_)
        ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", p.c_str());

    const std::string f = lower(text_filter_);
    auto hit = [&](const std::string& s) { return lower(s).find(f) != std::string::npos; };
    size_t count = 0;
    const mc2strings::Record* all = mc2strings::records(&count);
    std::vector<const mc2strings::Record*> rows;
    for (size_t i = 0; i < count; ++i) {
        const mc2strings::Record& r = all[i];
        if (!r.english)
            continue;
        auto g = game_text_.find(r.name);
        auto m = mod_text_.find(r.name);
        if (!f.empty() && !hit(r.name) && !hit(r.english) && (g == game_text_.end() || !hit(g->second)) &&
            (m == mod_text_.end() || !hit(m->second)))
            continue;
        rows.push_back(&r);
    }
    ImGui::TextDisabled("%zu %s, %zu %s", rows.size(), L("texts", "條文字"), mod_text_.size(),
                        L("changed by the mod", "條由 Mod 修改"));
    const float editor_h = ImGui::GetTextLineHeightWithSpacing() * 7;
    const bool translated = text_lang_ != "en";
    if (ImGui::BeginTable("texts", translated ? 4 : 3,
                          ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                              ImGuiTableFlags_Resizable,
                          ImVec2(0, -editor_h))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(L("Name", "名稱"), ImGuiTableColumnFlags_WidthFixed, 170);
        ImGui::TableSetupColumn(L("English", "英文原文"), ImGuiTableColumnFlags_WidthStretch);
        if (translated)
            ImGui::TableSetupColumn(L("Game", "遊戲譯文"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn(L("Mod", "Mod"), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;
        clip.Begin(int(rows.size()));
        while (clip.Step())
            for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
                const mc2strings::Record& r = *rows[size_t(i)];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                auto m = mod_text_.find(r.name);
                if (m != mod_text_.end())
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.9f, 0.55f, 1));
                if (ImGui::Selectable(r.name, text_sel_ == r.name, ImGuiSelectableFlags_SpanAllColumns)) {
                    text_sel_ = r.name;
                    text_edit_ = m != mod_text_.end() ? m->second
                                 : game_text_.count(r.name) ? game_text_[r.name] : std::string(r.english);
                }
                if (m != mod_text_.end())
                    ImGui::PopStyleColor();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(r.english);
                if (translated) {
                    ImGui::TableNextColumn();
                    auto g = game_text_.find(r.name);
                    if (g != game_text_.end())
                        ImGui::TextUnformatted(g->second.c_str());
                }
                ImGui::TableNextColumn();
                if (m != mod_text_.end())
                    ImGui::TextUnformatted(m->second.c_str());
            }
        ImGui::EndTable();
    }
    const mc2strings::Record* r = text_sel_.empty() ? nullptr : mc2strings::findName(text_sel_.c_str());
    if (!r || !r->english) {
        ImGui::TextWrapped("%s", L("Pick a text to change it in the mod. Only the texts you change are stored "
                                   "(content/localization/<language>/strings.txt).",
                                   "選一條文字在 Mod 裡修改。只會存下改過的文字"
                                   "（content/localization/<語言>/strings.txt）。"));
        return;
    }
    ImGui::Text("%s (%s)", r->name, text_lang_.c_str());
    ImGui::InputTextMultiline("##textedit", &text_edit_, ImVec2(-1, ImGui::GetTextLineHeightWithSpacing() * 3));
    const std::string why = mc2mod::checkStringText(r->english, text_edit_);
    if (why.empty())
        ImGui::TextColored(ImVec4(0.55f, 0.9f, 0.55f, 1), "%s", L("OK for the game", "可以使用"));
    else
        ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), "%s", why.c_str());
    ImGui::BeginDisabled(!why.empty() || mod_dir_.empty());
    if (ImGui::Button(L("Save into the mod", "存入 Mod")))
        setModText(r->name, text_edit_);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!mod_text_.count(r->name));
    if (ImGui::Button(L("Use the game's text", "改回遊戲原文")))
        setModText(r->name, std::string());
    ImGui::EndDisabled();
}

void App::drawImage(const char* title, SDL_Texture* tex, const Image& img, float max_w)
{
    ImGui::BeginGroup();
    ImGui::Text("%s  %dx%d%s", title, img.w, img.h, img.hasAlpha() ? L("  alpha", "  有透明") : "");
    if (tex) {
        float w = float(img.w) * img_zoom_, h = float(img.h) * img_zoom_;
        if (w > max_w) {
            h *= max_w / w;
            w = max_w;
        }
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        // checkerboard behind transparent pixels
        const float cell = 8;
        for (float y = 0; y < h; y += cell)
            for (float x = 0; x < w; x += cell) {
                const bool dark = (int(x / cell) + int(y / cell)) & 1;
                dl->AddRectFilled(ImVec2(p.x + x, p.y + y), ImVec2(p.x + std::min(w, x + cell), p.y + std::min(h, y + cell)),
                                  dark ? IM_COL32(90, 90, 90, 255) : IM_COL32(140, 140, 140, 255));
            }
        ImGui::Image((ImTextureID)(intptr_t)tex, ImVec2(w, h));
    }
    ImGui::EndGroup();
}

// ".png", ".tga" -> "png;tga" for the file dialogs
static std::string extensionPatterns(const std::vector<std::string>& exts)
{
    std::string out;
    for (const std::string& e : exts)
        out += (out.empty() ? "" : ";") + e.substr(1);
    return out;
}

void App::drawTexturePanel()
{
    if (!sel_.image_error.empty())
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", sel_.image_error.c_str());
    ImGui::SetNextItemWidth(160);
    ImGui::SliderFloat(L("Zoom", "縮放"), &img_zoom_, 0.25f, 8.0f, "%.2fx");
    ImGui::SameLine();
    if (ImGui::Button("1:1"))
        img_zoom_ = 1;
    const float avail = ImGui::GetContentRegionAvail().x;
    const float each = sel_.in_mod && sel_.in_game ? avail * 0.5f - 8 : avail;
    if (sel_.in_game)
        drawImage(L("Original", "原版"), sel_.game_tex, sel_.game_img, each);
    if (sel_.in_mod) {
        if (sel_.in_game)
            ImGui::SameLine();
        drawImage(L("Mod", "Mod 版"), sel_.mod_tex, sel_.mod_img, each);
    }
    ImGui::Separator();
    if (ImGui::Button(L("Export picture...", "匯出圖片...")))
        openDialog(DialogPurpose::ExportPng, true, false, "PNG / TGA / PSD / BMP",
                   extensionPatterns(exportImageExtensions()).c_str(), stem(sel_.path) + ".png");
    ImGui::SameLine();
    if (ImGui::Button(L("Import picture...", "匯入圖片...")))
        openDialog(DialogPurpose::ImportImage, false, false, L("Pictures", "圖片"),
                   extensionPatterns(importImageExtensions()).c_str());
    ImGui::TextDisabled("%s", L("Edit the picture in GIMP, Photoshop or Krita, then import it (or drop it on the window): PNG, "
                                "PSD, TGA, JPEG, WebP, DDS, GIF or BMP. Sizes the game cannot use are changed; the "
                                "game's file layout is kept.",
                                "用 GIMP、Photoshop 或 Krita 修改後匯入（或拖進視窗）：PNG、PSD、TGA、JPEG、WebP、DDS、GIF、BMP 都可以。"
                                "遊戲不能用的尺寸會自動調整，並保留原檔格式。"));
}

static const char* roleLabel(const std::string& role)
{
    if (role == "weapon point")
        return L("weapon point", "武器位置");
    if (role == "effect point")
        return L("effect point", "特效位置");
    if (role == "light / helper")
        return L("light / helper", "燈光 / 輔助");
    if (role == "animation handle")
        return L("animation handle", "動畫控制點");
    if (role == "point")
        return L("point", "定位點");
    if (role == "joint")
        return L("joint", "關節");
    if (role == "shape")
        return L("shape", "外形");
    return role.c_str();
}

void App::drawPreview(float share)
{
    ImGui::Checkbox(L("Textures", "貼圖"), &preview_.textured);
    ImGui::SameLine();
    ImGui::Checkbox(L("Wireframe", "線框"), &preview_.wireframe);
    ImGui::SameLine();
    ImGui::Checkbox(L("Joints", "節點"), &preview_.show_joints);
    ImGui::SameLine();
    ImGui::Checkbox(L("Lights / helpers", "燈光和輔助部位"), &preview_.show_helpers);
    const float h = std::max(200.0f, ImGui::GetContentRegionAvail().y * share);
    const float w = ImGui::GetContentRegionAvail().x;
    SDL_Texture* tex = preview_.render(renderer_, int(w), int(h));
    if (tex) {
        ImGui::Image((ImTextureID)(intptr_t)tex, ImVec2(w, h));
        if (ImGui::IsItemHovered()) {
            ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                preview_.yaw += io.MouseDelta.x * 0.01f;
                preview_.pitch = std::max(-1.5f, std::min(1.5f, preview_.pitch + io.MouseDelta.y * 0.01f));
            }
            if (io.MouseWheel != 0)
                preview_.zoom = std::max(0.2f, std::min(8.0f, preview_.zoom * (io.MouseWheel > 0 ? 1.1f : 0.9f)));
        }
    }
    ImGui::TextDisabled("%s", L("Drag to rotate, wheel to zoom.", "拖曳旋轉，滾輪縮放。"));
}

// Play / pause and the frame slider of the chosen animation.
void App::drawAnimControls()
{
    const uint32_t frames = sel_.anim.frames();
    if (!frames) {
        if (!sel_.anim_path.empty())
            ImGui::TextUnformatted(L("This animation has no frames.", "這個動畫沒有內容（0 格）。"));
        return;
    }
    const float fps = std::max(1.0f, std::fabs(sel_.anim.frameRate()));
    if (sel_.anim_playing && opts_.screenshot.empty())
        sel_.anim_time = std::fmod(sel_.anim_time + ImGui::GetIO().DeltaTime, float(frames) / fps);
    int frame = std::min(int(frames) - 1, int(sel_.anim_time * fps + 0.001f));
    if (opts_.frame >= 0)
        frame = std::min(int(frames) - 1, opts_.frame);
    if (ImGui::Button(sel_.anim_playing ? L("Pause", "暫停") : L("Play", "播放"), ImVec2(80, 0)))
        sel_.anim_playing = !sel_.anim_playing;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##frame", &frame, 0, int(frames) - 1, L("frame %d", "第 %d 格"))) {
        sel_.anim_playing = false;
        sel_.anim_time = float(frame) / fps;
    }
    ImGui::Text(L("%u frames, %.0f per second, %.2f s", "%u 格，每秒 %.0f 格，%.2f 秒"), frames, double(fps),
                double(sel_.anim.seconds()));
    for (const std::string& p : sel_.anim_missing)
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), L("The model has no part %s, which this animation moves.",
                                                       "模型沒有這個動畫會動的部位 %s。"), p.c_str());
    if (!sel_.model.nodes.empty())
        preview_.setPose(poseAt(sel_.model, sel_.anim, uint32_t(frame)));
}

void App::drawAnimPanel()
{
    if (sel_.model.nodes.empty()) {
        ImGui::TextWrapped("%s", L("The model this animation moves was not found.", "找不到這個動畫對應的模型。"));
        return;
    }
    ImGui::Text("%s %s", L("Moves the model", "對應的模型："), sel_.anim_model.c_str());
    drawAnimControls();
    drawPreview(0.7f);
    if (sel_.anim.frames() && ImGui::Button(L("Export with the model...", "連同模型匯出...")))
        openDialog(DialogPurpose::ExportAnim, true, false, "glTF / FBX", "glb;gltf;fbx", stem(sel_.path) + ".glb");
    ImGui::SameLine();
    std::vector<std::string> readable;
    for (const ModelFormat& f : modelImportFormats())
        if (f.hierarchy)
            readable.push_back(f.ext);
    if (ImGui::Button(L("Import animation...", "匯入動畫...")))
        openDialog(DialogPurpose::ImportAnim, false, false, L("Animated models", "有動畫的模型"),
                   extensionPatterns(readable).c_str());
    ImGui::TextWrapped("%s", L("Animate the parts in Blender at 30 frames per second, keep their names, export the file and "
                               "import it here. Footsteps and other timed events use frame numbers, so keep the length.",
                               "在 Blender 用每秒 30 格製作部位的動畫，保留部位名稱，匯出後在這裡匯入。"
                               "腳步聲等事件是依格數觸發，請保持原本的長度。"));
}

// The model being imported: parts, options and what is wrong with it.
void App::drawModelImport()
{
    const GltfImport& r = import_.result;
    ImGui::Text("%s %s", L("Importing", "正在匯入"), baseName(import_.file).c_str());
    bool changed = false;
    ModelImportOptions& o = import_.options;
    if (import_.has_original) {
        changed |= ImGui::Checkbox(L("Fit to the original's size and place", "縮放並移到原模型的大小和位置"), &o.fit);
        ImGui::SameLine();
        if (ImGui::Button(L("Turn 90 degrees", "轉 90 度"))) {
            o.turn = (o.turn + 90) % 360;
            changed = true;
        }
        ImGui::SameLine();
        ImGui::Text("%d", o.turn);
        changed |= ImGui::Checkbox(L("Fill in missing parts", "補上缺少的部位"), &o.fill_missing);
        ImGui::SameLine();
        changed |= ImGui::Checkbox(L("Turn around the original's joints", "沿用原模型的轉動點"), &o.original_centres);
    }
    if (game_ok_ && import_.has_original)
        ImGui::Checkbox(L("Also replace the far-away and shadow models", "遠景和陰影模型也一起替換"), &import_.variants);
    if (ImGui::Button(L("Import into the mod", "匯入到 Mod")) && r.errors.empty())
        return finishModelImport();
    ImGui::SameLine();
    if (ImGui::Button(L("Cancel", "取消")))
        return reloadSelection();
    for (const std::string& e : r.errors)
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", e.c_str());
    ImGui::PushTextWrapPos(0);
    for (const std::string& w : r.warnings)
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "%s", w.c_str());
    ImGui::PopTextWrapPos();
    drawPreview(0.4f);
    if (import_.has_original &&
        ImGui::BeginTable("match", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg,
                          ImVec2(0, std::max(ImGui::GetContentRegionAvail().y, 12 * ImGui::GetFrameHeightWithSpacing())))) {
        ImGui::TableSetupColumn(L("Original part", "原模型的部位"));
        ImGui::TableSetupColumn(L("Used for", "用途"));
        ImGui::TableSetupColumn(L("Part of the file", "檔案裡的部位"));
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < r.parts.size(); ++i) {
            const PartMatch p = r.parts[i];
            ImGui::PushID(int(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(p.original.empty() ? L("(new part)", "（新部位）") : p.original.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(roleLabel(p.role));
            ImGui::TableNextColumn();
            if (p.original.empty()) {
                ImGui::TextUnformatted(p.file.c_str());
            } else {
                if (p.how == "missing")
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.4f, 0.4f, 1));
                ImGui::SetNextItemWidth(-1);
                const std::string shown = p.how == "filled"    ? L("(filled in)", "（自動補上）")
                                          : p.file.empty()     ? L("(missing)", "（缺少）")
                                          : p.how == "similar name" ? p.file + L("  (guessed)", "（推測）")
                                                                    : p.file;
                if (ImGui::BeginCombo("##file", shown.c_str())) {
                    for (const std::string& f : r.file_parts)
                        if (ImGui::Selectable(f.c_str(), f == p.file)) {
                            for (auto it = o.part_map.begin(); it != o.part_map.end();)
                                it = it->second == p.original ? o.part_map.erase(it) : std::next(it);
                            if (!p.file.empty() && p.file != f)
                                o.part_map[p.file] = "-";
                            o.part_map[f] = p.original;
                            changed = true;
                        }
                    ImGui::EndCombo();
                }
                if (p.how == "missing")
                    ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (changed)
        rerunModelImport();
}

void App::drawModelPanel()
{
    if (!import_.file.empty())
        return drawModelImport();
    if (!sel_.model_error.empty()) {
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", sel_.model_error.c_str());
        return;
    }
    const TglModel& m = sel_.model;
    ImGui::Text(L("%zu parts, %zu triangles, %zu textures", "%zu 個部位、%zu 個三角形、%zu 張貼圖"), m.nodes.size(),
                m.triangleCount(), m.textures.size());
    if (!sel_.model_anims.empty()) {
        ImGui::SetNextItemWidth(-1);
        std::string chosen;
        bool pick = false;
        if (ImGui::BeginCombo("##anim", sel_.anim_path.empty() ? L("Play an animation...", "播放動畫...")
                                                               : stem(sel_.anim_path).c_str())) {
            if (ImGui::Selectable(L("(none)", "（無）")))
                pick = true;
            for (const std::string& a : sel_.model_anims)
                if (ImGui::Selectable(stem(a).c_str(), a == sel_.anim_path)) {
                    chosen = a;
                    pick = true;
                }
            ImGui::EndCombo();
        }
        if (pick)
            playAnim(chosen);
        drawAnimControls();
    }
    drawPreview(0.6f);
    const std::vector<ModelFormat> formats = modelExportFormats();
    model_format_ = std::min(model_format_, int(formats.size()) - 1);
    ImGui::SetNextItemWidth(170);
    if (ImGui::BeginCombo("##format", formats[size_t(model_format_)].name.c_str())) {
        for (size_t i = 0; i < formats.size(); ++i)
            if (ImGui::Selectable(formats[i].name.c_str(), int(i) == model_format_))
                model_format_ = int(i);
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button(L("Export...", "匯出..."))) {
        const ModelFormat& f = formats[size_t(model_format_)];
        openDialog(DialogPurpose::ExportModel, true, false, f.name.c_str(), f.ext.c_str() + 1, stem(sel_.path) + f.ext);
    }
    ImGui::SameLine();
    if (ImGui::Button(L("Import model...", "匯入模型..."))) {
        std::vector<std::string> readable;
        for (const ModelFormat& f : modelImportFormats())
            readable.push_back(f.ext);
        openDialog(DialogPurpose::ImportModel, false, false, L("Models", "模型"), extensionPatterns(readable).c_str());
    }
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", L("Weapons, effects and animations find parts by name; when names differ, the import asks "
                                "which part is which.",
                                "武器、特效和動畫都靠名稱找部位；名稱不同時，匯入時會讓你選擇對應的部位。"));
    ImGui::PopTextWrapPos();
    if (ImGui::BeginTable("nodes", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg, ImVec2(0, -1))) {
        ImGui::TableSetupColumn(L("Part", "部位"));
        ImGui::TableSetupColumn(L("Parent", "上層"));
        ImGui::TableSetupColumn(L("Triangles", "三角形"), ImGuiTableColumnFlags_WidthFixed, 70);
        ImGui::TableHeadersRow();
        for (size_t i = 0; i < m.nodes.size(); ++i) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (ImGui::Selectable((m.nodes[i].id + "##" + std::to_string(i)).c_str(), preview_.highlight == int(i),
                                  ImGuiSelectableFlags_SpanAllColumns))
                preview_.highlight = preview_.highlight == int(i) ? -1 : int(i);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(m.nodes[i].parent.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%zu", m.nodes[i].triangles.size());
        }
        ImGui::EndTable();
    }
}

// Notes for text formats: FIT files, CSV tables.
static std::vector<std::string> textNotes(const std::string& path, const std::string& text, const std::string& original)
{
    std::vector<std::string> notes;
    const std::vector<std::string> lines = split(text, '\n');
    const std::string ext = extension(path);
    if (ext == ".fit") {
        static const std::set<std::string> types = {"st", "l", "ul", "f", "b", "c", "uc", "s", "us", "ll", "ula",
                                                    "la", "fa", "ba", "ca", "uca", "sa", "usa", "lla", "sta"};
        int bad = 0, first = 0;
        for (size_t i = 0; i < lines.size(); ++i) {
            const std::string l = trim(lines[i]);
            if (l.empty() || l.compare(0, 2, "//") == 0 || l[0] == '[' || l == "FITini" || l == "FITend")
                continue;
            const size_t sp = l.find_first_of(" \t");
            const std::string t = lower(l.substr(0, sp));
            const std::string base = t.find('[') != std::string::npos ? t.substr(0, t.find('[')) : t;
            if (sp == std::string::npos || l.find('=') == std::string::npos || !types.count(base)) {
                if (!bad++)
                    first = int(i + 1);
            }
        }
        notes.push_back(LS("FIT: \"<type> Name = value\" lines in [Sections]; types st (text), l (integer), f (number), b "
                           "(true/false), arrays like l[3].",
                           "FIT：在 [區段] 裡寫「<型別> 名稱 = 值」；型別 st（文字）、l（整數）、f（小數）、b（true/false），陣列如 l[3]。"));
        if (bad)
            notes.push_back(std::to_string(bad) + LS(" line(s) do not look like FIT entries, first at line ",
                                                     " 行不像 FIT 項目，第一處在第 ") +
                            std::to_string(first) + LS("", " 行"));
    } else if (ext == ".csv") {
        // The game reads fixed columns: compare each line with the original.
        notes.push_back(LS("CSV: the game reads values by position, so keep the number of columns of every line.",
                           "CSV：遊戲依位置讀取數值，每一行的欄數要和原本一樣。"));
        const std::vector<std::string> orig = split(original, '\n');
        int changed = 0, first = 0;
        for (size_t i = 0; i < lines.size() && i < orig.size(); ++i)
            if (std::count(lines[i].begin(), lines[i].end(), ',') != std::count(orig[i].begin(), orig[i].end(), ',') &&
                !changed++)
                first = int(i + 1);
        if (!original.empty() && lines.size() != orig.size())
            notes.push_back(LS("Lines: ", "行數：") + std::to_string(lines.size()) + LS(" (original ", "（原本 ") +
                            std::to_string(orig.size()) + ")");
        if (changed)
            notes.push_back(std::to_string(changed) + LS(" line(s) have a different number of columns than the original, "
                                                         "first at line ",
                                                         " 行的欄數和原本不同，第一處在第 ") +
                            std::to_string(first) + LS("", " 行"));
    } else if (ext == ".abl" || ext == ".abi" || ext == ".abx") {
        notes.push_back(LS("ABL script: module/function ... endmodule/endfunction; statements end with ';'. The game "
                           "compiles it when the mission loads and reports errors in abl.log.",
                           "ABL 腳本：module/function ... endmodule/endfunction，敘述以「;」結尾。遊戲載入任務時編譯，錯誤寫在 abl.log。"));
        int depth = 0;
        for (const std::string& raw : lines) {
            const std::string l = lower(trim(raw));
            if (l.compare(0, 6, "module") == 0 || l.compare(0, 8, "function") == 0 || l.compare(0, 2, "if") == 0 ||
                l.compare(0, 5, "while") == 0 || l.compare(0, 3, "for") == 0 || l.compare(0, 6, "switch") == 0 ||
                l.compare(0, 5, "state") == 0 || l.compare(0, 7, "repeat ") == 0)
                ++depth;
            if (l.compare(0, 3, "end") == 0 || l.compare(0, 5, "until") == 0)
                --depth;
        }
        if (depth != 0)
            notes.push_back(LS("Block openings and endings do not match (", "區塊的開始和結束數量不一致（") +
                            std::to_string(depth) + ")");
    }
    return notes;
}

void App::drawTextPanel()
{
    if (frame_ % 30 == 0 || sel_.text_notes.empty())
        sel_.text_notes = textNotes(sel_.path, sel_.text, std::string(sel_.game_data.begin(), sel_.game_data.end()));
    for (const std::string& n : sel_.text_notes)
        ImGui::TextWrapped("%s", n.c_str());
    const bool dirty = sel_.text != sel_.text_saved;
    if (ImGui::Button(dirty ? L("Save into the mod *", "存入 Mod *") : L("Save into the mod", "存入 Mod")))
        saveText();
    ImGui::SameLine();
    if (ImGui::Button(L("Revert", "還原")))
        sel_.text = sel_.text_saved;
    if (sel_.kind == AssetKind::Shader) {
        ImGui::SameLine();
        ImGui::BeginDisabled(!shaderCompilerAvailable());
        if (ImGui::Button(L("Save and build shaders", "儲存並編譯著色器"))) {
            saveText();
            buildShadersNow();
        }
        ImGui::EndDisabled();
    }
    ImGui::InputTextMultiline("##text", &sel_.text, ImVec2(-1, -1), ImGuiInputTextFlags_AllowTabInput);
}

void App::drawFontPanel()
{
    if (!sel_.font_ok) {
        ImGui::TextUnformatted(L("The font could not be read.", "無法讀取這個字型。"));
    } else {
        ImGui::Text(L("Line height %u, %zu characters (%zu beyond Latin)", "行高 %u，共 %zu 個字（其中 %zu 個非拉丁字母）"),
                    sel_.font.line_skip, sel_.font.glyphs.size() + sel_.font.unicode.size(), sel_.font.unicode.size());
        ImGui::InputText(L("Sample", "範例文字"), &sel_.font_sample);
        if (sel_.font_rendered != sel_.font_sample || !sel_.font_tex) {
            if (sel_.font_tex)
                SDL_DestroyTexture(sel_.font_tex);
            sel_.font_tex = makeTexture(renderText(sel_.font, sel_.font_sample, 0xFFD070FF));
            sel_.font_rendered = sel_.font_sample;
        }
        if (sel_.font_tex) {
            float w, h;
            SDL_GetTextureSize(sel_.font_tex, &w, &h);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + w * 2 + 8, p.y + h * 2 + 8), IM_COL32(10, 10, 10, 255));
            ImGui::SetCursorScreenPos(ImVec2(p.x + 4, p.y + 4));
            ImGui::Image((ImTextureID)(intptr_t)sel_.font_tex, ImVec2(w * 2, h * 2));
            ImGui::TextDisabled("%s", L("Shown at 2x, as the game draws it.", "以 2 倍大小顯示，和遊戲的畫法相同。"));
        }
    }
    ImGui::SeparatorText(L("Make a font from TTF / OTF", "用 TTF / OTF 製作字型"));
    ImGui::SetNextItemWidth(120);
    ImGui::InputInt(L("Pixel size", "像素大小"), &bake_size_);
    bake_size_ = std::max(6, std::min(99, bake_size_));
    ImGui::InputTextMultiline(L("Extra characters", "額外的字"), &extra_chars_, ImVec2(-1, 60));
    if (ImGui::Button(L("Characters from a text file...", "從文字檔加入字...")))
        openDialog(DialogPurpose::CharsFile, false, false, "Text", "txt;tsv;csv");
    ImGui::SameLine();
    // one button per language pack of the game (localization/<code>/), none named here
    {
        std::vector<std::string> packs;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(std::filesystem::u8path(game_dir_) / "localization", ec), end;
             !ec && it != end; it.increment(ec))
            if (it->is_directory(ec))
                packs.push_back(it->path().filename().u8string());
        std::sort(packs.begin(), packs.end());
        for (const std::string& code : packs) {
            ImGui::SameLine();
            const std::string label = LS("Characters of ", "取用字元：") + code;
            if (ImGui::Button(label.c_str())) {
                std::string t;
                for (const char* name : {"strings.tsv", "strings.txt"}) {
                    Bytes b;
                    if (readCurrent(("localization/" + code + "/" + name).c_str(), &b)) {
                        t.assign(b.begin(), b.end());
                        break;
                    }
                }
                extra_chars_ += t;
                log(0, std::to_string(charactersOf(t).size()) + LS(" characters from the game's ", " 個字取自遊戲的 ") +
                           code + LS(" strings", " 字串"));
            }
        }
    }
    ImGui::TextDisabled(L("%zu extra characters", "額外 %zu 個字"), charactersOf(extra_chars_).size());
    if (ImGui::Button(L("New font from TTF...", "用 TTF 產生新字型...")))
        openDialog(DialogPurpose::BakeTtf, false, false, "TrueType / OpenType", "ttf;otf;ttc");
    ImGui::SameLine();
    ImGui::BeginDisabled(!sel_.font_ok);
    if (ImGui::Button(L("Add the extra characters to this font...", "把額外的字加進這個字型...")))
        openDialog(DialogPurpose::ExtendTtf, false, false, "TrueType / OpenType", "ttf;otf;ttc");
    ImGui::EndDisabled();
    ImGui::TextDisabled("%s", L("Adding keeps the original letters and adds the characters below them (how the language packs' fonts are "
                                "made). The font file is sized to this font's line height.",
                                "「加進這個字型」會保留原本的字母，把新字放在下方（語言包的字型就是這樣做的），字型大小配合原本的行高。"));
}

void App::drawSoundPanel()
{
    if (sel_.sound_ok)
        ImGui::Text("%s, %d %s, %d Hz, %d bits, %.2f s",
                    sel_.sound.codec == 1 ? "PCM" : sel_.sound.codec == 2 ? "MS-ADPCM" : "WAV", sel_.sound.channels,
                    L("ch", "聲道"), sel_.sound.rate, sel_.sound.bits, sel_.sound.seconds);
    if (sel_.in_game && ImGui::Button(L("Play original", "播放原版")))
        playSound(sel_.game_data);
    if (sel_.in_mod) {
        if (sel_.in_game)
            ImGui::SameLine();
        if (ImGui::Button(L("Play mod version", "播放 Mod 版")))
            playSound(sel_.mod_data);
    }
    ImGui::SameLine();
    if (ImGui::Button(L("Stop", "停止")) && audio_) {
        SDL_DestroyAudioStream(audio_);
        audio_ = nullptr;
    }
    if (ImGui::Button(L("Import WAV / OGG / MP3 / FLAC...", "匯入 WAV / OGG / MP3 / FLAC...")))
        openDialog(DialogPurpose::ImportSound, false, false, "Audio", "wav;ogg;mp3;flac");
    ImGui::TextDisabled("%s", L("The sound is converted to 16-bit WAV with the channels and rate of the original.",
                                "音效會轉成 16 位元 WAV，聲道數和取樣率和原檔相同。"));
}

void App::drawShaderPanel()
{
    if (!sel_.text.empty() || extension(sel_.path) == ".vert" || extension(sel_.path) == ".frag") {
        drawTextPanel();
        return;
    }
    ImGui::TextWrapped("%s", L("Compiled shaders are made from the sources (shaders/*.vert, *.frag): edit a source and use "
                               "\"Save and build shaders\".",
                               "編譯後的著色器是由原始碼（shaders/*.vert、*.frag）產生的：請修改原始碼，再按「儲存並編譯著色器」。"));
}

void App::drawPakPanel()
{
    std::vector<PakPacket> packets;
    std::string err;
    const Bytes& d = sel_.in_mod ? sel_.mod_data : sel_.game_data;
    if (readPak(d, &packets, &err))
        ImGui::Text(L("%zu packets", "%zu 個封包"), packets.size());
    else
        ImGui::TextColored(ImVec4(1, 0.4f, 0.4f, 1), "%s", err.c_str());
    if (ImGui::Button(L("Unpack into a folder...", "拆開到資料夾...")))
        openDialog(DialogPurpose::PakUnpack, false, true, nullptr, nullptr);
    ImGui::SameLine();
    if (ImGui::Button(L("Pack a folder into the mod...", "把資料夾重包進 Mod...")))
        openDialog(DialogPurpose::PakPack, false, true, nullptr, nullptr);
    ImGui::TextDisabled("%s", L("Unpacking writes packet_<n> files and pak.txt; replace files, keep pak.txt, then pack.",
                                "拆開後會有 packet_<n> 檔案和 pak.txt；替換檔案、保留 pak.txt，再重包。"));
}

void App::drawInspector()
{
    if (fx_shown_)
        return fx_.drawPreview();
    if (sel_.path.empty()) {
        ImGui::TextWrapped("%s", L("Select a file in the list to preview, edit or replace it.",
                                   "從清單選擇一個檔案來預覽、修改或替換。"));
        return;
    }
    ImGui::TextUnformatted(sel_.path.c_str());
    ImGui::TextDisabled("%s", sel_.in_mod ? (sel_.in_game ? L("Replaced by the mod", "已被 Mod 取代")
                                                          : L("New file in the mod", "Mod 新增的檔案"))
                                          : L("Game file", "遊戲檔案"));
    if (!sel_.in_mod && sel_.in_game) {
        if (ImGui::Button(L("Add to mod", "加入 Mod")))
            addToMod(sel_.path);
        ImGui::SameLine();
    }
    if (sel_.in_mod) {
        if (ImGui::Button(L("Remove from mod", "從 Mod 移除")))
            removeFromMod(sel_.path);
        ImGui::SameLine();
    }
    if (ImGui::Button(L("Save a copy...", "另存一份...")))
        openDialog(DialogPurpose::ExportFile, true, false, nullptr, nullptr, baseName(sel_.path));
    ImGui::Separator();
    ImGui::BeginChild("inspector");
    const std::string ext = extension(sel_.path);
    if (sel_.game_tex || sel_.mod_tex || !sel_.image_error.empty())
        drawTexturePanel();
    else if (ext == ".tgl")
        drawModelPanel();
    else if (sel_.kind == AssetKind::Font)
        drawFontPanel();
    else if (ext == ".wav")
        drawSoundPanel();
    else if (ext == ".pak")
        drawPakPanel();
    else if (sel_.kind == AssetKind::Shader)
        drawShaderPanel();
    else if (sel_.kind == AssetKind::Text || sel_.kind == AssetKind::Script || sel_.kind == AssetKind::Mission)
        drawTextPanel();
    else if (ext == ".agl")
        drawAnimPanel();
    else
        ImGui::TextUnformatted(L("No preview for this kind of file.", "這種檔案沒有預覽。"));
    ImGui::EndChild();
}

void App::drawLog()
{
    ImGui::BeginChild("log", ImVec2(0, 0), ImGuiChildFlags_Borders);
    for (const LogLine& l : log_) {
        const ImVec4 c = l.level == 2 ? ImVec4(1, 0.45f, 0.45f, 1) : l.level == 1 ? ImVec4(1, 0.85f, 0.4f, 1)
                                                                                  : ImVec4(0.8f, 0.8f, 0.8f, 1);
        ImGui::PushStyleColor(ImGuiCol_Text, c);
        ImGui::TextWrapped("%s", l.text.c_str());
        ImGui::PopStyleColor();
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 4)
        ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
}

void App::draw()
{
    ++frame_;
    {
        std::vector<std::pair<DialogPurpose, std::string> > results;
        {
            std::lock_guard<std::mutex> lock(dlg_mutex_);
            results.swap(dlg_results_);
        }
        for (const auto& r : results)
            handleDialog(r.first, r.second);
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("main", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
    drawMenu();
    drawNotices();
    drawNewModPopup();
    const float log_h = ImGui::GetTextLineHeightWithSpacing() * 6;
    const float body_h = ImGui::GetContentRegionAvail().y - log_h - ImGui::GetStyle().ItemSpacing.y;
    const float total_w = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("left", ImVec2(total_w * 0.24f, body_h), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
    drawModPanel();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("middle", ImVec2(total_w * 0.36f, body_h), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
    drawBrowser();
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("right", ImVec2(0, body_h), ImGuiChildFlags_Borders);
    drawInspector();
    ImGui::EndChild();
    drawLog();
    ImGui::End();
}

// --------------------------------------------------------------- C-style API

App* createApp(SDL_Window* window, SDL_Renderer* renderer, const Options& opts)
{
    return new App(window, renderer, opts);
}

void destroyApp(App* app)
{
    delete app;
}

void drawApp(App* app)
{
    app->draw();
}

bool wantsQuit(App* app)
{
    return app->quit;
}

void localeChanged(App* app)
{
    app->applyLanguage();
}

void dropFile(App* app, const char* path)
{
    app->drop(path);
}

} // namespace studio
