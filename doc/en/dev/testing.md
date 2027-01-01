# Automated tests

[中文版](../../zh-TW/dev/testing.md) ｜ [Development guide](../DEVELOPMENT.md)

Other test pages:

- [Tests that run the game](testing-game.md): smoke test, screenshot comparison, UI flows.
- [Bots, replays and machine learning](bot.md): bot protocol, `mc2gym`, replays and the bot-driven e2e suites.
- [LAN multiplayer](multiplayer.md#tests): the LAN scenarios.
- [Command-line options](cmdline.md).
- Looking at one feature in the running game: `.claude/skills/verify-mc2/` (written for coding agents, works by hand too): `drive.py flow <flow>` or `run <recipe>` plays it off screen and leaves screenshots, log and saves in `build/verify/<name>/`.

## Automated tests

### Unit and tool tests (CTest)

```bash
ctest --test-dir build --output-on-failure -j 4
```

| Test | What it covers |
|---|---|
| `unit_platform` | Cross-platform string functions (`S_strcmp` etc.) and Win32 replacements (`MessageBox` auto-answer) |
| `unit_kv_registry` | Windows registry emulation (read / write, format, edge cases) |
| `unit_image_tga` | TGA decoding: uncompressed and RLE, 24/32/16 bit, corrupt data |
| `unit_pqueue` | Pathfinding priority queue, including randomized tests against a reference model |
| `unit_nineslice` | How an interface picture is cut in nine: corners keep their size, high resolution, boxes smaller than the corners |
| `unit_run_options` | Deterministic-mode options, PNG screenshot encoding, fixed-step clock, input script parsing, gamepad dead zone, cursor speed and layout |
| `unit_sound` | Audio API (SDL3_mixer): play once / loop / pause / stop, linear volume, panning, freeing resources; 3D audio distance attenuation, listener-relative panning, Doppler, moving listener; output limiter (quiet sounds unchanged, loud sounds not clipped and recover, several loud sounds at once not clipped); needs no sound card |
| `unit_heap` | GameOS memory heaps: `gos_Malloc` / `new` are tracked per current heap, `gos_DestroyMemoryHeap(heap, false)` frees what is left, `(heap, true)` only reports leaks and the blocks stay usable |
| `unit_render_state` | Pipeline descriptions derived from GameOS render state, 32-bit pipeline keys (reversible, unique), pipeline cache |
| `unit_net` | LAN transport, see [How LAN multiplayer works](multiplayer.md#how-lan-multiplayer-works) |
| `unit_update` | Update check, see [Update check](updates-saves.md#update-check) |
| `unit_savelayout` | Sizes of the structures the quick save stores, see [Save game compatibility](updates-saves.md#save-game-compatibility) |
| `unit_netlayout` | Sizes of the LAN messages and wire structures match the protocol stamp |
| `unit_netmessages` | Which LAN messages a machine takes: direction, smallest size, and what a rejoining player drops until the world is there |
| `unit_roomrules` | The LAN room's rules: limits of the host's numbers, when a prepared drop counts, when the game may start |
| `unit_supportflight` | When a support transport drops, recovers a 'Mech and leaves |
| `unit_prefs` | `options.cfg`: a round trip of every setting and name list, defaults for missing or out-of-range values, the first versions' single name |
| `unit_foggrid` | Fog of war grid (M4 G9): sensor discs, row packing for `MCMSG_FOG`, explored permille |
| `unit_versus` | Versus capture rules (M7): capture, contest, drain, victory bars and the winner, `[Capture]` of `data/coop/pvp.fit` |
| `translations` | Every language pack `localization/<code>/`: `language.ini` names the folder's code; in `strings.txt` every name exists and has English text, no duplicates, same printf placeholders, and a text that names a file (a font such as `AgencyFB11.d3f`) stays an ASCII file name (`scripts/check_translations.py`) |
| `render_isolation` | Checks that OpenGL appears only in `GameOS/gameos/render/gl/` |
| `shader_validation` | Compiles and links every shader variant offline with glslangValidator (same `#version 420`, `ALPHA_TEST` define and `#include` expansion as at run time), no GPU needed; skipped without `glslang-tools` |
| `shader_spirv` | Every variant compiles to Vulkan SPIR-V and passes `spirv-val`, the two stages' interfaces link, conversion to MSL / HLSL works, and the `PerDraw` uniform block offsets match the C++ struct; `-DMC2_SHADER_REQUIRE=msl,hlsl` makes the converters mandatory (CI uses it) |
| `unit_mods` / `tool_mc2mod` | Mod system and tool (see [doc/en/modding.md](../modding.md)) |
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
scripts/run_e2e.py game --only 'net-*,flows-gl-*'              # shell patterns
scripts/run_e2e.py game --list --shard 1/3                   # what CI's first shard runs
```

`scripts/run_e2e.py` finds the suites by itself: the smoke run, the screenshot comparison and the UI flows for each renderer of `--renderers` (default `gl,gpu`), and every LAN scenario in `run_net_test.SCENARIOS`. A new flow or scenario therefore runs locally and in CI without editing a list (`classic_ammo` once existed without ever running in CI). The jobs share the CPUs (`--jobs`, default all; a LAN scenario counts as two). Each LAN scenario uses its own UDP port (`MC2_NET_TEST_PORT`), so scenarios can run side by side. `net-genmap` and `net-stress` need generated maps: with `--srcdata` they are written on one CPU in the background while the other jobs run, and only those two wait; without the maps the two are reported as skipped and the run fails. The flows of a renderer are three jobs (`flows-gl-1` ... `flows-gl-3`; `run_flow_tests.py --part I/N`, flows that go on from one another stay together). `--shard I/N` splits the jobs by their usual CI run time times their CPUs (`TYPICAL`). Every job leaves `<out>/<job>.log` and `<out>/<job>/`; a failed job's last 40 log lines are printed.

Every suite starts the game through `scripts/game_run.py`: the private display (`start_xvfb`), a fresh user folder with the low settings (`prepare_user_dir`), the environment and a free port (`game_env`, `free_port`), and the game run to its end (`play`) or beside the test (`running`, `connect_bot`). What no log may hold is one list for all of them, `log_problems` in `scripts/log_checks.py`. A new suite uses both instead of its own copy.

Speed: the screenshot, flow and LAN scripts pass `-draw-captures-only`. The game still runs all of its drawing code every frame, but the renderer only draws (and presents) the captured frames. On Mesa software rendering, drawing was about 80% of a frame. Captures are byte-identical with and without the option (all golden images). `--draw-every-frame` turns it off. The LAN scripts also pass `-frame-pace 3`: host and client follow input scripts by frame number, and without a floor on the frame time a busy machine lets one game run far ahead of the other. In the two-player scenarios the host starts as soon as the client is ready (`[net] commander 1 ready`, in logistics and co-op after the client's whole ready / not ready sequence), the client leaves a set number of frames after its mission started (`MISSION_PLAY_FRAMES`) or once the last thing it checks happened, and the host quits once the client has said goodbye; the frame counts are only limits. The script's waits follow the log in order: wait k is met by the first line with its text after the line that met wait k-1, also when that line came before the script got there (lines the input script prints itself do not count). `run_e2e.py` sets `LP_NUM_THREADS=1`, so Mesa does not start a render thread per CPU in every game. On a 4-CPU machine the whole set takes about 8 minutes.

Translations: half of every run plays translated. The gpu smoke run and the gpu flows use a language pack (gl stays English, so each flow runs once in English and once translated), and every LAN scenario has its client translated (the host where there is no client), which also tests mixed-language rooms. These jobs take the language packs in the game directory in turn, so more languages add no jobs; no language is named in the scripts (see [doc/en/localization.md](../localization.md) for language packs). Those games also set `MC2_L10N_MARK=1`: every text that is not translated yet comes back as `「...」`, so it is not ASCII either (numbers and texts that name a file stay as they are). Game data is named in ASCII and relative to the game directory, and every game file lookup passes `gos_ModResolvePath`, which logs `[l10n] non-ASCII game file path: ...` for a relative path with a non-ASCII byte. Every suite fails on that line, on `[pilot] no picture` and on `[l10n] text overflow: ...` (`scripts/log_checks.py`): in these games the game reports translated text that does not fit the region it is drawn in, a word wider than the region or more lines than it holds (English and untranslated text keep the original layout and are not checked). Only the screens the tests reach are checked. So any shown text used as a file name fails a test as soon as the code runs, translated or not; this is how the zh-TW pilot pictures were once looked up by the Chinese name and the game quit. A language pack of the source tree that is missing from the game directory is reported as skipped and fails the run:

```bash
python3 scripts/build_language_pack.py game --all   # every pack; fonts named in each language.ini
```

### Environment variables

Every `MC2_*` variable the game reads is listed, with its purpose, in `GameOS/include/gos_env.h` (`GOS_ENV_LIST`) and read through `gos_Env(GosEnv::NAME)`. ctest `env_vars` (`scripts/check_env_vars.py`) fails on a direct `getenv("MC2_...")` in game code and on a variable a script, workflow or document sets that is not listed. Most are test or debugging hooks; `MC2_GAME_MODE` changes the rules of a room (tests only).

Interface pictures: ctest `ui_skin_docs` (`scripts/check_ui_skin.py`) fails when the elements in `gui/uiskin_elements.h` and the tables of `doc/<lang>/modding.md` differ.

Mission script functions: ctest `script_functions` (`scripts/check_script_functions.py`) checks that every function `code/ablmc2.cpp` offers to scripts takes the parameters and gives the result it declares; a function that does not makes the script interpreter lose its place. The flow `script_functions` then calls them all in a running mission.

Test scripts take their ports below 32768. Above that Linux hands ports to outgoing connections, and a script that polls such a port before the game listens can connect to itself and keep the game from starting.

### Continuous integration

`.github/workflows/ci.yml` runs on every push / PR, except pushes that only change documentation (`*.md`, `doc/`; use "Run workflow" to force a run):

1. Builds RelWithDebInfo and Debug and runs every CTest test (Linux, with a ccache compiler cache; RelWithDebInfo uploads its binaries before the unit tests so the e2e shards start sooner), and builds and runs the unit tests on Windows (MSVC with Ninja, an sccache compiler cache and cached vcpkg packages) and macOS (Apple Silicon, in the separate workflow "CI macOS" so a macOS runner that never comes does not fail CI);
2. `e2e`, in three shards on three machines: restores the game data cached per upstream commit (fetched from LFS only on a miss), builds the data and the zh-TW patch, then runs `scripts/run_e2e.py --shard N/3` (smoke runs, screenshots, flows, every LAN scenario) and uploads the logs; captures and heat maps only when a test failed (2.8 GB a shard).

The macOS job also checks the contents of `mc2.app` and runs `mc2 -version`; wrong output or a crash fails the step.

Every job has `timeout-minutes`, so a hung game cannot hold CI forever.

`.github/workflows/release.yml` builds and tests the packages for all three platforms, see [Packages and releases](releases.md#packages-and-releases).

---

### Coverage: which functions no test runs

```bash
cmake -S . -B build-cov -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_FLAGS="-fprofile-instr-generate -fcoverage-mapping" -DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate
cmake --build build-cov -j   # then copy its mc2 and libmc2res into a copy of the game directory
LLVM_PROFILE_FILE=$PWD/prof/%p.profraw python3 scripts/run_e2e.py <game copy> --srcdata ../mc2srcdata
llvm-profdata merge -sparse -o all.profdata prof/*.profraw
llvm-cov report build-cov/mc2 -instr-profile all.profdata -show-functions code/warrior.cpp
```

Use `%p` (one file per process, about 1.5 GB in all). With `%m` the games share files, and the counts of killed LAN games were lost.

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
