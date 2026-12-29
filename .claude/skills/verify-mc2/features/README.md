# MechCommander 2 verification map

What a player can do, how to get there, how to drive it, and what proves it. Read the matching file before driving; its recipes are in `../recipes/`.

## Baseline preconditions

- `drive.py doctor` says `worth driving`.
- Every run starts from a fresh user folder with the low graphics preset (`minprefs.cfg`), in English, 800x600, seed 1, unless the recipe has `user-from`.
- Never drive a game this run did not start.

## Conventions

- `V=.claude/skills/verify-mc2/drive.py`, from the repository root.
- "Frame N" is `capture_00NNNN.png` of that run; times in a recipe shift later when a `button` or `wait` had to hold.
- Run the recipes of one file in the order given: later ones go on from the user folder of earlier ones.
- Each feature file has the sections Sub-features, How to get to it (user POV), Driving it with drive.py, Gotchas.
- A precondition the data lacks makes the journey fail; write the reason under Gotchas, do not weaken the journey.

## Features

- [Options and language](options-language.md): the five tabs, a setting that survives a restart, the language button.
- [Campaign](campaign.md): new campaign, results, briefing, 'Mech bay, pilots, next mission, Load Game.
- [Mission control](mission-control.md): select, move, run, stop, panels, camera, pause menu, quick save and load.
- [LAN multiplayer](lan-multiplayer.md): host a room, modes and maps, two players in one battle.
- [Mods and Mod Studio](mods.md): turn a mod on in the game, make one with `mc2mod`, the studio window.

Not mapped yet: Solo Mission, 'Mech Designs and the 'Mech lab, Encyclopedia, support fire, gamepad, the co-op, roguelike and versus missions themselves, update dialog. `FLOWS` in `scripts/run_flow_tests.py` and `doc/en/dev/bot.md` have working scripts for most of them.
