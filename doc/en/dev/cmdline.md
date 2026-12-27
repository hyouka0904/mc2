# Command-line options

[中文版](../../zh-TW/dev/cmdline.md) ｜ [Development guide](../DEVELOPMENT.md)

Options of the game program (`mc2`) for development and tests. Most of them make a run repeatable pixel for pixel. Every `MC2_*` environment variable is listed in `GameOS/include/gos_env.h` instead (see [Automated tests](testing.md#environment-variables)).

| Option | Effect |
|---|---|
| `-fixedstep <ms>` | Deterministic mode: the clock advances exactly `<ms>` per logic step (without it the game logic runs in real-time steps of 1/60 s), `frameRate` is fixed at `1000/<ms>`, and the main loop does not sleep |
| `-headless` | No window and no sound (M8 A1): SDL's offscreen video driver (EGL) when there is no display, otherwise a hidden window; the dummy audio driver; OpenGL; implies `-draw-captures-only`, `-windowed` and `-noupdatecheck`. Captures still work. `mc2gym` starts the game with it |
| `-bot-port <port>` | Bot interface (M8 A3, `proto/mc2api.proto`): one client on TCP 127.0.0.1:`<port>`; the game logic waits for Step requests from its first step. Client: the Python package `python/mc2gym` (`scripts/mc2bot.py` is a shim for the scripts). `scripts/run_bot_test.py` (e2e job `bot`) steps mc2_01 1500 steps in two slicings (one of them observing every 5 steps) and requires identical unit tracks; it also checks what an observation holds and gives the same orders in both runs (move, stop, attack a building, bad orders that must fail) |
| `-record <file>`, `-replay <file>`, `-replay-check` | Replays (M8 A2, `code/replay.*`): `-mission <name> -record <file>` writes the player's (or a bot's) orders, queued way points, pause changes and a state hash every 60 steps; `-replay <file>` plays the mission again with them (clicks do not reach the units); `-replay-check` quits at the recorded end with status 0 when every hash matched, 3 when not. Bots get the same hash in every StepDone (`state_hash`, api 4). `scripts/run_replay_test.py` (e2e job `replay`) records a bot game, a clicked game and a real-time game, replays them, and requires a tampered file to report where it diverged |
| `-logic-steps <n>` | With `-fixedstep`: run `<n>` game logic steps per drawn frame (1..8), as a slow machine catches up in real time. Frame numbers (scripts, captures, `-exit-after`) count logic steps. `scripts/run_logic_steps_test.py` (e2e job `logic-steps`) plays the flow `mission_commands` with 1, 2 and 3 steps and requires identical unit tracks: drawing must not change the simulation |
| `-seed <n>` | Fixed random seed, replacing every time-based seed (`gos_srand`, `srand(time)`, ABL `seedRandom(-1)`) |
| `-capture-frames a,b,c` | Read back the back buffer at those frames (counting from 1) and save PNGs |
| `-capture-dir <dir>` | Screenshot output folder |
| `-exit-after <n>` | Exit after frame `<n>` (default: the last capture frame) |
| `-input-script <file>` | Replay mouse / keyboard events from a script and ignore real input meanwhile (format in `GameOS/gameos/utils/input_script.h`). `wait <text>` holds the script until the game prints a line with that text; `button <id>` holds it until a button with that GUI id is shown and enabled, then clicks its middle; `button? <id>` does the same but gives up after 60 frames when the button never shows (logs `[input] no button <id>: skipped` and drops that click), for a button that may be missing (a fourth 'Mech that does not fit the tonnage); `quit` ends the run (after a `wait`, so a run takes no longer than it must); `buttons` prints the shown buttons' ids. A hold moves every later event and `-exit-after` back by the frames it held (captures stay at their frame numbers). Each scripted click logs the button it hit, `[input] click 0 at x,y on button <id>` (`(id shared)` when another shown button has that id), so a coordinate in a test script can be turned into a button id. The test scripts click buttons by id and keep coordinates only for list rows, terrain and buttons whose id is shared. |
| `-perf-csv <file>` | One line per frame: frame number, wall time (ms), draw calls, pipeline state changes, distinct pipelines seen, main thread CPU time (ms) |
| `-datapath <dir>` | Game directory (the one containing `data/`) |
| `-version` | Print the version and exit |
| `-genmap <seed> <level 1–99> <assault|defense|escort|salvage|recon|capture|annihilate> <dir>` | Write the generated map `gen1_...` (M4, `code/gen/mapgen.*`, see [New LAN modes](modes.md#generated-maps)) and a 512-pixel top-down preview `<name>.preview.tga` into `<dir>`, print a summary and exit. The game also makes these maps by itself the first time any of its files is read (`<user>/generated/`) |
| `-report` | Write a bug report zip (logs, settings, replays, system; `MC2_REPORT_DIR` instead of the desktop), print `Bug report: <path>` and exit (flow `bug_report`) |
| `-mods <dir>` / `-modpack <file>` | Enable mods / a modpack (see [doc/en/modding.md](../modding.md)) |
| `-windowed` | Ignore the game's fullscreen setting and always use a window (fullscreen depends on the window manager and would make screenshots environment-dependent) |
| `-shader-reload` | Development: recompile shaders in game when their source changes (checked every half second, off by default) |
| `-renderer gl\|gpu` | Render backend: `gpu` = SDL3 GPU (default; Vulkan on Linux), `gl` = OpenGL. The screenshot script always passes it explicitly. `MC2_GPU_DEBUG=1` enables the Vulkan validation layers; `SDL_GPU_DRIVER` picks a driver |
| `-no-batching` | Disable draw batching: every `gos_Draw*` call draws on its own (for performance comparison or debugging) |
| `-frame-pace <ms>` | Tests: with `-fixedstep`, each frame lasts at least this many milliseconds of real time, so two frame-scripted games (LAN tests) stay in step when the machine is busy |
| `-draw-captures-only` | Tests: run the game's drawing code every frame but draw only the frames of `-capture-frames` (uploads and state still happen, so captures do not change) |
| `-gpu-shapes` | Transform and light the solid parts of 3D models on the GPU through `gos_RenderShape` (lighting matches the CPU path); slower on software rendering, off by default |
