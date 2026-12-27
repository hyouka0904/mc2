# Development Guide

[中文版](DEVELOPMENT.zh-TW.md) ｜ [Back to README](../README.md)

For people who want to build the game, change the code or contribute. To just play, download a package from the [README](../README.md). Each topic is its own file, so read only the one you need:

| Topic | File |
|---|---|
| Layers, directories, the game data pipeline | [dev/architecture.md](dev/architecture.md) |
| Building on Linux, Windows and macOS; the game data; running | [dev/building.md](dev/building.md) |
| Command-line options of the game | [dev/cmdline.md](dev/cmdline.md) |
| How LAN multiplayer works, its debug variables and tests | [dev/multiplayer.md](dev/multiplayer.md) |
| New LAN modes (co-op, roguelike, versus): settings files, hand-made and generated maps, tests | [dev/modes.md](dev/modes.md) |
| Bots: fixed step, headless runs, bot protocol, `mc2gym`, replays, bot-played tests | [dev/bot.md](dev/bot.md) |
| Update check, save game compatibility | [dev/updates-saves.md](dev/updates-saves.md) |
| Automated tests: CTest, running every e2e suite, environment variables, CI, memory and UB checks | [dev/testing.md](dev/testing.md) |
| Tests that run the game: smoke test, screenshot comparison, UI flows | [dev/testing-game.md](dev/testing-game.md) |
| Packages and releases | [dev/releases.md](dev/releases.md) |
| Render backends, shaders, benchmarks, decision log, audio, open items | [dev/notes.md](dev/notes.md) |

Elsewhere:

- Where each feature lives in the code: [code-map.md](code-map.md)
- Mod format and API: [modding.md](modding.md); tools (`mc2mod`, Mod Studio, conversions, Blender and effects): [modding-tools.md](modding-tools.md)
- Player manuals of the LAN modes: [doc/manual/](manual/) (listed in the README)
- Key table (keyboard, mouse, gamepad, debug keys): [KEYS_ZH.md](KEYS_ZH.md) (Chinese only)
- Things to check on real machines: [VERIFY_ZH.md](VERIFY_ZH.md) (Chinese only); feature requests waiting to be picked: [BACKLOG_ZH.md](BACKLOG_ZH.md) (Chinese only)
- Language packs and translating: [localization.zh-TW.md](localization.zh-TW.md) (Chinese only)
- Roadmap for the multiplayer modes and the translation: [ROADMAP_MULTIPLAYER_ZH.md](ROADMAP_MULTIPLAYER_ZH.md) (Chinese only)
