# Automated tests

[中文版](testing.zh-TW.md) ｜ [Development guide](../DEVELOPMENT.md)

## Automated tests

### Unit and tool tests (CTest)

```bash
ctest --test-dir build --output-on-failure
```

| Test | What it covers |
|---|---|
| `unit_platform` | Cross-platform string functions (`S_strcmp` etc.) and Win32 replacements (`MessageBox` auto-answer) |
| `unit_kv_registry` | Windows registry emulation (read / write, format, edge cases) |
| `unit_image_tga` | TGA decoding: uncompressed and RLE, 24/32/16 bit, corrupt data |
| `unit_pqueue` | Pathfinding priority queue, including randomized tests against a reference model |
| `unit_run_options` | Deterministic-mode options, PNG screenshot encoding, fixed-step clock, input script parsing, gamepad dead zone, cursor speed and layout |
| `unit_sound` | Audio API (SDL3_mixer): play once / loop / pause / stop, linear volume, panning, freeing resources; 3D audio distance attenuation, listener-relative panning, Doppler, moving listener; output limiter (quiet sounds unchanged, loud sounds not clipped and recover, several loud sounds at once not clipped); needs no sound card |
| `unit_heap` | GameOS memory heaps: `gos_Malloc` / `new` are tracked per current heap, `gos_DestroyMemoryHeap(heap, false)` frees what is left, `(heap, true)` only reports leaks and the blocks stay usable |
| `unit_render_state` | Pipeline descriptions derived from GameOS render state, 32-bit pipeline keys (reversible, unique), pipeline cache |
| `unit_net` | LAN transport, see [How LAN multiplayer works](multiplayer.md#how-lan-multiplayer-works) |
| `unit_update` | Update check, see [Update check](updates-saves.md#update-check) |
| `unit_savelayout` | Sizes of the structures the quick save stores, see [Save game compatibility](updates-saves.md#save-game-compatibility) |
| `unit_netlayout` | Sizes of the LAN messages and wire structures match the protocol stamp |
| `unit_foggrid` | Fog of war grid (M4 G9): sensor discs, row packing for `MCMSG_FOG`, explored permille |
| `unit_versus` | Versus capture rules (M7): capture, contest, drain, victory bars and the winner, `[Capture]` of `data/coop/pvp.fit` |
| `translations` | Every language pack `localization/<code>/`: `language.ini` names the folder's code; in `strings.txt` every name exists and has English text, no duplicates, same printf placeholders, and a text that names a file (a font such as `AgencyFB11.d3f`) stays an ASCII file name (`scripts/check_translations.py`) |
| `render_isolation` | Checks that OpenGL appears only in `GameOS/gameos/render/gl/` |
| `shader_validation` | Compiles and links every shader variant offline with glslangValidator (same `#version 420`, `ALPHA_TEST` define and `#include` expansion as at run time), no GPU needed; skipped without `glslang-tools` |
| `shader_spirv` | Every variant compiles to Vulkan SPIR-V and passes `spirv-val`, the two stages' interfaces link, conversion to MSL / HLSL works, and the `PerDraw` uniform block offsets match the C++ struct; `-DMC2_SHADER_REQUIRE=msl,hlsl` makes the converters mandatory (CI uses it) |
| `unit_mods` / `tool_mc2mod` | Mod system and tool (see [doc/modding.md](../modding.md)) |
| `unit_stuff` | Runs the self-tests built into the original Stuff library that were never called (math, containers, `MString`, `NotationFile`, `FileStream`), matrix inverse checks, and the GameOS file calls behind them (`gos_FindFiles`, `gos_GetFile`, ...) in a temp folder |
| `tool_fastfile` / `tool_pak` / `tool_rsp` | Pack → unpack round trips for the data tools |
| `tool_text_tool` | Bakes a font without a display |

The tests use `tests/framework/mc2test.h`, a small framework with no external dependencies. To add a test:

```cpp
#include "mc2test.h"

TEST(my_feature_works)
{
    CHECK(1 + 1 == 2);
    CHECK_EQ(answer(), 42);
}
```

then register it in `tests/CMakeLists.txt` with `mc2_add_unit_test(...)`.

### All end-to-end tests at once

```bash
scripts/run_e2e.py game --srcdata mc2srcdata --out e2e      # everything, in parallel
scripts/run_e2e.py game --only 'net-*,flows-gl'              # shell patterns
scripts/run_e2e.py game --list --shard 1/3                   # what CI's first shard runs
```

`scripts/run_e2e.py` finds the suites by itself: the smoke run, the screenshot comparison and the UI flows for each renderer of `--renderers` (default `gl,gpu`), and every LAN scenario in `run_net_test.SCENARIOS`. A new flow or scenario therefore runs locally and in CI without editing a list (`classic_ammo` once existed without ever running in CI). The jobs share the CPUs (`--jobs`, default all; a LAN scenario counts as two). Each LAN scenario uses its own UDP port (`MC2_NET_TEST_PORT`), so scenarios can run side by side. `net-genmap` and `net-stress` need generated maps: with `--srcdata` they are written on one CPU in the background while the other jobs run, and only those two wait; without the maps the two are reported as skipped and the run fails. `--shard I/N` splits the jobs by their usual CI run time (`TYPICAL`). Every job leaves `<out>/<job>.log` and `<out>/<job>/`; a failed job's last 40 log lines are printed.

Speed: the screenshot, flow and LAN scripts pass `-draw-captures-only`. The game still runs all of its drawing code every frame, but the renderer only draws (and presents) the captured frames. On Mesa software rendering, drawing was about 80% of a frame. Captures are byte-identical with and without the option (all 20 golden images). `--draw-every-frame` turns it off. The LAN scripts also pass `-frame-pace 3`: host and client follow input scripts by frame number, and without a floor on the frame time a busy machine lets one game run far ahead of the other. In the two-player scenarios the host starts as soon as the client is ready (`[net] commander 1 ready`, in logistics and co-op after the client's whole ready / not ready sequence), the client leaves a set number of frames after its mission started (`MISSION_PLAY_FRAMES`) or once the last thing it checks happened, and the host quits once the client has said goodbye; the frame counts are only limits. The script's waits follow the log in order: wait k is met by the first line with its text after the line that met wait k-1, also when that line came before the script got there (lines the input script prints itself do not count). `run_e2e.py` sets `LP_NUM_THREADS=1`, so Mesa does not start a render thread per CPU in every game. On a 4-CPU machine the whole set takes about 8 minutes.

Translations: half of every run plays translated. The gpu smoke run and the gpu flows use a language pack (gl stays English, so each flow runs once in English and once translated), and every LAN scenario has its client translated (the host where there is no client), which also tests mixed-language rooms. These jobs take the language packs in the game directory in turn, so more languages add no jobs; no language is named in the scripts (see [doc/localization.zh-TW.md](../localization.zh-TW.md) for language packs). Those games also set `MC2_L10N_MARK=1`: every text that is not translated yet comes back as `「...」`, so it is not ASCII either (numbers and texts that name a file stay as they are). Game data is named in ASCII and relative to the game directory, and every game file lookup passes `gos_ModResolvePath`, which logs `[l10n] non-ASCII game file path: ...` for a relative path with a non-ASCII byte. Every suite fails on that line, on `[pilot] no picture` and on `[l10n] text overflow: ...` (`scripts/log_checks.py`): in these games the game reports translated text that does not fit the region it is drawn in, a word wider than the region or more lines than it holds (English and untranslated text keep the original layout and are not checked). Only the screens the tests reach are checked. So any shown text used as a file name fails a test as soon as the code runs, translated or not; this is how the zh-TW pilot pictures were once looked up by the Chinese name and the game quit. A language pack of the source tree that is missing from the game directory is reported as skipped and fails the run:

```bash
python3 scripts/build_language_pack.py game --all   # every pack; fonts named in each language.ini
```

### End-to-end smoke test (runs the game)

Plays a mission under an Xvfb virtual display with Mesa software OpenGL; no GPU needed:

```bash
sudo apt-get install xvfb x11-utils imagemagick libgl1-mesa-dri
```

```bash
scripts/smoke_test.sh game mc2_01 60
```

The last argument is how many seconds of mission the game must play, counted from the mission's first frame (`MC2_PROFILE_SIM=1` prints a `[sim]` line each second); loading may take up to `MC2_SMOKE_LOAD_SECONDS` (default 90). `run_e2e.py` plays 10 seconds (`--smoke-seconds`).
The test uses a fresh user data folder (`MC2_USER_DIR`), so it also checks the first start: the game must go straight into the mission and write `options.cfg` to the user folder.
It fails if the game exits early (crash), does not get to play the seconds asked for, shows a message box, reports an OpenGL error, ignores SIGTERM, writes no settings file, or the screen is black.
The screenshot is saved as `game/smoke.png`. Extra game options go in `MC2_SMOKE_ARGS`, e.g. for the SDL3 GPU backend:

```bash
MC2_SMOKE_ARGS="-renderer gpu" scripts/smoke_test.sh game mc2_01 60
```

Without a GPU, the SDL3 GPU backend uses Mesa's software Vulkan (lavapipe): `sudo apt-get install mesa-vulkan-drivers vulkan-validationlayers`.

### Environment variables

Every `MC2_*` variable the game reads is listed, with its purpose, in `GameOS/include/gos_env.h` (`GOS_ENV_LIST`) and read through `gos_Env(GosEnv::NAME)`. ctest `env_vars` (`scripts/check_env_vars.py`) fails on a direct `getenv("MC2_...")` in game code and on a variable a script, workflow or document sets that is not listed. Most are test or debugging hooks; `MC2_GAME_MODE` changes the rules of a room (tests only).

### Screenshot comparison tests (deterministic mode)

Besides the comparison, `PIXEL_CHECKS` in `scripts/run_screenshot_tests.py` checks single pixels of colours the project draws itself (ARGB through the untextured `gos_vertex` path): a red/blue swap fails even under `--update`.

A few GameOS-level command-line options make every run produce pixel-identical frames:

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
| `-genmap <seed> <level> <assault|defense> <dir>` | Write the generated map `gen1_...` (M4, `code/gen/mapgen.*`) and a 512-pixel top-down preview `<name>.preview.tga` into `<dir>`, print a summary and exit. The game also makes these maps by itself the first time any of its files is read (`<user>/generated/`) |
| (e2e `gen-bot-escort`, `gen-bot-salvage`, `gen-bot-recon`) | M5 missions on generated maps (escort as two players). The bot keeps ahead of the allied convoy and fights what comes near it, and works a flag-only primary through the nearest open optional marker (wrecks, survey points), then sweeps a 4x4 grid (recon). The host log must have the mission's flag (`[coop] flag convoy_done`, `salvage_done`, `scout_done`) besides the usual success line |
| (e2e `rogue-assault`, `rogue-defense`) | M6 roguelike runs (`run_coop_bot_test.py --rogue assault|defense --levels N [--start-level L]`): one game per level with `MC2_GAME_MODE=rogue_*`, `MC2_RUN_SEED` and `MC2_RUN_PICK=0`, the host's user folder carried to the next level. The room takes its map from the run. The host must log each level won, every player's C-Bills brought into the next level (`[run] <name> brings <n> C-Bills`), and from a saved level 3 the curse picked and the multipliers given (`[run] curses on`); the host must log each player's synergy (`[run] synergy of commander 0:`) and, with `MC2_RUN_MOD=1` on every player, each player's mod unlock (first level), fit and the unit given it (`[run] mod <id> on <variant> of <player>`); two-player state compares count a difference only when it shows at two compares in a row; a client must log the host's run. `--seed <hex>` sets the run seed and `--summary <file>` appends one JSON line per level (seed, result, C-Bills, wall seconds, map). `scripts/rogue_sim.py <game> --mode assault|defense --runs N --out DIR` plays N seeds of 10 levels with it and writes `levels.jsonl`, `summary.txt` (win rate, time and C-Bills per level; levels won per run) and each run's bot output `<seed>.txt`: a balance guide (doc/roadmap/m6.md R9), not a CI test |
| (e2e `selfplay`) | M8 A7 (`scripts/run_selfplay_test.py [--mission mc2_01] [--seconds 300]`): `mc2gym.Mc2Env` starts mc2_01 with `-headless` and no `DISPLAY`, and `mc2gym.selfplay.play_match` drives team 0 and team 1 with a `ScriptedPolicy` each (each sees only its own side). Fighting must happen, the logs must be clean, and a second game with the same seed must give the same state hash after every step and the same totals |
| (e2e `versus-bot`) | M7 versus (`scripts/run_versus_bot_test.py [--mode capture|annihilate|both]`): a versus room (`MC2_GAME_MODE=versus`) on `gen1_v00000001_03` and `gen1_w00000001_03`, host with four Catapults, client with one that stays at its base. Capture: the host's bot takes the neutral points (read from `[versus] point ... at` lines) and its victory bar must fill (`[versus] result: winner 0`); annihilate: the host's bot plays its objective (destroy the other headquarters). Both machines must log the same map GUID, the same points taken by the same sides in order and the same bars when one fills; the state compare every game minute skips objectives and fog when the two players are on different teams |
| (e2e `versus-solo`) | M7 versus alone (`run_versus_bot_test.py --solo`): the host starts both maps alone; the map's AI lance (`[PartN] l VersusRival`, brain `VersusRival`) must load for side 1 (`[versus] AI lance plays side 1`) and the host's bot must still win; on the annihilation map the host must get resource points for killing neutral units (`[versus] bounty`) |
| (e2e `versus-hand`) | M7 hand-made versus maps (`run_versus_bot_test.py --hand`): the same two-player games on `pvp01` (capture, built on the original CapBase Classic) and `pvp02` (annihilation, on Northpoint Station), both built by `scripts/build_coop_maps.py` |
| (e2e `gen-bot`, `gen-bot-defense`) | `run_coop_bot_test.py --map gen1_...`: the scripted players clear a generated assault map (alone and as two players) and a defense map; the required primaries come from the observation (api 5 objectives carry `targets`, the watch ids of their units and buildings), assault maps must end with the extraction, and every machine must log the same `[gen] made ... guid`. Generated maps have fog of war (M4 G9): every machine must log `[fog] mission end: explored` above 0, host and client within 1.5%, and the 30 s explored lines must match (api 6 observations carry `explored` in thousandths). `--capture 9000,16000` saves those frames of each machine (frames skipped over by a multi-step lockstep batch are still taken) |
| (e2e `coop-bot`) | `scripts/run_coop_bot_test.py`: scripted players (`scripts/coop_bot.py`, one per game, on `-bot-port`) clear coop01 alone and as two players (host and client, each game stepped by its own thread because joining and the loading handshake wait inside one frame for the other machine). Checks the primary objectives finish in order and the host logs `[coop] result: success, objectives 5/5`; with two players the host's and client's observations are compared every game minute (objective states, destroyed buildings and units, own units within 400 of each other) |
| `-report` | Write a bug report zip (logs, settings, replays, system; `MC2_REPORT_DIR` instead of the desktop), print `Bug report: <path>` and exit (flow `bug_report`) |
| `-mods <dir>` / `-modpack <file>` | Enable mods / a modpack (see [doc/modding.md](../modding.md)) |
| `-windowed` | Ignore the game's fullscreen setting and always use a window (fullscreen depends on the window manager and would make screenshots environment-dependent) |
| `-shader-reload` | Development: recompile shaders in game when their source changes (checked every half second, off by default) |
| `-renderer gl\|gpu` | Render backend: `gpu` = SDL3 GPU (default; Vulkan on Linux), `gl` = OpenGL. The screenshot script always passes it explicitly. `MC2_GPU_DEBUG=1` enables the Vulkan validation layers; `SDL_GPU_DRIVER` picks a driver |
| `-no-batching` | Disable draw batching: every `gos_Draw*` call draws on its own (for performance comparison or debugging) |
| `-frame-pace <ms>` | Tests: with `-fixedstep`, each frame lasts at least this many milliseconds of real time, so two frame-scripted games (LAN tests) stay in step when the machine is busy |
| `-draw-captures-only` | Tests: run the game's drawing code every frame but draw only the frames of `-capture-frames` (uploads and state still happen, so captures do not change) |
| `-gpu-shapes` | Transform and light the solid parts of 3D models on the GPU through `gos_RenderShape` (lighting matches the CPU path); slower on software rendering, off by default |

The tests run in an 800×600 Xvfb screen with `-windowed`, each game run with its own fresh user folder seeded with the low quality preset (`minprefs.cfg`, which the golden images were made with), so the runs go side by side (`--jobs`, default all CPUs; `run_e2e.py` gives each screenshot job two) and none sees what another left behind. `tests/golden/manifest.txt` lists 20 golden images: 3 frames each from 4 missions, the main menu, campaign selection, the Solo Mission screen,
a paused mission, the main menu with the example mod / modpack, and the co-op room's tutorial question and first card. A row may start with `NAME=value` environment variables for its run; the tutorial rows host a room with `MC2_TEST_LAN_ADDRESS` fixing the address line. Run and compare:

```bash
sudo apt-get install python3-pil python3-numpy
```

```bash
scripts/run_screenshot_tests.py game shots
```

A pixel counts as "different" when any channel differs by more than 8/255; a test fails at 0.5% different pixels and writes a heat map to `shots/diff/`.
The golden images come from the OpenGL backend; the SDL3 GPU backend compares against the same set (`--renderer gpu`; `--gpu-validation` enables the Vulkan validation layers and fails on any validation message in the log).
Measured on lavapipe, the two backends differ by 0% on menus and UI and at most 0.25% on mission frames (rasterization differences at 3D model edges), so the threshold stays at 0.5%.
After an intentional visual change (e.g. a shader edit), regenerate the golden images with `--update` and commit them.
`scripts/compare_screenshots.py` compares two images or two folders on their own.

Each language pack has its own images of the screens with the most text: main menu, campaign selection, pilot review, mission selection, briefing, 'Mech bay, pilots, solo mission, the mission HUD, the pause menu and a tutorial card. The rows are in `tests/golden/l10n/manifest.txt` (no language named there) and the images in `tests/golden/l10n/<code>/`; `--language <code>` plays them with `MC2_LANGUAGE` (without marks, as players see them), and `run_e2e.py` adds a `shots-<code>` job for every pack in the game directory. A new pack makes its images with `--language <code> --update`. The images depend on the font the pack was built from (`[build] font` in `language.ini`; CI installs `fonts-noto-cjk`).

### UI flow tests (walk through every screen)

```bash
scripts/run_flow_tests.py game --renderer gl          # all flows
scripts/run_flow_tests.py game --only pause_menu      # only the named flow
```

Flows run in parallel (`--jobs`, default the number of CPUs). A flow that uses another flow's saves starts once that flow is done.

Scripted mouse and keyboard input plays through every screen for real. Each flow has a timeout (300 seconds by default); running past it counts as a hang. The log must not contain STOP, FATAL, ASSERT, MSGBOX, Segmentation or a translated file name (`scripts/log_checks.py`). `--language <code>` plays every flow in that language pack with untranslated text marked (`MC2_L10N_MARK`); the log must say `language: <code>`. A flow can add environment variables and expected log lines per language (`by_language`); `MC2_TEST_SHOW_TEXT=<part>[|<part>...]` makes the game log the first drawn text containing each part (`=<text>`: exactly that text) as `[text] shown: ...`, which is how the mod text flows see the button text in each language; `MC2_TEST_MOD_FILES=1` logs `[mods] file: <path> from <mod>` the first time each mod file is opened (the starter kit flows check that every example is used). The user folder path deliberately contains upper-case letters and spaces, like the default `~/.local/share/MechCommander2`. A screenshot is taken every 300 frames and of the last frame (`--capture-every N` changes the step) and kept with the log in `<out>/<flow>/` to show where a flow went wrong.

| Flow | Steps and checks |
|---|---|
| `options` | Main menu → Options, switch through the four tabs, Accept; the resolution must not change |
| `encyclopedia` | The encyclopedia's six categories → Close |
| `exit` | Exit → Yes; the game must quit before the timeout |
| `campaign` | New campaign → first mission (won instantly with the debug key Ctrl+Alt+Shift+W) → debriefing → mission selection → briefing → 'Mech bay → pilots → launch mission two; a campaign save must be left behind |
| `load_game` | Load Game must list the save from `campaign`; loading it enters the logistics screens |
| `solo_mission` | Solo Mission must list completed missions; selecting one enters the briefing, 'Mech bay and pilot screens |
| `salvage` | Load the `campaign` save, win mission 2 (the first with salvage): the salvage screen (take a 'mech), the debriefing, a pilot promotion and Pilot Review; `After_Mission_mc2_02.fit` must be written |
| `match_stats` | mc2_01: holding Tab shows the match stats panel and releasing it hides it (F12); Q switches the control panel tab |
| `debug_keys_off` | mc2_01: without `MC2_DEBUG_KEYS` (as players run the game) the in-mission save, load and win debug keys must do nothing |
| `quick_save` | With hotkeys: Quick Load before any save exists (the mouse must not stay locked), then Quick Save and Quick Load; the log must contain `Saved game` / `Loaded game` |
| `mech_designs` | Title menu → 'Mech Designs: modify the Atlas, save the design as "test", Back; `designs/test.var` must exist in the user folder |
| `mech_swap` | Title menu → 'Mech Designs → Atlas: drag the ER laser onto the LRM rack; the two must trade places (log `mech lab: swapped`) |
| `pause_menu` | Box-select units, then use the pause menu: Quick Save, Quick Load, Options → Accept, Exit → Yes |
| `old_campaign_save` | Load Game with the campaign save of every release in `tests/saves`; the log must show the format, 3 'mechs and 80000 C-Bills and nothing left out |
| `old_quick_save` | Quick Load of the 0.1.0 quick save; must print `Loaded game` |
| `foreign_quick_save` | Quick Load of a quick save with another build's stamp; must be refused with a message, no `Loaded game`, the mission goes on |
| `update_notice` | A newer release (9.9.9) on a local server (`MC2_UPDATE_URL`): the main menu shows the notice, clicking it opens the update dialog, Later closes it (log `[update] dialog 1 ...`) |
| `update_install` | The same notice in a tar.gz install layout (`usr/bin/mc2`, `usr/share/mechcommander2`): Download, the package is checked against `SHA256SUMS.txt`, Install replaces the files (the old ones kept as `.mc2old`) and would restart the game (`MC2_TEST_NO_RELAUNCH`) |
| `update_bad_package` | A package that does not match `SHA256SUMS.txt`: the failure dialog, no install, the files stay as they were |
| `mp_mode` | Host a room alone, open the room's game mode list and pick co-op (F13): the room loads the first co-op map, and LOAD MAP lists only co-op maps (one heading) |
| `mp_player_prefs` | Host a room alone and open Player Preferences: rename the player (the last digits typed on the keypad: none with Num Lock off, digits with it on), pick base and stripe colours and an insignia, Accept; `options.cfg` must hold the new name, colours and insignia |
| `mp_player_prefs_ime` | The player name typed with keys plus an input method (script `text`): Chinese is added, a commit that does not fit whole is refused, `options.cfg` holds the UTF-8 name |
| `mission_commands` | mc2_01: box-select, move, run, the three command tabs, guard, a minimap click, arrow-key scrolling and stop; the tracked units must move (`MC2_TRACK_UNITS`) |
| `rain_mission` | mc2_10 with non-weapon effects on (`"prefs"` overrides a line of the copied `minprefs.cfg`): the rain runs (log `[weather] active: rain level 3.0`), then Quick Save and Quick Load |
| `hotkeys` | mc2_01 with the lance selected: the F1 hotkey list, Tab, compass, objectives, camera keys, zoom, guard, power down and up, run, jump, info, nav marker, force groups, hold, force fire, attack ranges, fire from position, aimed shot, eject cursor; the tracked units must get the guard, power down, power up and attack point orders. Every flow fails on `input script: unknown key`, so a misspelt key cannot pass unnoticed |
| `group_speed` | mc2_01: the whole lance runs to one point; the Werewolf (runs faster) is capped at the Bushwackers' speed (`cap` in `[track]`) and moves as fast as they do |
| `group_speed_alone` | The same run with only the Werewolf selected: no cap, and it runs faster than in `group_speed` |
| `gamepad` | Gamepad only (input script `pad`, `padaxis`): from the main menu into the first campaign mission, select the lance (RB), move, guard (d-pad up), force fire (d-pad left), scroll and zoom, pause and resume (Back), the menu (Start) and abort; the tracked units must move and get the guard and attack point orders |
| `gamepad_options` | Options > Hotkeys: gamepad off and the cursor speed one step up, Accept; `options.cfg` must hold `UseGamepad = FALSE` and `GamepadCursorSpeed = 150` |
| `support_repair` | mc2_01: a lance mech is damaged with the debug key Alt+6 (the unit under the cursor), the support palette's repair truck flies in (log `[support] vehicle 182 called` / `arrived`) and, selected, gets the repair order on that mech (`TACTICAL_ORDER_REFIT` in `[track]`) |
| `support_recovery` | mc2_01: a lance mech is disabled with Alt+0, the recovery team's Karnov picks it up and a new pilot takes it over (log `[support] vehicle 147 called`, `[support] mech recovered`) |
| `airstrike` | mc2_01 support palette: an air strike and a sensor probe on terrain the lance cannot see yet (the air strike falls back to the small, scattered one); log `[artillery] ... called` and `[artillery] strike hit` |
| `memory_missions`, `memory_rooms` | Five campaign missions / six LAN rooms in a row, back to the main menu each time (`MC2_MEM_REPORT` prints the C allocator's live bytes there); after the first rounds the total must stay within 64 KB per round. GL renderer only: SDL's Vulkan backend grows its descriptor pools for a while |

`load_game` and `solo_mission` use the save left by `campaign`, so run them together with it or after it.

Bugs these flows caught (all fixed):

- The options screen's text wrapping looped forever on a long graphics card name.
- Accept on the options screen changed the resolution: SDL3 reports 24-bit color, the settings file stores 32, and with no match the list picked the first entry.
- The whole user folder path was lower-cased, so every save failed on Linux.
- The mouse was not restored after a failed load.
- Pause menu buttons ignored clicks: the "was that a drag" check used the previous click's state, which was never initialized. The first click after a box selection was always swallowed.
- Accept in the pause menu's Options crashed in a mission started with `-mission`.

### Continuous integration

`.github/workflows/ci.yml` runs on every push / PR, except pushes that only change documentation (`*.md`, `doc/`; use "Run workflow" to force a run):

1. Builds RelWithDebInfo and Debug and runs every CTest test (Linux, with a ccache compiler cache; RelWithDebInfo uploads its binaries before the unit tests so the e2e shards start sooner), and builds and runs the unit tests on Windows (MSVC with Ninja, an sccache compiler cache and cached vcpkg packages) and macOS (Apple Silicon, in the separate workflow "CI macOS" so a macOS runner that never comes does not fail CI);
2. `e2e`, in three shards on three machines: restores the game data cached per upstream commit (fetched from LFS only on a miss), builds the data and the zh-TW patch, then runs `scripts/run_e2e.py --shard N/3` (smoke runs, screenshots, flows, every LAN scenario) and uploads captures, heat maps and logs.

The macOS job also checks the contents of `mc2.app` and runs `mc2 -version`; wrong output or a crash fails the step.

Every job has `timeout-minutes`, so a hung game cannot hold CI forever.

`.github/workflows/release.yml` builds and tests the packages for all three platforms, see [Packages and releases](releases.md#packages-and-releases).

---

### Memory and undefined behaviour checks

```bash
cmake -S . -B build-asan -DMC2_ENABLE_ASAN=ON -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=undefined -fno-sanitize=vptr -fno-sanitize-recover=undefined" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=undefined"
```

```bash
cmake --build build-asan -j
```

- Run with `ASAN_OPTIONS=detect_leaks=0`. The original code has static memory pools that are never freed, so `unit_stuff` leak reports are noise.
- The LAN tests need a slower frame pace there: `run_e2e.py <game> --only 'net-*' --frame-pace 15` (or `run_net_test.py --frame-pace 15`). Both games follow frame-numbered scripts and keep in step by giving every frame at least that many milliseconds; at the default 3 ms the slower sanitizer game falls hundreds of frames behind and its clicks land after the battle. Keep the default `--jobs` (one per CPU): with twice as many sanitizer games as CPUs even 15 ms is not enough. Every test also fails on a sanitizer report in the log (`scripts/log_checks.py`).
- The Debug build also checks asserts; it stops at PAUSE unless `MC2_NO_DIALOGS` is set. `-fno-sanitize-recover` makes the first undefined behaviour end the game with exit status 1, so a test fails on it.
- Alignment is checked too: `MCMSG_*` messages are packed, so copy their struct members (`MC2Player`, `MissionSettings`, `CompressedMech`) with `memcpy`.
- If a game exits with status 1 and no report in its log, run it under `gdb -batch -ex 'catch syscall exit_group' -ex run -ex bt` (a wrapper script named `mc2` in the game directory works for the test runners).
- Missions, all flow tests and every LAN scenario have been run this way and come out clean (2026-12). The fixes are listed by `git log -i --grep='asan\|ubsan'`.
- ASan's allocator needs the sized delete and nothrow new overloads that the game provides.
- Leaks that grow while playing: the exit report alone does not tell them from the singletons the game never frees. Run the same UI loop 1 and 3 times in one process (`detect_leaks=1`) and compare the reports by allocation stack; a stack that grows with the loop count is a real leak. Blocks still linked into a `gos_Malloc` heap count as reachable, so also compare the live heap at the same point of each loop (`__sanitizer_print_memory_profile`, or `mallinfo2()` in a normal build). Repeated missions and repeated LAN rooms were checked this way (2026-12): the heap stays flat. The flows `memory_missions` and `memory_rooms` keep checking it.
