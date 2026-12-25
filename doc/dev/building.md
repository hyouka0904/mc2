# Building and running

[中文版](building.zh-TW.md) ｜ [Development guide](../DEVELOPMENT.md)

## Building on Linux

Verified on **Ubuntu 24.04 (GCC 13, CMake 3.28)**.

### 1. Install dependencies

```bash
sudo apt-get install build-essential cmake git libglew-dev libgl-dev zlib1g-dev libfreetype-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libxfixes-dev libxkbcommon-dev libpulse-dev libasound2-dev
```

Ubuntu 24.04 has no SDL3 packages, so on the first configure CMake downloads and statically builds pinned versions of
SDL 3.4.8, SDL3_mixer 3.2.4 (only WAVE and other formats that need no external libraries) and SDL3_ttf 3.2.2 (with the system FreeType);
the resulting binary depends on no SDL shared library. The X11 / PulseAudio / ALSA development packages above let SDL3 build those backends.
If SDL3 is installed (e.g. in `/opt/sdl3`), pass `-DCMAKE_PREFIX_PATH=/opt/sdl3` to use it.

### 2. Build

```bash
cmake -S . -B build
```

```bash
cmake --build build -j"$(nproc)"
```

Without `CMAKE_BUILD_TYPE` the default is `RelWithDebInfo` (optimized, with debug info).
Other options:

| Option | Description |
|---|---|
| `-DCMAKE_BUILD_TYPE=Debug` | Debug build with `gosASSERT` and other assertions |
| `-DMC2_BUILD_TESTS=OFF` | Do not build the tests |
| `-DMC2_ENABLE_ASAN=ON` | Build with AddressSanitizer |
| `-DMC2_SDL3_SOURCE=AUTO\|SYSTEM\|FETCH` | Where SDL3 comes from: `AUTO` (default: installed if present, otherwise downloaded), `SYSTEM` (installed only), `FETCH` (always downloaded) |
| `-DMC2_BUILD_MODSTUDIO=OFF` | Do not build the mod studio (skips downloading Dear ImGui, glslang and SPIRV-Cross; `cmake/MC2ModStudioDeps.cmake` pins their versions) |
| `-DMC2_MODSTUDIO_SHADERS=OFF` | Build the studio without its shader compiler (no glslang / SPIRV-Cross) |

### 3. Outputs

| File | Purpose |
|---|---|
| `build/mc2` | Game executable |
| `build/out/res/libmc2res_64.so` | String resources (rename to `libmc2res.so` in the game directory) |
| `build/out/data_tools/{aseconv,makefst,makersp,pak}` | Data build tools |
| `build/out/text_tool/text_tool` | Font baking tool |
| `build/out/tools/mc2mod/mc2mod` | Mod command line tool: manifests, checks, format conversion, packaging |
| `build/out/tools/mc2modstudio/mc2modstudio` | Mod Studio, the visual mod tool (`doc/modding.md`) |

## Building the game data and running

### 1. Get the game data

```bash
git clone https://github.com/alariq/mc2srcdata.git
```

The cutscenes are stored with Git LFS. With `git-lfs` installed, run after cloning:

```bash
git -C mc2srcdata lfs pull
```

You also need `ffmpeg`: the data build converts the movies to MPEG-1 (`.mpg`), which the game decodes with the bundled [pl_mpeg](../../thirdparty/pl_mpeg/pl_mpeg.h) (MIT).

```bash
sudo apt-get install ffmpeg
```

### 2. Build the data and assemble the game directory

```bash
scripts/prepare_game_dir.sh build mc2srcdata game
```

The script copies the data tools into `mc2srcdata/build_scripts`, runs the data build (about 15 seconds),
then assembles the data, the executable, `libmc2res.so` and `shaders/` into `game/`.
It also copies the repository's `data/coop`, `data/tutorial` and `data/missions` (co-op AI brains and shops)
and builds the co-op maps.

#### Co-op maps

The co-op maps are not stored in the repository: `scripts/build_coop_maps.py <mc2srcdata> <game>` builds them from an
original multiplayer map and a layout in `scripts/coop_maps/<name>.json` and writes `data/missions/<name>.fit` and
`.pak`. The layout keeps the base map's terrain, water, colour map and scenery and gives:

- `anchors`: named points; other entries use `"at"` with `dx`/`dy`.
- `objects`: buildings and turrets added to the map (object type numbers from `object2.pak`, team 7 = the enemy;
  `parent` links a turret to its control building and a control to its generator), `swaps`: the map's own objects
  given another type (by index; removing objects is avoided because the map stores their footprints).
- `units`: the enemy force (`tier`: the unit is there with that many players or more; `brain`: `CoopGuard` or
  `CoopWave` with `trigger` objective and `target`), `drop_zones`: the players' start points.
- `objectives`: the original objective system (`DestroySpecificStructure`, `CaptureSpecificStructure`,
  `MoveAnyUnitToArea`, `MoveAllSurvivingMechsToArea`, `BooleanFlagIsSet`; actions `SetBooleanFlag`,
  `DisplayResourceTextMessage`), with flags to chain the phases.
- `coop`: `[CoopMission]` keys (`ExtractionObjective`, `ExtractionTime`, `ResupplyObjective`), `settings`:
  `[MissionSettings]` keys such as `GameMode = "coop"` and `PurchaseFile`.
- Versus maps (M7, `pvp01`, `pvp02`): `versus` writes `[Versus]` (`mode` capture or annihilate, `points` with the
  `base` side of each base point); objects, swaps and objectives take `team` 0 or 1; `claims` gives a side the map's
  turrets and gates within `radius` of a point together with their control buildings (unowned ones fire at
  everybody); a unit with `rival: <side>` belongs to the AI lance that plays a side without a player (brain
  `VersusRival`, walks to `target`); drop zone slot k is side k % 2.

#### Generated maps (M4 G0)

`scripts/genmap_poc.py <mc2srcdata> <game> [--seed N]` writes the test map `gen_poc` from scratch: terrain heights
(a ridge from the south edge plus random hills), a colour map, a co-op `.fit` with four drop zones and one enemy mech
on the `GoTarget` brain (`data/missions/warriors/gotarget.abl`), and an empty movement packet. Its `.fit` says
`[MissionSettings] b GeneratedMap = TRUE`, so the game builds the movement data when the map loads
(`code/gen/genmap.*`: a cell is blocked at the map edge or where the slope is over 33 degrees, the value the original
maps fit). Not part of `prepare_game_dir.sh`; run it before the `genmap` net test. `MC2_TRACK_UNITS=<seconds>` logs
every unit's position (`[track]`). `--stress N` also writes `gen_stress`, the same ground with N enemy mechs (at most
120, a team's limit) that head for the players' drop zones; the `stress` net test uses it.

Without the LFS movies you can use 1-second test patterns instead (the game runs normally; the cutscenes are just test patterns):

```bash
MC2_PLACEHOLDER_MOVIES=1 scripts/prepare_game_dir.sh build mc2srcdata game
```

### 3. Run

```bash
cd game && ./mc2
```

- **On first start** the game uses the highest quality preset (`hiprefs.cfg`). The original ran a hardware check and quit; that now only happens with `-sniffer`.
- Version: `./mc2 -version` (also shown in the window title). CMake sets it from `git describe` at configure time; override with `-DMC2_VERSION=1.2.3`.
- Start a mission directly (skip the menus): `./mc2 -mission mc2_01`
- Settings (`options.cfg`, `orgprefs.cfg`) and saves live in the system application data folder (`SDL_GetPrefPath`), so the game directory can be read-only:
  `~/.local/share/MechCommander2/` (or `$XDG_DATA_HOME/MechCommander2/`) on Linux,
  `~/Library/Application Support/MechCommander2/` on macOS, `%APPDATA%\MechCommander2\` on Windows.
  `MC2_USER_DIR` overrides it (the tests use it to start from an empty folder).
- **Old save migration**: older versions used `~/.mechcommander2/` (or `$XDG_CONFIG_HOME/.mechcommander2/`, `%USERPROFILE%\.mechcommander2\` on Windows).
  When the new folder is empty, the game copies the old folder's contents over and leaves `MOVED.txt` in the old folder pointing to the new one; the old files are not deleted. Nothing is copied once the new folder has data.
  `options.cfg` / `orgprefs.cfg` that older versions wrote into the game directory are also copied over on first start.
- The game must run in the game directory (the one containing `data/`). When started from a file manager (Finder, Explorer),
  it looks for `data/` next to the executable, in `../share/mechcommander2/` relative to it (Linux packages), in a macOS `.app`'s `Contents/Resources/`, or next to the `.app`, and switches there.
  `-datapath <dir>` names the game directory directly. Relative paths in other options (e.g. `-mods`) are then relative to that directory.
- **Log file**: every run writes `logs/mc2-<date>-<time>-<pid>.log` in the user folder: a copy of everything printed to stdout and stderr, each line with the seconds since start, and on a crash the signal or exception with a stack trace (module + offset; `addr2line -e mc2 <offset>` with the same build). At start the oldest logs are deleted so only the newest 5 remain. `MC2_NO_LOG_FILE=1` turns it off. Code: `GameOS/gameos/utils/log_file.cpp`.
- **Bug report bundle** (T1): Options → Graphics → Make a bug report, or `mc2 -report` (prints the path and exits without a log of its own, which would push out an older one), writes `mc2-report-<date>-<time>.zip` to the desktop (`MC2_REPORT_DIR`, else the user folder when there is no desktop): `system.txt` (version, platform, processors, memory, drivers), the newest 3 logs, the `*.cfg` files of the user folder and the newest 3 files in `replays/` (`-record <name>` without a folder writes there). Code: `GameOS/gameos/utils/report_bundle.cpp`.
- Errors show in a dialog and wait for an answer; with `-fixedstep`, an input script, or `MC2_NO_DIALOGS=1`
  they only go to stderr and are answered automatically (all test scripts set this).
- With `MC2_NO_MOVIES=1` every cutscene ends immediately. The screenshot tests and benchmarks set it so results do not depend on the movie files (the real LFS videos or test patterns of a different length).

## Building on Windows

> CI (`windows-latest`, MSVC x64) builds everything and runs the unit tests; the release packages are tested by players.

The SDL3 libraries are downloaded and built statically by CMake (as on Linux). Install zlib, GLEW and FreeType with vcpkg
(static libraries + dynamic CRT, matching CMake's Release settings):

```bat
vcpkg install zlib glew freetype --triplet x64-windows-static-md
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build --config RelWithDebInfo
ctest --test-dir build -C RelWithDebInfo
```

The string resource `mc2res_64.dll` is built with the game; put it next to `mc2.exe` or in the game directory.
The SDL3 GPU backend uses Vulkan (SPIR-V) on Windows; D3D12 needs DXIL, which is on hold by decision.

## Building on macOS

> CI (`macos-latest`, Apple Silicon) builds everything, runs the unit tests and checks the `.app`; playing on a real Mac still needs manual testing.

The minimum is macOS 13. macOS only has the deprecated OpenGL 4.1, so the OpenGL backend is not built by default (`MC2_ENABLE_OPENGL=OFF`)
and only SDL3 GPU (Metal) is used:

```bash
brew install glslang spirv-tools spirv-cross freetype
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMC2_SHADER_REQUIRE=msl
cmake --build build -j"$(sysctl -n hw.ncpu)"
ctest --test-dir build
```

This produces `build/mc2.app` (string resource `libmc2res.dylib` in `Contents/Resources/`). `scripts/prepare_game_dir.sh`
copies `mc2.app` into the game directory and creates `./mc2` pointing at its executable for use in a terminal;
started from Finder, the game looks for `data/` next to the `.app`.
