# Architecture

[中文版](../../zh-TW/dev/architecture.md) ｜ [Development guide](../DEVELOPMENT.md)

## Architecture

### Layers

The code has four layers; each depends only on the ones below it:

```
┌──────────────────────────────────────────────────────────────┐
│ code/      game logic: missions, 'Mechs and vehicles, AI,    │
│            combat, logistics screens, UI                     │
├──────────────────────────────────────────────────────────────┤
│ gui/       UI widgets (buttons, lists, fonts, animations)    │
│ mclib/     engine: terrain, objects, pathfinding, ABL        │
│            scripts, texture management                       │
│   ├ mlr/     render pipeline (MLR, 3D models, vertex pools)  │
│   ├ gosfx/   effects (particles, cards, shape effects)       │
│   └ stuff/   math and containers (vectors, matrices,         │
│              quaternions, linked lists, streams)             │
├──────────────────────────────────────────────────────────────┤
│ GameOS/    platform layer (the reimplemented part)           │
│   ├ include/   original GameOS interface + Win32 types       │
│   ├ gameos/    window, input, audio, files, fonts on         │
│   │            SDL3 / SDL3_mixer                              │
│   │   └ render/  backend interface (Device / Shader /        │
│   │       │      PipelineState)                               │
│   │       ├ gl/  OpenGL (the only place that calls OpenGL)   │
│   │       └ gpu/ SDL3 GPU (Vulkan / D3D12 / Metal)            │
│   │            utils/ images, matrices, screenshots, input   │
│   │            scripts                                        │
│   └ src/       replacements for Win32 APIs (strings, files,  │
│                message boxes, time…)                          │
├──────────────────────────────────────────────────────────────┤
│ third party: SDL3 (with mixer, ttf), GLEW, zlib, pl_mpeg,    │
│ ENet                                                          │
└──────────────────────────────────────────────────────────────┘
```

### Directories

| Directory / file | Description |
|---|---|
| `code/` | The game itself (about 200 files). The entry point is `mechcmd2.cpp`: initialization, command line and main loop. |
| `mclib/` | Engine core, e.g. `move.cpp` (A* pathfinding), `pqueue.cpp` (its priority queue), `txmmgr.cpp` (texture and draw batch management), `abl*.cpp` (ABL mission script interpreter), `ffile.cpp` / `packet.cpp` (`.fst` / `.pak` archive formats). |
| `gui/` | UI widget library. |
| `GameOS/` | Platform layer, see the diagram above. |
| `shaders/` | GLSL shaders. The OpenGL backend loads them from the game directory's `shaders/` at run time; the build also compiles them to SPIR-V / MSL / HLSL (see [Shaders](notes.md#shaders)). |
| `res/` | String resource library `libmc2res_64.so` and `resource.h` (control and dialog IDs, included by game code). `res/strings/strings.res.h` gives each `IDS_*` its number, `res/strings/strings.res.cpp` its English text. `res/strings/original/` keeps the upstream `Script1.rc` and `res_conv.pl` that first produced them; they are no longer updated. |
| `tools/data_tools/` | Data build tools: `aseconv` (ASE models to TGL), `makefst` (pack / unpack `.fst`), `makersp` (file lists), `pak` (pack / unpack `.pak`). |
| `tools/text_tool/` | Font baking tool: turns TTF fonts into the game's font atlases (`.bmp`) and glyph data (`.glyph`). Needs no display. |
| `GameOS/gameos/mods/` | Mod system (`mod_system.h`: versions, manifests, modpacks, load order, file overlay; `gos_mods.h`: game hooks). |
| `tools/mc2mod/` | Mod tool `mc2mod` (create, validate, list, resolve load order). |
| `examples/mods/`, `examples/modpacks/` | Example mods and modpacks (also used by the tests). |
| `thirdparty/enet/` | ENet 1.3.18 (MIT), reliable UDP for LAN multiplayer. The game uses it only through `GameOS/gameos/net/gos_net.h` (connections, reliable / unreliable channels, answering room discovery queries on game port 27015). |
| `thirdparty/pl_mpeg/` | Single-file MPEG-1 video / MP2 audio decoder (MIT) for cutscenes. `code/mc2movie.cpp` converts each frame to RGBA, updates a texture and draws it as a quad, so every render backend can show it; movie audio goes to SDL3_mixer through `gosAudio_*PCMStream`. If `data/sound/` has a `.wav` with the same name, that file plays instead. |
| `thirdparty/ARM/` | Original XNA ARM (asset resource manager) interface header used by `mclib/msl.cpp` and `aseconv` to record asset links; this port always builds its stub classes (`LINUX_BUILD`). |
| `tests/` | Automated tests (see [Automated tests](testing.md#automated-tests)). |
| `scripts/` | `prepare_game_dir.sh` (build the game data and assemble a runnable game directory), `smoke_test.sh` (headless end-to-end test), and the test, packaging and benchmark scripts. |
| `cmake/MC2Dependencies.cmake` | Gets SDL3 / SDL3_mixer / SDL3_ttf: an installed version if there is one, otherwise a pinned version downloaded and built statically. |
| `.github/workflows/ci.yml` | GitHub Actions: build, unit tests, smoke test that runs the game. |
| `doc/` | Player manuals and the modding guide. |

### Game data pipeline

The game data is not in this repository but in [mc2srcdata](https://github.com/alariq/mc2srcdata). The build goes:

```
mc2srcdata (source assets)
   │  aseconv / makefst / makersp / pak / text_tool / ffmpeg
   ▼
*.fst, *.pak, data/, assets/ (packed game data)
   │  scripts/prepare_game_dir.sh
   ▼
game directory: mc2 + libmc2res.so + shaders/ + game data
```

At run time `File::open()` looks for a loose file in the game directory first and falls back to the `.fst` archives.
