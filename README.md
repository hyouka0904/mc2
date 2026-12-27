# MechCommander 2 Open-Source Port

[中文版](README.zh-TW.md)

## [⬇ Download the latest version](https://github.com/hyouka0904/mc2/releases/latest)

**[⬇ Download the test version (v0.1.2-test.104)](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.104)**

**LAN games need the same version on every computer.** A test version usually cannot play with the stable version or another test version: the room list marks the room as a different version and joining is refused. Update everyone to the same version before playing together.

**Return to the stable version.** In Options → Gameplay, turn off “Receive test versions” to receive only future stable updates newer than your installed build. To switch now, close the game, back up your saves and settings, and install or extract the [latest stable release](https://github.com/hyouka0904/mc2/releases/latest) in a separate location. The two builds may share a save folder. See `README.txt` in the download for its location. Save compatibility when rolling back has not been verified.

See [all releases](https://github.com/hyouka0904/mc2/releases) for earlier builds. The Assets list shows which platforms are available. Stable versions from v0.1.1 update themselves in the game; v0.1.0 predates the updater.

Pick the file for your platform under Assets at the bottom of the release page:

| Platform | File |
|---|---|
| Windows 10+ (x64) | `…-windows-x64-setup.exe` (installer) or `…-windows-x64.zip` (portable) |
| macOS 13+ (Apple Silicon) | `…-macos-arm64.dmg` |
| Linux x86_64 | `…-linux-x86_64.AppImage` or `…-linux-x86_64.tar.gz` |

Every package contains the complete game data (about 600 MB) and is ready to play. See `README.txt` in the package for installation steps, where saves live and common options. Builds with the in-game updater check for a new version at start (at most once a day) and shows a notice in the main menu; click it to download and install the update (the game restarts; saves are kept). The Windows versions and the Linux tarball download only the parts that changed, usually a few MB. Options > Gameplay > "Receive test versions" also offers unreleased test builds. `-noupdatecheck` turns the check off.

> **This project is an independent fork of [alariq/mc2](https://github.com/alariq/mc2). It is not affiliated with or endorsed by alariq, nor by Microsoft.**
> Please report issues here, not to the upstream project. Attach a bug report bundle: Options → Graphics → **Make a bug report** (or `mc2 -report`) puts the newest logs, your settings, recorded replays and system details in one zip on the desktop. Without it, attach the newest file from `logs/` in the save folder (`%APPDATA%\MechCommander2\logs` on Windows, `~/.local/share/MechCommander2/logs` on Linux, `~/Library/Application Support/MechCommander2/logs` on macOS); the last 5 runs are kept there.

---

## About

MechCommander 2 is a real-time tactics game released by Microsoft in 2001. You command a lance of BattleMechs: between missions you buy and refit 'Mechs, choose weapons and assign pilots; during missions you give move and attack orders.

Microsoft released the game source under the Shared Source license, but its engine, GameOS, shipped as headers only. alariq reimplemented GameOS on SDL2 + OpenGL. This fork moved it to SDL3 with Vulkan / Metal rendering by default, so the game runs as a 64-bit program on Windows, macOS and Linux, and fixes many bugs that were already in the original game.

- The single-player campaign, single missions, saving and loading, and the 'Mech bay all work.
- **LAN multiplayer**: 2–8 computers on one local network; Windows, macOS and Linux can play together.
- Mods and modpacks.
- **Gamepad**: plug one in and play (hot-plugging works). Left stick: cursor; right stick: scroll the map; LT/RT: zoom; A/B: left/right mouse button; hold X: attack; hold Y: run; hold LB: add to the selection; RB: select all on screen; d-pad up/down/left/right: guard / jump / force fire / fire from position; Start: menu; Back: pause. On/off and the cursor speed are in Options > Hotkeys. Every key is in the [key table](doc/en/keys.md).
- **Traditional Chinese**: the whole interface, briefings and encyclopedia (Options > Gameplay > Language; restart). Type Chinese with your input method in LAN chat and names.
- **New multiplayer modes** (1–4 players unless noted): co-op assault; co-op escort, salvage and recon on generated maps; ten-level roguelike runs (assault or defense); two-player versus (capture or annihilation, or alone against an AI lance). Fog of war, supply crates, in-mission hint cards, and reconnecting to a running game after a drop.

**[Development guide (building, architecture, tests, releases) →](doc/en/DEVELOPMENT.md)**

[Feature-to-file map](doc/en/code-map.md)

---

## Multiplayer manuals

Single player plays as in the original game; press **F1** in a mission for the full hotkey list.

| Mode | Manual | Status |
|---|---|---|
| LAN skirmish (the original multiplayer mode) | **[LAN skirmish manual](doc/en/manual/lan-skirmish.md)** | Playable |
| Co-op assault (1–4 players, map "Carver V: Mining Base"); rules shared by all co-op modes | **[Co-op manual](doc/en/manual/coop.md)** | Playable, awaiting real-machine tests |
| Co-op escort, salvage, recon (generated maps, fog of war) | **[Escort, salvage and recon](doc/en/manual/coop-missions.md)** | Playable, awaiting real-machine tests |
| Roguelike assault / defense (10 levels) | **[Roguelike manual](doc/en/manual/roguelike.md)** | Playable, awaiting real-machine tests |
| Versus (2 players, capture or annihilation) | **[Versus manual](doc/en/manual/versus.md)** | Playable, awaiting real-machine tests |

---

## Other

- [Mods / modding / modpacks](doc/en/modding.md): change game data with mods; the visual Mod Studio (texture, model, font, sound and shader conversion) and the `mc2mod` command line tool.
- [Multiplayer and Chinese translation roadmap](doc/en/roadmap.md).
- [Upstream author's website](https://alariq.github.io/mc2-website/).

### Differences from upstream

This fork branched from upstream `7130807` (master, April 2022). Below is what this fork added and which fixes came from the upstream author.

#### Added in this fork
- **Rendering**: SDL2 replaced by SDL3 (with SDL3_mixer and SDL3_ttf); a new SDL3 GPU backend is the default (Vulkan on Linux / Windows, Metal on macOS) with OpenGL as a fallback; shaders are compiled to SPIR-V and MSL at build time; draw batching and a texture atlas bring the first mission under 100 draw calls; TG model lighting moved into shaders.
- **Platforms and releases**: macOS support (`.app`); packages and a release workflow for all three platforms, with CI installing and starting each package; saves and settings moved to the system user-data folder with automatic migration; version number and `-version`; free disk space check at startup; slimmer Win32 platform layer.
- **Multiplayer**: LAN play (ENet, host-authoritative simulation, room discovery, disconnect handling, reconnecting to a running game, kicking players); co-op, roguelike and versus modes; a seeded map generator; fog of war.
- **Bots and machine learning**: a fixed-step simulation, a local bot protocol and the `mc2gym` Python package, headless runs, determinism hashes and replays.
- **Testing**: unit tests, headless mission smoke tests, fixed-step screenshot comparison tests, UI flow tests, network tests, benchmark scripts, and CI on Linux, Windows and macOS.
- **Features**: mod / modpack system, the `mc2mod` tool and Mod Studio; automatic updates (test channel, partial downloads); gamepad; Traditional Chinese language pack and IME input; 'Mech designs shared with multiplayer; 3D audio API; memory allocation tracking.
- **Fixes and cleanup**: builds with GCC 13; compiler warnings 643 → 0; A* pathfinding bug and open-list performance; RLE TGA decoding; quick save / load, the options screen and the pause menu; struct layout broken by `#pragma pack(4)` on macOS; memory errors and undefined behaviour found with AddressSanitizer + UBSan; audio mixed at the device sample rate with a limiter. Details in the [development guide](doc/en/DEVELOPMENT.md).

#### Fixes from the upstream author
These fixes come from upstream work after this fork branched and were ported here (upstream commits in brackets):

- `RollDice()` uses 15-bit random numbers so dice rolls are correct on Linux (`1c601fc`)
- An options file missing `ResolutionY` or `AltitudeMaximumLo` no longer resets the other value (`88412ec`, `85adda9`)
- Components with ids above 127 no longer show the wrong abbreviation in the info window (`3bfc4ae`)
- Pressing a key that is already bound while setting a hotkey no longer loops forever (`8dd96f8`)
- `\` in data file paths becomes `/` on non-Windows systems (`a22583e`, `73edc36`)
- Alpha test discards only fully transparent pixels, as the original renderer did, which brings back the compass and minimap frame (`29b5a88`)

These features follow the upstream approach but were reimplemented on this fork's architecture: movie playback (pl_mpeg), the `-datapath` option, and relayout of the mission interface when only the window height changes.

#### In upstream but not in this fork
- The hardware T&L render path: this fork's SDL3 GPU backend works differently, so it does not apply.
- Prebuilt Windows third-party libraries and their build guide: this fork uses vcpkg, see [Building on Windows](doc/en/dev/building.md#building-on-windows).
- Multi-monitor window handling (displayIndex).

### License

- The original game code was released under the Shared Source Limited Permission License, see `EULA.txt`.
- alariq's GameOS reimplementation is licensed under GPL v3, see `license.txt`; this fork's changes are GPL v3 as well.
- Files added by this port start with `SPDX-License-Identifier: GPL-3.0-only`; files without that line fall under the two points above.
- Whether GPL v3 can coexist with clause (E) of the Shared Source license (source may only be redistributed under that license) is unclear; get legal advice before any public or commercial distribution. The game art may only be used non-commercially.

> From the upstream author: because of the war in Ukraine, the author currently has no time to maintain the project; community help is welcome.
