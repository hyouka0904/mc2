// SPDX-License-Identifier: GPL-3.0-only
#ifndef GAMEOS_RUN_OPTIONS_H
#define GAMEOS_RUN_OPTIONS_H

// Command line options handled by GameOS itself (the game parses its own
// options separately and ignores these):
//
//   -fixedstep <ms>          deterministic mode: every logic step advances the
//                            clock by exactly <ms> milliseconds and frameRate
//                            is 1000/<ms>; the main loop does not sleep.
//                            Without it the game logic runs in steps of
//                            1/60 second of real time (gameosmain.cpp)
//   -seed <n>                fixed random seed (replaces time based seeds)
//   -capture-frames a,b,c    save the back buffer of these frame numbers
//                            (1-based) as PNG files
//   -capture-dir <dir>       where captures go (default: current directory)
//   -exit-after <n>          quit after frame <n> (default: last capture frame)
//   -input-script <file>     replay mouse/keyboard events (utils/input_script.h)
//   -perf-csv <file>         write per-frame statistics (frame, wall-clock ms,
//                            draw calls, pipeline changes, distinct pipelines,
//                            CPU ms of the main thread)
//   -mods <dir>              load the enabled mods from <dir> (default: ./mods
//                            if it exists)
//   -modpack <modpack.ini>   load exactly the mods a modpack lists
//   -datapath <dir>          game directory (the one that holds data/); the
//                            default is the current directory, else the
//                            executable's directory, ../share/mechcommander2
//                            next to it (Linux packages), mc2.app/Contents/
//                            Resources or the folder of mc2.app
//   -version                 print the version and exit
//   -report                  write a bug report zip (logs, settings, replays,
//                            system) to the desktop, print its path and exit
//   -renderer gl|gpu         graphics backend: SDL3 GPU (Vulkan / D3D12 /
//                            Metal) or OpenGL. Without it the game uses SDL3
//                            GPU and falls back to OpenGL if that cannot start
//   -no-batching             draw every gos_Draw* call on its own instead of
//                            merging consecutive calls with the same state
//   -gpu-shapes              experimental: also draw solid 3D model parts with
//                            gos_RenderShape (GPU transform and lighting; the
//                            lighting does not match the game yet)
//   -shader-reload           development: recompile shaders whose source files
//                            changed (checked twice a second)
//   -windowed                stay in a window even if the game asks for
//                            fullscreen (fullscreen depends on the window
//                            manager, which makes captures environment specific)
//   -noupdatecheck           do not look for a newer release on GitHub (also
//                            MC2_NO_UPDATE_CHECK=1; deterministic and scripted
//                            runs never check)
//   -frame-pace <ms>         fixed-step mode: each frame takes at least <ms>
//                            of real time (two instances that talk to each
//                            other keep the same pace on a busy machine)
//   -logic-steps <n>         fixed-step mode: run <n> steps of game logic
//                            before each drawn frame (1..8, default 1), as a
//                            slow machine does in real time. Frame numbers
//                            (scripts, captures, -exit-after) count logic
//                            steps, so a run must give the same results
//                            whatever <n> is (tests: drawing does not change
//                            the simulation)
//   -bot-port <port>         let one outside program (a bot) drive the game
//                            over TCP on 127.0.0.1:<port> (proto/mc2api.proto,
//                            bot/bot_server.h)
//   -headless                no window, no sound (M8 A1): the window is
//                            hidden and, where SDL's offscreen video driver
//                            works (EGL), no display is needed; OpenGL unless
//                            -renderer says otherwise; implies
//                            -draw-captures-only, -windowed, -noupdatecheck
//                            and the dummy audio driver. With -fixedstep and
//                            -bot-port the game runs as fast as it can
//   -draw-captures-only      tests: the game still runs all of its drawing
//                            code every frame, but the renderer only draws
//                            the frames given to -capture-frames (software
//                            rendering is most of a headless test's time)

#include <stdint.h>
#include <string>
#include <vector>

// std::string first defined under a #pragma pack gets a smaller alignment
// and a different layout in some files (see gameos.hpp)
static_assert(alignof(std::string) == alignof(void*), "std::string defined under #pragma pack");
static_assert(alignof(std::vector<uint32_t>) == alignof(void*), "std::vector defined under #pragma pack");

namespace gos_run_options {

struct Options {
    uint32_t fixed_step_us = 0;     // 0 = real time
    bool has_seed = false;
    uint32_t seed = 0;
    std::vector<uint32_t> capture_frames; // sorted, unique
    std::string capture_dir = ".";
    uint32_t exit_after_frame = 0;  // 0 = never
    std::string input_script;       // empty = none
    bool windowed = false;
    bool shader_reload = false;
    bool batching = true;
    bool gpu_shapes = false;
    std::string renderer;           // "gl", "gpu" or empty (gpu, else gl)
    std::string perf_csv;           // empty = none
    std::string mods_dir;           // empty = ./mods if present
    std::string modpack;            // empty = none
    std::string data_path;          // empty = search (see -datapath)
    bool print_version = false;     // -version
    bool make_report = false;       // -report
    bool no_update_check = false;   // -noupdatecheck
    bool draw_captures_only = false; // -draw-captures-only
    uint32_t frame_pace_us = 0;     // -frame-pace (0 = as fast as possible)
    uint32_t logic_steps = 1;       // -logic-steps: game logic steps per drawn frame
    uint16_t bot_port = 0;          // -bot-port (0 = no bot interface)
    bool headless = false;          // -headless

    bool should_capture(uint32_t frame) const;
    // a capture frame in (after, upto]: a drawn frame that ran several
    // logic steps (bot lockstep) still takes the shot it stepped over
    // returns that frame (it names the file), 0 for none
    uint32_t capture_in(uint32_t after, uint32_t upto) const;
};

// Returns false and sets *error for malformed values. Unknown arguments are
// left for the game.
bool parse(int argc, const char* const* argv, Options& out, std::string* error);

// "capture_000300.png"
std::string capture_file_name(uint32_t frame);

} // namespace gos_run_options

#endif
