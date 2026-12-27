# Known limitations, decisions and open items

[中文版](../../zh-TW/dev/notes.md) ｜ [Development guide](../DEVELOPMENT.md)

## Known limitations and open items

### Render backends

`GameOS/gameos/render/render_device.h` defines the backend interface; game code does not know which backend is in use:

| Backend | Option | Description |
|---|---|---|
| SDL3 GPU | Default, or `-renderer gpu` | Vulkan on Linux and Windows, Metal on macOS; reads `shaders/compiled/` built at build time. Only the shader formats actually shipped are requested from SDL; there is no DXIL yet, so Windows never uses D3D12 |
| OpenGL | `-renderer gl`, or automatically when SDL3 GPU cannot start | OpenGL 4 Core Profile, compiles `shaders/` at run time; lives in a separate `gameos_gl` library that only the game links |

Without `-renderer`, SDL3 GPU is tried first; if it fails (no Vulkan driver, missing `shaders/compiled/`, or the driver cannot create the shipped shaders) the window is recreated with OpenGL. With an explicit `-renderer` there is no fallback. The OpenGL backend stays for one release cycle as a fallback and is then removed (see [Decision log](#decision-log)).

GameOS is an immediate-mode API; SDL3 GPU needs uploads outside render passes and state baked into pipelines. So `render/gpu/gpu_device.cpp` records a whole frame (pipeline, textures, parameters, changed vertex data copied into a per-frame upload ring), uploads once at the end, and replays it into an offscreen target that is then blitted to the swapchain. Static buffers are promoted to their own GPU buffers. The viewport is offset by 0.01 pixel so rasterization matches GL (menus are pixel-identical).

Shared by both backends (`gameos_graphics.cpp`):

- **Draw batching**: consecutive draws with identical state are merged; draw order is unchanged. `-no-batching` turns it off.
- **Texture atlas**: 32/64/128 pixel textures are also copied into 1024×1024 pages. They are used only when the texture coordinates stay inside the tile, so the image is identical.
- **`gos_RenderShape`**: draws a mesh with its matrices and light indices; consecutive shapes are merged. Used by the 3D model hardware path.

Result: mc2_01 went from 242 to 68 draw calls per frame, and average frame time on GL from 26.7 to 11.5 ms (Mesa).

**`-gpu-shapes`** (3D models transformed and lit on the GPU) is off by default:

- The upstream version drew every model a second time, 100 pixels to the right ("ghost" buildings). This port removed that and kept only the CPU path, as in the original game.
- The GPU path is fixed and its lighting now runs in shaders (`shaders/include/lighting.hglsl`). It matches the CPU golden images within 0.25%.
- It is slower on Mesa software rendering and still needs measuring on a real GPU.

### Benchmarks and CPU-side optimization

- `scripts/benchmark.py <game dir>` plays mc2_01 and mc2_07 for 900 frames in deterministic mode. It reports wall time and main thread CPU time.
- Use `--exe a,b` to interleave two executables for an A/B comparison. Runs at different times vary by 5–10%.
- On Mesa, wall time is mostly software rasterization. On a real GPU the main thread's CPU time (about 2.8 ms per frame) is the limit.
- Two optimization rounds found no remaining hotspot; game logic takes 5–10% per subsystem.
- `perf` does not work on some kernels. Then sample with gdb, and time with `std::chrono`: the game's own timers report simulated time in fixed-step mode.

### Shaders

`shaders/` is one set of GLSL sources used for two kinds of targets:

| Target | Compiled | Notes |
|---|---|---|
| OpenGL | At run time by the driver | GameOS prepends `#version 420` and the variant defines (e.g. `ALPHA_TEST`) |
| Vulkan / Metal / D3D12 | At build time by `scripts/build_shaders.py` | glslangValidator to SPIR-V → `spirv-val` → spirv-cross to MSL and HLSL → DXIL when `dxc` is installed |

Build output goes to `<build>/shaders_out/{spirv,msl,hlsl,dxil}/<program>.<variant>.<stage>.*`, plus `shaders.json` listing how many samplers and uniform buffers each stage uses (SDL3 GPU needs this to create shaders). `prepare_game_dir.sh` copies it to the game directory's `shaders/compiled/`. Without `glslangValidator` or `spirv-val` CMake skips this step, which does not affect the OpenGL build.

Writing rules (`shaders/include/gos_common.hglsl`):

- No `#version` and no loose `uniform`s. Every parameter C++ sets by name (`mvp`, `wvp_`, `vp`, `fog_color`, `Foreground`…) lives in the shared `PerDraw` uniform block, matching `gos_render::PerDraw` in `GameOS/gameos/render/shader_params.h`. When adding a parameter change both, and update the offset table in `build_shaders.py`.
- Uniform blocks use `GOS_UBO(GL binding point, index within the stage)`, textures `GOS_SAMPLER(unit)`. Under Vulkan these expand to `set` / `binding` per SDL3 GPU's rules (vertex stage: textures set 0, uniforms set 1; fragment stage: textures set 2, uniforms set 3).
- Every `in` / `out` between stages needs `layout(location = N)`, with matching numbers in both stages.
- `gl_Position` goes through `gos_clip()`: unchanged on OpenGL; other targets map the depth range from -1..1 to 0..1.
- With `-shader-reload`, editing files under `shaders/` recompiles them in game (development only, off by default).

### Decision log

| Question | Decision |
|---|---|
| Audio migration | Straight to SDL3_mixer (no SDL2_mixer interim step) |
| Shader source language | Keep GLSL, rewritten in Vulkan style and compiled to SPIR-V / MSL / HLSL (option A) |
| Getting SDL3 | Use an installed version if found, otherwise download and build a pinned version (`MC2_SDL3_SOURCE=AUTO\|SYSTEM\|FETCH`) |
| Minimum platforms | Ubuntu 24.04, Windows 10, macOS 13 |
| OpenGL fallback | Once SDL3 GPU is the default, keep the OpenGL backend for one release cycle, then remove it |
| Viewer (model viewer) | Not needed, removed |
| Phase 7 stop condition | Under 100 draw calls per frame in mc2_01 |
| DXIL output | On hold: needs Microsoft's prebuilt dxc downloaded in CI, to be decided separately |
| License headers on new files | Source, scripts, shaders, CMake and CI files added by this port carry `SPDX-License-Identifier: GPL-3.0-only`; Microsoft's original files are left as they are |
| Network play | In scope: LAN play is done; the other modes are in the roadmap |

### Audio output

- The mixer runs at the device's rate (usually 48 kHz, float). Without a device, as in the tests, it runs at 22.05 kHz.
- Each track is mixed at half volume and `gosLimiter` restores the level, so the sum never hard-clips.
- The device buffer defaults to 2048 frames. Override it with `SDL_AUDIO_DEVICE_SAMPLE_FRAMES`.
- The effect on Windows still needs confirming on real hardware.

### Other open items

- Whether `-gpu-shapes` becomes the default: it needs measuring on a real GPU.
- The OpenGL fallback is removed after one release cycle (see the decision log). DXIL is on hold.
- LAN play has passed real-machine tests on Windows; macOS play, real-GPU performance and long sessions are still unverified. Game CI runs only on Linux with Mesa.
- Compiler warnings are at 0 (GCC 13). Keep them there.
- The `HACK` and `FIXME` comments in `code/`, `mclib/` and `GameOS/include/platform_*.h` come from the original or upstream sources and describe deliberate behaviour. Leave them alone.
