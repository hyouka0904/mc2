# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

MechCommander 2 source port: original game code on a reimplemented GameOS layer (SDL3, SDL3 GPU / OpenGL, ENet). Linux, Windows (MSVC), macOS (Apple Silicon). Start with [AGENTS.md](AGENTS.md).

## Working rules

- Reply to the user in Traditional Chinese.
- Always run the game under `timeout` (it can hang; test scripts have their own timeouts).
- Do not work on DXIL (D3D12 shaders) without the user's go-ahead.
- `HANDOFF.md` is the running handoff: task goal, done, awaiting real-machine tests, open items, decisions, test commands and latest results, next step. Update it after each important stage, not only at the end, and always inside the commit of that stage's work: never a HANDOFF-only commit. Keep it short; change details belong in commits, design notes in the code map `doc/<lang>/code-map.md`.
- Push only to the assigned `claude/...` branch. Merging into `dev` needs the user's OK each time; never push `master` or tags; no PR unless asked.
- Prefer the original game's behaviour unless something is a confirmed bug.
- When the user reports a **new feature** (not a bug and not a change to an existing feature), do not implement it in the same pass. Write it as a deliverable task in the backlog `doc/<lang>/backlog.md` (format there) and wait until the user picks it. Delete a task from the file once done; put its F number in the commit subject. Bugs and changes are fixed as usual; ask when unsure which it is.
- `doc/<lang>/keys.md` is the key table (keyboard, mouse, gamepad, debug keys). Update it in the same commit whenever a key binding changes.
- After a test pre-release is published (Release workflow run by hand), update the test-version download link at the top of `README.md` and `README.zh-TW.md` to the new tag without being asked. Do it only once the release exists.
- Roadmap work does not wait for real-machine reports (user's decision, 2026-12-18): finish a milestone with all automated tests green, add what needs a real machine to `doc/<lang>/verify.md` (grouped so one session checks many items), and go on in the order of the roadmap's "Verification strategy and order". Reported problems come first.
- Every new or changed feature updates its docs in the same commit (user's rule, 2026-12-27): what the player or modder sees (manual, `modding*.md`, `keys.md`, READMEs as they apply), `code-map.md`, and `verify.md` when it needs a real machine. Check this again before merging into `dev`.
- Docs: `doc/en/` and `doc/zh-TW/` hold the same files in English and Traditional Chinese (`<lang>` below is either). Change both languages in the same commit (user's decision, 2026-12-27). `doc/RELEASE_NOTES.md` stays bilingual in one file (the release workflow reads it).
- Save tokens: read only the `doc/en/dev/*.md` page you need (index: `doc/en/DEVELOPMENT.md`) and the roadmap by section (`grep -n '^#' <file>`, then read the range), not whole.

## Build and test

```bash
cmake -S . -B build && cmake --build build -j"$(nproc)"   # SDL3 is fetched if not installed
ctest --test-dir build --output-on-failure -j 4
MC2_PLACEHOLDER_MOVIES=1 scripts/prepare_game_dir.sh build mc2srcdata game   # data: github.com/alariq/mc2srcdata
timeout 1500 python3 scripts/run_e2e.py game --srcdata ../mc2srcdata   # every e2e suite below, in parallel
scripts/run_screenshot_tests.py game shots [--renderer gpu] [--update]
scripts/run_flow_tests.py game --renderer gl [--only <flow>]
timeout 900 python3 scripts/run_net_test.py game [--scenario logistics|version|away|rejoin|reconnect|kick|abort|hostlost|solo|effects|coop|ammo|classic_ammo|tutorial|mission|genmap|stress|gamemods|groupspeed|chat|support|boot]
```

- Copy a fresh `build/mc2` and `build/out/res/libmc2res_64.so` into the game directory before end-to-end tests; on Linux the library must be named `libmc2res.so` there (the game loads that name).
- `MC2_NO_DIALOGS=1` turns dialogs into stderr; `MC2_USER_DIR` gives a fresh user folder. Every `MC2_*` variable is listed in `GameOS/include/gos_env.h` and read with `gos_Env(GosEnv::NAME)`; ctest `env_vars` enforces it. Every e2e suite starts the game with `scripts/game_run.py` and fails on `STOP`, `FATAL`, `ASSERT`, `MSGBOX`, `Segmentation`, a crash and translated file names in the log (`scripts/log_checks.py`). Release builds have no `SPEW`; use `fprintf(stderr, ...)` for messages tests check.
- To see a change in the running game (screenshots, clicks, saves), use the project skill `.claude/skills/verify-mc2/`; add or correct its recipe when a screen it maps changes.
- Unit tests use `tests/framework/mc2test.h` and `mc2_add_unit_test(...)`. Debug builds define `_ARMOR`.
- Build options, CI and packaging: `doc/en/dev/building.md`, `doc/en/dev/testing.md` (tests, CI), `doc/en/dev/releases.md` (packages); command-line and deterministic-mode options: `doc/en/dev/cmdline.md`; bots and replays: `doc/en/dev/bot.md`; new LAN modes and maps: `doc/en/dev/modes.md`.

## Architecture

`code/` game logic (entry `mechcmd2.cpp`) → `gui/`, `mclib/` (engine, `mlr/`, `gosfx/`, `stuff/`) → `GameOS/` (SDL3 platform layer; `render/gl/` is the only place OpenGL calls are allowed; `net/gos_net.h` is the only ENet user; `update/`, `mods/`). Feature → file map: `doc/en/code-map.md`.

- **Files**: loose files in the game directory win over `.fst` archives. Settings and saves go to `SDL_GetPrefPath`.
- **Shaders**: GLSL in `shaders/`, cross-compiled at build time for SDL3 GPU. `PerDraw` must match its C++ struct (`shader_spirv` test).
- **UI strings**: a new `IDS_*` goes into `res/strings/strings.res.h` (number), `res/strings/strings.res.cpp` (English text; the file is ASCII, write other game characters as octal escapes such as `\222`) and the language packs' `localization/<code>/strings.txt` (zh-TW now). `res/strings/original/` is the frozen upstream `.rc` source; do not edit or rerun it. Translations change shown text only: never build a file name from shown text (it is translated, or will be); use the English text (`gos_GetEnglishResourceString`, `MechWarrior::getFileName`) or a data name. Never name a language in code: a language is a folder `localization/<code>/` with `language.ini` (per-language UI settings go in its `[ui]`, read with `gos_LanguageSetting`); see `GameOS/include/gos_language.h`. Every e2e suite plays part of its games in the installed language packs with untranslated text marked (`MC2_L10N_MARK`) and fails on `[l10n] non-ASCII game file path`.
- **LAN multiplayer**: host-authoritative star. Fixed-size `MCMSG_*` structs in `code/multplyr.h`. Non-MCMSG wire structs live in `code/multplyr_wire.h`. Builds compare the wire stamp `NetWireStamp()` (`MC2NET-15.<layout hash>`, `code/netlayout.h`): a size change changes it by itself; bump `MC2_NET_PROTOCOL_STAMP` by hand only when a field changes meaning. `unit_netlayout` fails when a size changes: update `kCurrent` in its test (one value for every platform). UDP 27015.
- **Saves**: campaign `.fit` must keep loading (`OldestSaveGameVersionNumber..SaveGameVersionNumber`). Quick saves carry a layout hash; when a saved struct changes size, update `kCurrent` in `unit_savelayout`, never the legacy table.
- **Line endings**: sources are LF (`.gitattributes`); game data, shaders, test saves and `res/strings/original/` keep their bytes.

## Git Commit Guidelines

### Format
Follow Conventional Commits 1.0.0: `<type>(<scope>): <description>` (scope optional).

Types: feat, fix, docs, style, refactor, perf, test, build, ci, chore, revert.

### Message rules
- Write in English, imperative mood, lowercase type and scope.
- Subject ≤ 72 chars, no trailing period.
- Describe the actual change, not the task request. Avoid vague subjects like "update" or "fix bug".
- Add a body when the motivation or details are not obvious. Separate subject, body, and footer with blank lines.
- Mark breaking changes with `!` and a `BREAKING CHANGE:` footer.
- Never fabricate issue references or test results.

### Workflow
- Check `git status` and `git diff` before staging; review staged changes before committing.
- One logical change per commit; split unrelated changes.
- Never commit unrelated user modifications, secrets, credentials, or temp files.
- Run relevant tests before committing. Never bypass Git hooks.
- Never amend, rebase, force-push, or push to a remote without explicit permission. Exception: commits may be pushed directly to the session's assigned work branch (`claude/...`) without asking; never push to `master` or tags.
