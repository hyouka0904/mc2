---
name: verify-mc2
description: Drive the real MechCommander 2 game (SDL3 desktop game, mouse and keyboard) headless and capture screenshots, logs and saved files as proof. Use to check that a change works in the running game, to reproduce a bug a player reported, to see a screen, or before saying a game, menu, LAN, language or mod feature is done. Also covers the Mod Studio window and the mc2mod command line.
---

# Verify MechCommander 2

The game replays an input script (mouse, keys, "click the button with this id") at a fixed step, off screen, and saves its frames. `drive.py` wraps that: a fresh user folder, a private display, captures, log checks. A run takes 2 to 10 seconds, so work in a loop: run, look at `sheet.png`, add lines, run again.

All paths are relative to the repository. `V=.claude/skills/verify-mc2/drive.py`.

## Launch

```bash
$V setup      # builds, makes game/ when missing, copies the new program in, builds language packs
```

- Run it after every source change (seconds when nothing changed; a first build takes many minutes, so run it in the background). It ends with the doctor; `worth driving` means ready.
- A new container needs the packages in the `apt` lines of `.github/workflows/ci.yml`. Game data comes from a clone next to the repository: `GIT_LFS_SKIP_SMUDGE=1 git clone --depth 1 https://github.com/alariq/mc2srcdata ../mc2srcdata` (or `--srcdata DIR`). Without LFS the movies are one-second test clips.
- There is no server to keep alive. Each `run` starts its own game and display and stops both.

## Doctor

```bash
$V doctor     # read only; exit 0 = worth driving
```

Tools, build newer than the sources, `game/` holding that same build, game data, language packs, and `mc2 -version`. Run it first when anything looks off: a stale `game/mc2` is the usual reason for "my change does nothing". `run` refuses a stale one.

## Drive

```bash
$V flow                                        # the scripted journeys of scripts/run_flow_tests.py
$V flow campaign solo_mission                  # play some of them; their checks decide ok / FAIL
$V run mission-save                            # recipes/mission-save.txt
$V run my.txt --name try1 --frames 900 --every 50
$V run options-language-after                  # goes on from the user folder of options-language
```

Look for a flow first: about 55 cover nearly every screen, and `flow` plays them unchanged with a picture every 100 frames. Write a recipe only for what no flow does. When a change needs a lasting check, add or extend a flow in `scripts/run_flow_tests.py` (and its row in `doc/<lang>/dev/testing-game.md`), not a recipe.

A recipe is an input script; lines starting `#:` are `run` options. Times are frames, 30 per second of game time. The full command list is in `GameOS/gameos/utils/input_script.h`; what you need most:

```
#: frames 1300
590 button 95          hold until the button with GUI id 95 is shown, then click it
700 buttons            print every shown button as id@x,y (in game.log)
790 move 457 266       window is 800x600; let the pointer rest 10 frames before a click
800 click left
900 key Escape         SDL key names; keydown / keyup to hold
1000 wait Saved game   hold until the log prints this text
1100 point unit 1      pointer onto a unit once it is in view ([track] number, --env MC2_TRACK_UNITS=1)
1110 point enemy       the same, any enemy; then click
```

To write a script for a screen nobody mapped: get there, add `buttons`, run, `grep '\[input\] buttons' build/verify/NAME/game.log`. Prefer ids. Use coordinates (read them off a full size `capture_*.png`) for list rows, terrain, and buttons whose id the log calls `(id shared)`.

- Main menu ids: New campaign 90, Load 91, Multiplayer 93, Options 95, Encyclopedia 96, Exit 97, Solo mission 98. The menu takes clicks from about frame 400; the recipes use 590.
- `--mission mc2_01` skips the menus; the player has control from about frame 500.
- Question boxes: left button (300, 398), right button (498, 398); quit confirmation Yes (474, 394).
- State instead of pixels: `scripts/mc2bot.py` and `python/mc2gym` read units and objectives and give orders over `-bot-port` (`doc/en/dev/bot.md`). That goes around the mouse, so it proves game logic, not the interface.
- Two players: `scripts/run_net_test.py`, see [features/lan-multiplayer.md](features/lan-multiplayer.md).

## Evidence

`build/verify/NAME/` (ignored by git): `sheet.png` (look at this first: every capture that changed, labelled by frame), `capture_NNNNNN.png` in full size, `game.log`, `input.txt`, `result.json` (`run` only: commit, command, expectations, problems), and `User Data/MechCommander2/` with the saves and settings the game wrote. Running a name again replaces its folder.

What counts as proof:

- **Look at the pictures.** `ok` only says: clean exit, no assert, script finished, expectations met. A click on the wrong thing is also `ok`.
- Go the way the player goes: menus, buttons, keys. `MC2_DEBUG_KEYS=1` (win the mission, damage a unit) may get you to a screen, never be the thing proven.
- Show the action and what came of it: the frame of the click, the state after it.
- Check what is written too: `savegame/*.fit`, `options.cfg`, `mods.cfg` in the user folder. For a setting, start again with `--user-from NAME` and show that it holds.
- Text or layout changes: also run with `--language zh-TW`. Drawing changes: also `--renderer gpu`, the default for players (`gl` is the default here).
- Before and after: run once on the old build under another `--name`.
- Report a path you could not reach with the command you tried; do not call it verified through another path.

What these runs leave out: sound (dummy driver), movies (`MC2_NO_MOVIES`), the update check, real restarts (`MC2_TEST_NO_RELAUNCH` prints `restart: would start`), a real GPU, Windows and macOS. Such points go to `doc/<lang>/verify.md` for a real machine.

## Cleanup

```bash
$V clean      # stops processes of crashed runs (only its own), removes the user folders
```

Pictures, logs, scripts and `result.json` stay. Runs clean up their processes themselves; `clean` also ends what `--user-from` can go on from, so do it last.

Runs under different names can go side by side (own display, user folder and UDP port); up to one per CPU. Do not run `setup` while a run is going.

## Features

[features/README.md](features/README.md) maps what players can do to recipes. After the check, run the matching automated suite (`scripts/run_e2e.py game --srcdata ../mc2srcdata --only 'flows-*'`, see `doc/en/dev/testing.md`): `flow` plays the same journeys for looking, the suites guard against regressions.
