// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_STUDIO_FXPANEL_H
#define MC2_STUDIO_FXPANEL_H

// The Effects tab (F17): the game's weapon and explosion effects, a preview
// that plays them, export to and import from a folder, picture sequences as
// effects, and how each weapon's shot looks.

#include "mk_fx.h"
#include "mk_fxsim.h"

#include <SDL3/SDL.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace studio {

class FxPanel {
public:
    // Set by the app
    SDL_Renderer* renderer = nullptr;
    std::function<const char*(const char* en, const char* zh)> tr;
    std::function<void(int level, const std::string&)> log;
    std::function<bool()> require_mod;
    std::function<void()> mod_changed;
    enum Dialog { ExportTo, ImportFrom, Pictures, Sheet };
    std::function<void(Dialog)> ask; // answered with chosen()

    ~FxPanel();
    void setGame(const mc2mk::GameFiles* game); // nullptr: none
    void setMod(const std::string& mod_dir);    // after every change of the mod
    void open(const std::string& effect);       // by name; "" shows nothing
    void chosen(Dialog d, const std::string& path);
    // A folder: an exported effect, or numbered pictures
    void openFolder(const std::string& dir);
    void hold(double seconds); // stop at this time (tests)
    void drawList();
    void drawPreview();

private:
    void load();
    void show(const mc2mk::FxLibrary& lib);
    void restart();
    void toMod(const mc2mk::FxImport& fx);
    void checkFolder();
    void makeSequence();
    void drawWeapons();
    void drawSequence();
    SDL_Texture* texture(const std::string& name, bool opaque);
    SDL_Texture* render(int w, int h);
    void clearTextures();

    const mc2mk::GameFiles* game_ = nullptr;
    std::string mod_dir_;
    bool loaded_ = false;
    std::string error_;
    mc2mk::FxGame fx_;
    std::vector<std::string> mod_effects_; // names of the mod's own .fx files
    std::string filter_, name_;            // of the effect shown
    // the effect shown
    mc2mk::FxLibrary lib_;
    std::map<std::string, mc2mk::Image> own_textures_; // not in game or mod yet
    std::map<std::string, SDL_Texture*> textures_;
    mc2mk::FxPlayer player_;
    double length_ = 0;
    float radius_ = 10, zoom_ = 1, yaw_ = 0.5f, pitch_ = 0.6f, speed_ = 0;
    bool playing_ = true, loop_ = true, grid_ = true;
    int background_ = 0;
    uint32_t seed_ = 1;
    SDL_Texture* target_ = nullptr;
    int tw_ = 0, th_ = 0;
    // a folder that is being edited: shown again whenever a file changes
    std::string folder_, folder_stamp_, folder_error_;
    double folder_checked_ = 0;
    mc2mk::FxImport folder_fx_;
    // picture sequence
    std::vector<std::string> pictures_;
    mc2mk::FxSequenceOptions seq_;
    mc2mk::FxImport seq_fx_;
    std::string seq_error_;
    int seq_weapon_ = 0, seq_slot_ = 2;
    // weapon
    int weapon_ = -1;
    mc2mk::FxWeapon edit_, saved_;
};

} // namespace studio

#endif
