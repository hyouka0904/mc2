// SPDX-License-Identifier: GPL-3.0-only
// mc2modstudio - visual mod tool for MechCommander 2 (F1-F4).
//
//   mc2modstudio [--game <dir>] [--mods <dir>] [--open <mod id>]
//                [--lang auto|en|zh-TW] [--no-update-check]
//                [--select <game path>] [--screenshot <out.png>]
//                [--text <language> [--text-search <words>] [--set-text IDS_NAME=text]]
//                [--fx <effect> [--fx-time <seconds>]]
//                [--new-from-kit <id>]
//
// --screenshot renders the interface a few frames, saves it and exits (used
// by the tests with SDL_VIDEO_DRIVER=offscreen).

#include "studio.h"

#include "mc2_version.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // WinMain on Windows
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <cstdio>
#include <cstring>
#include <string>

static void usage()
{
    printf("MechCommander 2 mod studio %s\n"
           "usage: mc2modstudio [--game <dir>] [--mods <dir>] [--open <mod id>]\n"
           "                    [--lang auto|en|zh-TW] [--no-update-check] [--select <game path>] [--screenshot <out.png>]\n"
           "                    [--text <language> [--text-search <words>] [--set-text IDS_NAME=text]]\n"
           "                    [--new-from-kit <id>] [--import <file|folder>] [--frame <n>]\n"
           "                    [--fx <effect> [--fx-time <seconds>]]\n",
           MC2_VERSION);
}

static bool saveScreenshot(SDL_Renderer* r, const std::string& path)
{
    SDL_Surface* s = SDL_RenderReadPixels(r, nullptr);
    if (!s)
        return false;
    const bool ok = SDL_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}

int main(int argc, char** argv)
{
    studio::Options opts;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        if (a == "--game")
            opts.game_dir = next();
        else if (a == "--mods")
            opts.mods_dir = next();
        else if (a == "--open")
            opts.open_mod = next();
        else if (a == "--select")
            opts.select = next();
        else if (a == "--import")
            opts.import_file = next();
        else if (a == "--frame")
            opts.frame = atoi(next().c_str());
        else if (a == "--screenshot")
            opts.screenshot = next();
        else if (a == "--lang")
            opts.lang = next();
        else if (a == "--text")
            opts.text_lang = next();
        else if (a == "--text-search")
            opts.text_search = next();
        else if (a == "--set-text")
            opts.set_text = next();
        else if (a == "--fx")
            opts.fx = next();
        else if (a == "--fx-time")
            opts.fx_time = atof(next().c_str());
        else if (a == "--new-from-kit")
            opts.new_from_kit = next();
        else if (a == "--no-update-check")
            opts.update_check = false;
        else if (a == "--version" || a == "-version") {
            printf("MechCommander 2 mod studio %s\n", MC2_VERSION);
            return 0;
        } else {
            usage();
            return a == "--help" || a == "-h" ? 0 : 2;
        }
    }
    if (!opts.screenshot.empty())
        opts.update_check = false;

    SDL_SetHint(SDL_HINT_APP_NAME, "MechCommander 2 Mod Studio");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_InitSubSystem(SDL_INIT_AUDIO); // previews only; fine without
    const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    const int w = opts.screenshot.empty() ? int(1360 * (scale > 0 ? scale : 1)) : 1280;
    const int h = opts.screenshot.empty() ? int(840 * (scale > 0 ? scale : 1)) : 800;
    const std::string title = std::string("MechCommander 2 Mod Studio ") + MC2_VERSION;
    SDL_Window* window = SDL_CreateWindow(title.c_str(), w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // fixed layout
    ImGui::StyleColorsDark();
    ImGui::GetStyle().ScaleAllSizes(scale > 0 ? scale : 1);
    ImGui::GetStyle().FontScaleDpi = scale > 0 ? scale : 1;
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    studio::App* app = studio::createApp(window, renderer, opts);
    int frame = 0;
    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT ||
                (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && e.window.windowID == SDL_GetWindowID(window)))
                running = false;
            if (e.type == SDL_EVENT_LOCALE_CHANGED)
                studio::localeChanged(app);
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data)
                studio::dropFile(app, e.drop.data);
        }
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(50);
            continue;
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        studio::drawApp(app);
        ImGui::Render();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 20, 22, 26, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        if (!opts.screenshot.empty() && ++frame == 8) {
            const bool ok = saveScreenshot(renderer, opts.screenshot);
            fprintf(stderr, "screenshot %s: %s\n", opts.screenshot.c_str(), ok ? "saved" : SDL_GetError());
            running = false;
        }
        SDL_RenderPresent(renderer);
        if (studio::wantsQuit(app))
            running = false;
    }
    studio::destroyApp(app);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
