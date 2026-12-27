// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_STUDIO_H
#define MC2_STUDIO_H

// MechCommander 2 mod studio (F1): create and edit mods without the command
// line. The format work is done by tools/modkit; this is the interface.

#include <SDL3/SDL.h>

#include <string>

namespace studio {

struct Options {
    std::string game_dir;        // --game
    std::string mods_dir;        // --mods
    std::string open_mod;        // --open <mod id>
    std::string select;          // --select <game path> (screenshots)
    std::string import_file;     // --import <file>: as if dropped on the window (tests)
    int frame = -1;              // --frame <n>: show this frame of an animation (screenshots)
    std::string screenshot;      // --screenshot <png>: render, save, quit
    std::string lang;            // --lang auto|en|zh-TW (zh is the same; any other: en)
    std::string text_lang;       // --text <code>: open the Game text tab in that language
    std::string text_search;     // --text-search <words>
    std::string set_text;        // --set-text IDS_NAME=text: change it in the mod (tests)
    std::string fx;              // --fx <effect>: open the Effects tab with it
    double fx_time = -1;         // --fx-time <seconds>: paused at this time (screenshots)
    std::string new_from_kit;    // --new-from-kit <id>: new mod copied from the Mod Starter Kit
    bool update_check = true;    // --no-update-check
};

class App;

App* createApp(SDL_Window* window, SDL_Renderer* renderer, const Options& opts);
void destroyApp(App* app);
// One frame of interface (between ImGui::NewFrame and ImGui::Render).
void drawApp(App* app);
bool wantsQuit(App* app);
// Called for SDL_EVENT_LOCALE_CHANGED.
void localeChanged(App* app);
// Called for SDL_EVENT_DROP_FILE.
void dropFile(App* app, const char* path);

} // namespace studio

#endif
