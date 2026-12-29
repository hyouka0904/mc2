#include "gameos.hpp"
#include "gos_env.h"
#include "gos_render.h"
#include <stdio.h>
#include <time.h>
#include <string.h>

#include <SDL3/SDL.h>
#include "gos_input.h"
#include "gos_script.h"

#include "utils/camera.h"
#include "render/render_device.h"
#include "utils/timing.h"
#include "utils/run_options.h"
#include "bot/bot_server.h"
#include "utils/png_writer.h"
#include "utils/input_script.h"
#include "utils/log_file.h"
#include "platform_clock.h"

#include <algorithm>
#include <vector>
#include <chrono>
#include <thread>
#include <filesystem>
#include <system_error>

#include <signal.h>

extern bool gos_CreateRenderer(graphics::RenderContextHandle ctx_h, graphics::RenderWindowHandle win_h, int w, int h);
extern void gos_DestroyRenderer();
extern void gos_RendererBeginFrame();
extern void gos_RendererEndFrame();
extern void gos_RendererHandleEvents();
extern void gos_RenderUpdateDebugInput();
extern void gos_RenderEnableDebugDrawCalls();
extern bool gos_RenderGetEnableDebugDrawCalls();

extern bool gosExitGameOS();
extern void gos_SetForceWindowed(bool windowed);
extern void gos_UpdateProjection();
extern void gos_SetShaderHotReload(bool enable);
extern void gos_SetDrawBatching(bool enable);
extern void gos_SetGPUShapes(bool enable);

#include "gameos_sound.h"
#include "mods/gos_mods.h"
#include "mc2_version.h"
#include "utils/report_bundle.h"
#include "update/gos_update.h"

static bool g_exit = false;
extern SDL_Window* g_sdl_window;

static void handle_key_down( const SDL_KeyboardEvent& key ) {
    switch( key.key ) {
        case SDLK_ESCAPE:
            if(key.mod & SDL_KMOD_RALT)
                g_exit = true;
            break;
        case SDLK_D:
            if(key.mod & SDL_KMOD_RALT)
                gos_RenderEnableDebugDrawCalls();
            break;
    }
}

static void process_events( void ) {

    input::beginUpdateMouseState();
    input::beginTextFrame();
    input::initGamepads();

    SDL_Event event;
    while( SDL_PollEvent( &event ) ) {
        switch( event.type ) {
        case SDL_EVENT_KEY_DOWN:
            handle_key_down( event.key );
            // fallthrough
        case SDL_EVENT_KEY_UP:
            input::handleKeyEvent(&event);
            break;
        case SDL_EVENT_TEXT_INPUT:
            if (!input::isScriptedInput())
                input::handleTextInput(event.text.text);
            break;
        case SDL_EVENT_QUIT:
            g_exit = true;
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            // mouse coordinates are normalised by the drawable size
            Environment.drawableWidth = event.window.data1;
            Environment.drawableHeight = event.window.data2;
            gos_render::device()->setViewport(0, 0, event.window.data1, event.window.data2);
            gos_UpdateProjection(); // keep the frame's aspect ratio
            SPEW(("INPUT", "resize event: w: %d h:%d\n", event.window.data1, event.window.data2));
            break;
        case SDL_EVENT_MOUSE_MOTION:
            input::handleMouseMotion(&event);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input::handleMouseWheel(&event);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
            input::handleGamepadEvent(&event);
            break;
        }
    }

    int win_w = 0, win_h = 0;
    if (g_sdl_window)
        SDL_GetWindowSize(g_sdl_window, &win_w, &win_h);
    input::updateGamepad((float)win_h);

    input::updateMouseState();
    input::updateKeyboardState();
}

// Between two logic steps of one drawn frame: no new events, so what was
// pressed in the last step is now held and the mouse has not moved (the
// next step must not see the same click again)
static void settle_input( void ) {
    input::beginUpdateMouseState();
    input::resetKeypress();
    input::updateMouseState();
    input::updateKeyboardState();
}

extern bool g_disable_quads;

static void draw_screen( void )
{
    g_disable_quads = false;
    gos_render::Device* dev = gos_render::device();
    dev->setViewport(0, 0, Environment.drawableWidth, Environment.drawableHeight);

    // Render states deliberately persist across frames (GameOS semantics the
    // game code relies on); clear() forces depth writes on so the depth
    // buffer is cleared every frame.
    dev->clear(true, true);

    gos_RendererBeginFrame();
    Environment.UpdateRenderers();
    gos_RendererEndFrame();

    dev->endShader();
}

extern float frameRate;


static void apply_script_event(const input_script::Event& e)
{
    switch (e.type) {
    case input_script::Type::Move:
        input::scriptedMouseMove(e.x, e.y);
        break;
    case input_script::Type::ButtonDown:
        fprintf(stderr, "[input] click %d at %d,%d%s\n", e.button, (int)input::getMouseInfo()->x_,
                (int)input::getMouseInfo()->y_,
                gos_ScriptButtonAt((int)input::getMouseInfo()->x_, (int)input::getMouseInfo()->y_).c_str());
        [[fallthrough]];
    case input_script::Type::ButtonUp:
        input::scriptedMouseButton(e.button, e.type == input_script::Type::ButtonDown);
        break;
    case input_script::Type::Wheel:
        input::scriptedMouseWheel(e.value);
        break;
    case input_script::Type::KeyDown:
    case input_script::Type::KeyUp: {
        SDL_Scancode sc = SDL_GetScancodeFromName(e.key.c_str());
        if (sc == SDL_SCANCODE_UNKNOWN)
            fprintf(stderr, "input script: unknown key '%s'\n", e.key.c_str());
        else {
            // Num Lock is a toggle SDL keeps; scripted keys bypass SDL
            if (sc == SDL_SCANCODE_NUMLOCKCLEAR && e.type == input_script::Type::KeyDown)
                SDL_SetModState((SDL_Keymod)(SDL_GetModState() ^ SDL_KMOD_NUM));
            input::scriptedKey(sc, e.type == input_script::Type::KeyDown);
        }
        break;
    }
    case input_script::Type::PadDown:
    case input_script::Type::PadUp:
        input::scriptedPadButton(e.button, e.type == input_script::Type::PadDown);
        break;
    case input_script::Type::PadAxis:
        input::scriptedPadAxis(e.button, e.value);
        break;
    case input_script::Type::Wait:
        fprintf(stderr, "[input] waited for '%s'\n", e.key.c_str());
        break;
    case input_script::Type::PointAtButton:
        fprintf(stderr, "[input] button %d at %d,%d\n", e.button, e.x, e.y);
        input::scriptedMouseMove(e.x, e.y);
        break;
    case input_script::Type::ListButtons:
        gos_ScriptListButtons();
        break;
    case input_script::Type::Quit:
        fprintf(stderr, "[input] quit\n");
        g_exit = true;
        break;
    case input_script::Type::Text:
        fprintf(stderr, "[input] text '%s'%s\n", e.key.c_str(), input::textInputActive() ? "" : " (no edit box asked for text)");
        input::handleTextInput(e.key.c_str());
        break;
    }
}

// Whether a script's wait or button can happen now (input_script::Player)
static bool script_event_ready(input_script::Event& e)
{
    if (e.type == input_script::Type::Wait)
        return log_file::matched() > (size_t)e.button;   // its number among the waits
    if (e.type == input_script::Type::PointAtButton)
        return gos_ScriptButtonCentre(e.button, &e.x, &e.y);
    return true;
}


// Reads the back buffer of the frame just drawn and saves it as PNG.
static bool capture_frame(graphics::RenderWindowHandle win, const gos_run_options::Options& opts, uint32_t frame)
{
    int w = 0, h = 0;
    graphics::get_drawable_size(win, &w, &h);
    if (w <= 0 || h <= 0)
        return false;
    std::vector<uint8_t> pixels((size_t)w * h * 4);
    if (!gos_render::device()->readPixels(w, h, pixels.data()))
        return false;
    const std::string path = opts.capture_dir + "/" + gos_run_options::capture_file_name(frame);
    const bool ok = png_writer::write_file(path, pixels.data(), w, h, w * 4, true);
    fprintf(stderr, "CAPTURE: frame %u -> %s%s\n", frame, path.c_str(), ok ? "" : " (FAILED)");
    return ok;
}

#ifndef PLATFORM_WINDOWS
// MessageBox handler that asks the user with an SDL dialog. Falls back to the
// automatic answer when the dialog cannot be shown.
static int sdl_message_box(const char* caption, const char* message, UINT type)
{
    fprintf(stderr, "MSGBOX: %s : %s\n", caption, message);

    struct Button { int id; const char* text; };
    static const Button ok[] = {{IDOK, "OK"}};
    static const Button ok_cancel[] = {{IDOK, "OK"}, {IDCANCEL, "Cancel"}};
    static const Button abort_retry_ignore[] = {{IDABORT, "Abort"}, {IDRETRY, "Retry"}, {IDIGNORE, "Ignore"}};
    static const Button yes_no_cancel[] = {{IDYES, "Yes"}, {IDNO, "No"}, {IDCANCEL, "Cancel"}};
    static const Button yes_no[] = {{IDYES, "Yes"}, {IDNO, "No"}};
    static const Button retry_cancel[] = {{IDRETRY, "Retry"}, {IDCANCEL, "Cancel"}};
    const Button* buttons = ok;
    int num_buttons = 1;
#define MC2_BUTTONS(a) (buttons = a, num_buttons = (int)(sizeof(a) / sizeof(a[0])))
    switch (type & MB_TYPEMASK) {
        case MB_OKCANCEL: MC2_BUTTONS(ok_cancel); break;
        case MB_ABORTRETRYIGNORE: MC2_BUTTONS(abort_retry_ignore); break;
        case MB_YESNOCANCEL: MC2_BUTTONS(yes_no_cancel); break;
        case MB_YESNO: MC2_BUTTONS(yes_no); break;
        case MB_RETRYCANCEL: MC2_BUTTONS(retry_cancel); break;
        default: break;
    }
#undef MC2_BUTTONS
    const int fallback = platform_auto_answer_message_box(type);

    SDL_MessageBoxButtonData data[3];
    for (int i = 0; i < num_buttons; ++i) {
        const Button& b = buttons[i];
        SDL_MessageBoxButtonData& d = data[i];
        d = SDL_MessageBoxButtonData();
        d.buttonID = b.id;
        d.text = b.text;
        if (i == 0)
            d.flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
        if (b.id == fallback)
            d.flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    }

    SDL_MessageBoxData box = {};
    switch (type & MB_ICONMASK) {
        case MB_ICONERROR: box.flags = SDL_MESSAGEBOX_ERROR; break;
        case MB_ICONWARNING: box.flags = SDL_MESSAGEBOX_WARNING; break;
        default: box.flags = SDL_MESSAGEBOX_INFORMATION; break;
    }
    extern SDL_Window* g_sdl_window;
    box.window = g_sdl_window;
    box.title = caption;
    box.message = message;
    box.numbuttons = num_buttons;
    box.buttons = data;

    int pressed = -1;
    if (!SDL_ShowMessageBox(&box, &pressed) || pressed < 0)
        return fallback;
    return pressed;
}
#endif

// The game opens its data relative to the current directory. When it is
// started from a file manager (Finder, Explorer) the current directory is
// somewhere else, so look for the game data next to the executable, in
// ../share/mechcommander2 (Linux packages: bin/mc2 + share/mechcommander2/),
// in the .app bundle's resources, or next to the .app bundle.
static void find_game_directory(const std::string& data_path)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!data_path.empty()) {
        fs::current_path(data_path, ec);
        if (ec)
            fprintf(stderr, "-datapath %s: %s\n", data_path.c_str(), ec.message().c_str());
        else if (!fs::is_directory("data", ec))
            fprintf(stderr, "-datapath %s: no data directory there\n", data_path.c_str());
        return;
    }
    if (fs::is_directory("data", ec))
        return;
    const char* base = SDL_GetBasePath();
    if (!base)
        return;
    fs::path dir = fs::path(base);
    if (dir.filename().empty())
        dir = dir.parent_path(); // trailing separator
    std::vector<fs::path> candidates = {dir, dir.parent_path() / "share" / "mechcommander2"};
    // .app bundle: <folder>/MC2.app/Contents/Resources
    if (dir.filename() == "Resources" && dir.parent_path().filename() == "Contents")
        candidates.push_back(dir.parent_path().parent_path().parent_path());
    for (const fs::path& c : candidates) {
        if (fs::is_directory(c / "data", ec)) {
            fs::current_path(c, ec);
            if (!ec)
                fprintf(stderr, "Game directory: %s\n", c.string().c_str());
            return;
        }
    }
}

#ifdef _WIN32
void gos_AttachParentConsole(); // win_console.cpp
#endif

#ifndef DISABLE_GAMEOS_MAIN
int main(int argc, char** argv)
{
#ifdef _WIN32
    gos_AttachParentConsole();
#endif
    // The game started again with administrator rights to put a part update
    // into a folder it cannot write (see gos_update.h); nothing else runs.
    if (argc == 3 && strcmp(argv[1], "-apply-update") == 0)
        return gos_update::runApplyPlan(argv[2]);
    gos_run_options::Options run_opts;
    {
        std::string error;
        if (!gos_run_options::parse(argc, argv, run_opts, &error)) {
            fprintf(stderr, "error: %s\n", error.c_str());
            return 2;
        }
    }
    if (run_opts.print_version) {
        printf("MechCommander 2 %s\n", MC2_VERSION);
        return 0;
    }
    // Before a log of its own: starting one would push out an older log
    if (run_opts.make_report) {
        std::string error;
        const std::string path = report_bundle::make(&error);
        if (path.empty()) {
            fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        printf("Bug report: %s\n", path.c_str());
        return 0;
    }
    // Copy everything printed into <user dir>/logs (players send it with bug
    // reports); MC2_NO_LOG_FILE=1 turns it off
    if (!gos_Env(GosEnv::NO_LOG_FILE)) {
        char log_dir[1024];
        if (gos_GetUserDataDirectory(log_dir, sizeof(log_dir)))
            log_file::start(std::string(log_dir) + "/logs");
    }
    fprintf(stderr, "MechCommander 2 %s\n", MC2_VERSION);
    if (!log_file::path().empty())
        fprintf(stderr, "Log file: %s\n", log_file::path().c_str());
    find_game_directory(run_opts.data_path);
    // Before the game initialises: it seeds and reads the clock during startup
    platform_clock::set_fixed_step(run_opts.fixed_step_us);
#ifndef PLATFORM_WINDOWS
    // Real dialogs only when someone can answer them: not in deterministic or
    // scripted runs, and not when MC2_NO_DIALOGS is set (CI, test scripts).
    if (!run_opts.fixed_step_us && run_opts.input_script.empty() && !gos_Env(GosEnv::NO_DIALOGS))
        platform_set_message_box_handler(sdl_message_box);
#endif
    if (run_opts.has_seed)
        gos_SetFixedRandomSeed(run_opts.seed);
    gos_SetForceWindowed(run_opts.windowed);
    gos_SetShaderHotReload(run_opts.shader_reload);
    gos_SetDrawBatching(run_opts.batching);
    gos_SetGPUShapes(run_opts.gpu_shapes);
    // SDL3 GPU unless -renderer says otherwise; OpenGL is the fallback
#ifndef MC2_NO_OPENGL
    gos_render::registerGLBackend();
#endif
    const bool explicit_renderer = !run_opts.renderer.empty();
    if (run_opts.headless) {
        // M8 A1: no display needed where the offscreen driver works (a set
        // SDL_VIDEO_DRIVER wins); no sound device
        if (!SDL_getenv("SDL_VIDEO_DRIVER"))
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        graphics::set_hidden_windows(true);
    }
    {
#ifndef MC2_NO_OPENGL
        gos_render::Backend b = run_opts.headless ? gos_render::Backend::GL : gos_render::Backend::GPU;
#else
        gos_render::Backend b = gos_render::Backend::GPU;
#endif
        if (explicit_renderer)
            gos_render::parseBackend(run_opts.renderer.c_str(), &b);
        gos_render::setBackend(b);
    }

    // Mods must be active before the game opens its first data file
    {
        std::string report;
        char user_dir[1024];
        const bool have_user_dir = gos_GetUserDataDirectory(user_dir, sizeof(user_dir));
        const bool ok = gos_ModsInit(run_opts.mods_dir.empty() ? NULL : run_opts.mods_dir.c_str(),
                                     run_opts.modpack.empty() ? NULL : run_opts.modpack.c_str(),
                                     have_user_dir ? user_dir : NULL, &report);
        if (gos_ModsActive() || !ok || report != "no mods\n")
            fprintf(stderr, "MODS: %s", report.c_str());
        if (!ok) {
            fprintf(stderr, "error: the requested mods cannot be loaded (see above)\n");
            return 3;
        }
    }

    std::vector<input_script::Event> script_events;
    if (!run_opts.input_script.empty()) {
        std::string error;
        if (!input_script::load_file(run_opts.input_script, script_events, &error)) {
            fprintf(stderr, "error: %s\n", error.c_str());
            return 2;
        }
        input::setScriptedInput(true);
    }
    input_script::Player script_player(std::move(script_events));
    if (script_player.hasHolds() && !log_file::running()) {
        fprintf(stderr, "error: %s: 'wait' needs the log file (MC2_NO_LOG_FILE is set or the user folder cannot be written)\n",
                run_opts.input_script.c_str());
        return 2;
    }
    {
        std::vector<std::string> waits;
        for (const input_script::Event& e : script_player.events())
            if (e.type == input_script::Type::Wait)
                waits.push_back(e.key);
        log_file::watch(waits);
    }

    FILE* perf_csv = NULL;
    if (!run_opts.perf_csv.empty()) {
        perf_csv = fopen(run_opts.perf_csv.c_str(), "w");
        if (!perf_csv) {
            fprintf(stderr, "error: cannot write %s\n", run_opts.perf_csv.c_str());
            return 2;
        }
        fprintf(perf_csv, "frame,frame_ms,draw_calls,pipeline_changes,pipelines,cpu_ms\n");
    }


    // gather command line
	size_t cmdline_len = 0;
    for(int i=0;i<argc;++i) {
        cmdline_len += strlen(argv[i]);
        cmdline_len += 1; // ' '
    }
    char* cmdline = new char[cmdline_len + 1];
    size_t offset = 0;
    for(int i=0;i<argc;++i) {
        size_t arglen = strlen(argv[i]);
        memcpy(cmdline + offset, argv[i], arglen);
        cmdline[offset + arglen] = ' ';
        offset += arglen + 1;
    }
    cmdline[cmdline_len] = '\0';

    // fills in Environment structure
    GetGameOSEnvironment(cmdline);

    delete[] cmdline;
    cmdline = NULL;

    int w = Environment.screenWidth;
    int h = Environment.screenHeight;

    graphics::RenderWindowHandle win = graphics::create_window("MechCommander 2 " MC2_VERSION, w, h);
    graphics::RenderContextHandle ctx = win ? graphics::init_render_context(win) : NULL;
    if (!ctx && run_opts.headless && !SDL_getenv("SDL_VIDEO_DRIVER")) {
        // no offscreen OpenGL here (EGL): a hidden window on the usual driver
        fprintf(stderr, "headless: offscreen video unavailable (%s), using a hidden window\n", SDL_GetError());
        if (win)
            graphics::destroy_window(win);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        win = graphics::create_window("MechCommander 2 " MC2_VERSION, w, h);
        ctx = win ? graphics::init_render_context(win) : NULL;
    }
    if(!win || !ctx)
        return 1;
    if (run_opts.headless)
        fprintf(stderr, "headless: video driver %s\n", SDL_GetCurrentVideoDriver());

    graphics::make_current_context(ctx);

    if (!gos_CreateRenderer(ctx, win, w, h)) {
        if (explicit_renderer || gos_render::backend() != gos_render::Backend::GPU)
            return 1;
        // e.g. no Vulkan driver: the window must be recreated for OpenGL
        fprintf(stderr, "SDL3 GPU renderer unavailable: falling back to OpenGL\n");
        graphics::destroy_render_context(ctx);
        graphics::destroy_window(win);
        gos_render::setBackend(gos_render::Backend::GL);
        win = graphics::create_window("MechCommander 2 " MC2_VERSION, w, h);
        ctx = win ? graphics::init_render_context(win) : NULL;
        if (!ctx)
            return 1;
        graphics::make_current_context(ctx);
        if (!gos_CreateRenderer(ctx, win, w, h))
            return 1;
    }
    if(!gos_CreateAudio())
    {   // not an error
        SPEW(("AUDIO", "Failed to create audio\n"));
    }

    Environment.InitializeGameEngine();

    // Look for a newer release in the background; the main menu shows it.
    // Never in deterministic or scripted runs (tests).
    // MC2_UPDATE_URL (a test server) checks in every kind of run.
    const bool update_test = gos_Env(GosEnv::UPDATE_URL) != NULL;
    char user_dir[1024];
    if (gos_GetUserDataDirectory(user_dir, sizeof(user_dir))) {
        // The options screen keeps "receive test versions" in update.ini
        gos_update::setStatePath(std::string(user_dir) + "/update.ini");
        if (!run_opts.no_update_check && (update_test || (!run_opts.fixed_step_us && run_opts.input_script.empty()))) {
            gos_update::Config cfg;
            cfg.currentVersion = MC2_VERSION;
            cfg.statePath = std::string(user_dir) + "/update.ini";
            gos_update::startCheck(cfg);
        } else {
            fprintf(stderr, "update check: skipped (%s)\n", run_opts.no_update_check ? "turned off on the command line" : "test run");
        }
        // Files the previous update moved aside, old packages
        gos_update::setLaunchCommand(argc, argv);
        gos_update::cleanupAfterUpdate(MC2_VERSION);
    }


	timing::init();

    // The game logic runs in fixed steps (M8 A0): every step sees the same
    // frameLength, so how often the screen is drawn does not change the
    // simulation. Real time: steps of 1/60 second; a frame that took longer
    // runs the missed steps before it is drawn (at most kMaxSteps, after
    // that the game slows down rather than falling further behind).
    // -fixedstep: each step advances the virtual clock by its step and
    // -logic-steps steps run per drawn frame. Frame numbers (scripts,
    // captures, -exit-after) count logic steps.
    const uint32_t kRealStepUs = 1000000 / 60;
    const uint32_t kMaxSteps = 4;
    const bool fixed = platform_clock::is_fixed();
    const uint32_t step_us = fixed ? platform_clock::fixed_step_us() : kRealStepUs;
    uint64_t behind_us = 0;
    auto last_time = std::chrono::steady_clock::now();
    frameRate = 1e6f / (float)step_us;

    // -bot-port: an outside program may hold the game logic in lockstep
    // (bot/bot_server.h). Then each drawn frame runs the steps it asked for,
    // up to kMaxBotSteps, and none while it has not asked.
    const uint32_t kMaxBotSteps = 60;
    if (run_opts.bot_port && !bot_server::start(run_opts.bot_port, MC2_VERSION, step_us))
        g_exit = true;

    uint32_t frame_number = 0;
    for (;;) {
        if (g_exit) {
            if (!bot_server::holdExit(frame_number))
                break;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            SDL_PumpEvents();
            continue;
        }

		const auto perf_start = std::chrono::steady_clock::now();
		const double perf_cpu_start = perf_csv ? timing::thread_cpu_ms() : 0.0;
		uint32_t steps = run_opts.logic_steps;
		bot_server::poll(frame_number);
		if (bot_server::quitRequested())
			g_exit = true;
		if (bot_server::lockstep()) {
			steps = std::min(bot_server::stepBudget(), kMaxBotSteps);
			behind_us = 0; // real time does not pile up meanwhile
			last_time = std::chrono::steady_clock::now();
			if (!steps) {
				// waiting for the bot: no input handling or drawing either,
				// which would take a scripted click's release away from the
				// game logic (menus act on the release)
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
				SDL_PumpEvents();
				continue;
			}
		} else if (!fixed) {
			// wait for the next step, then count the steps that are due
			auto now = std::chrono::steady_clock::now();
			behind_us += (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - last_time).count();
			last_time = now;
			if (behind_us < step_us) {
				std::this_thread::sleep_for(std::chrono::microseconds(step_us - behind_us));
				now = std::chrono::steady_clock::now();
				behind_us += (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(now - last_time).count();
				last_time = now;
			}
			steps = (uint32_t)std::min<uint64_t>(std::max<uint64_t>(behind_us / step_us, 1), kMaxSteps);
			behind_us = behind_us > (uint64_t)steps * step_us ? behind_us - (uint64_t)steps * step_us : 0;
			if (behind_us > step_us)
				behind_us = 0; // too far behind: slow down
		}
		frameRate = 1e6f / (float)step_us;

		const uint32_t first_frame = frame_number;
		for (uint32_t step = 0; step < steps && !g_exit; ++step) {
			++frame_number;
			if (step > 0) {
				settle_input();
				if (fixed)
					platform_clock::advance_frame();
			}

			for (const input_script::Event& e : script_player.take(frame_number, script_event_ready))
				apply_script_event(e);

			if(gos_RenderGetEnableDebugDrawCalls()) {
				gos_RenderUpdateDebugInput();
			} else {
				Environment.DoGameLogic();
			}
			bot_server::stepRan(frame_number);
			g_exit |= gosExitGameOS();
		}

        process_events();

		gos_RendererHandleEvents();

        graphics::make_current_context(ctx);
        const uint32_t capture = run_opts.capture_in(first_frame, frame_number);
        if (run_opts.draw_captures_only)
            gos_render::device()->setSkipDraws(!capture);
        gos_ScriptNewFrame();
        draw_screen();
        if (capture)
            capture_frame(win, run_opts, capture);
        graphics::swap_window(win);

        if (perf_csv) {
            const gos_render::Device::Stats st = gos_render::device()->stats();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - perf_start).count();
            fprintf(perf_csv, "%u,%.3f,%u,%u,%u,%.3f\n", frame_number, ms, st.draw_calls,
                    st.pipeline_changes, st.pipeline_cache_size, timing::thread_cpu_ms() - perf_cpu_start);
        }

        g_exit |= gosExitGameOS();
        // a script held by its waits gets those frames back, up to as many
        // again as -exit-after (a wait that is never met still ends the run)
        if (run_opts.exit_after_frame
            && frame_number >= run_opts.exit_after_frame + std::min(script_player.delay(), run_opts.exit_after_frame)) {
            if (const input_script::Event* held = script_player.held())
                fprintf(stderr, "input script: still held at frame %u by '%s %s' when the run ended\n", held->frame,
                        held->type == input_script::Type::Wait ? "wait" : "button",
                        held->type == input_script::Type::Wait ? held->key.c_str() : std::to_string(held->button).c_str());
            g_exit = true;
        }

        if (fixed && steps) { // the clock stands still while a bot holds the logic
            platform_clock::advance_frame();
            if (run_opts.frame_pace_us)
                std::this_thread::sleep_until(perf_start + std::chrono::microseconds(run_opts.frame_pace_us * steps));
        }
    }
    
    bot_server::stop();
    if (perf_csv)
        fclose(perf_csv);

    Environment.TerminateGameEngine();

    gos_DestroyRenderer();

    graphics::destroy_render_context(ctx);
    graphics::destroy_window(win);

    gos_DestroyAudio();
    gos_ModsShutdown();

    // Relaunch after an update or a confirmed language change.
    gos_update::launchPendingRestart();

    return 0;
}
#endif // DISABLE_GAMEOS_MAIN
