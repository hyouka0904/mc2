# MechCommander 2 verification map

What a player can do, how to get there, how to drive it, and what proves it. Read the matching file before driving; most are flows of `scripts/run_flow_tests.py`, the rest are in `../recipes/`.

## Baseline preconditions

- `drive.py doctor` says `worth driving`.
- Every run starts from a fresh user folder with the low graphics preset (`minprefs.cfg`), in English, 800x600, seed 1, unless the recipe has `user-from`.
- Never drive a game this run did not start.

## Conventions

- `V=.claude/skills/verify-mc2/drive.py`, from the repository root.
- `$V flow NAME` plays a flow, `$V run NAME` a recipe. A name appears in one of the two only: do not copy a flow into a recipe.
- Flows run with the debug keys on; a file says where a journey uses one.
- "Frame N" is `capture_00NNNN.png` of that run; times in a recipe shift later when a `button` or `wait` had to hold.
- Recipes with `user-from` go on from the user folder of the one before; flows bring what they need along.
- Each feature file has the sections Sub-features, How to get to it (user POV), Driving it with drive.py, Gotchas.
- A precondition the data lacks makes the journey fail; write the reason under Gotchas, do not weaken the journey.

## Features

- [Options and language](options-language.md): the five tabs, a setting that survives a restart, the language button.
- [Campaign](campaign.md): new campaign, results, briefing, 'Mech bay, pilots, next mission, Load Game.
- [Solo Mission](solo-mission.md): pick a finished mission, buy a lance, launch.
- ['Mech designs and 'Mech lab](mech-lab.md): change a 'Mech, swap parts, save the design.
- [Encyclopedia](encyclopedia.md): its six sections.
- [Mission control](mission-control.md): select, move, run, stop, panels, camera, pause menu, quick save and load.
- [Support](support.md): air strike, sensor probe, artillery, repair truck, scout, minelayer, salvage craft; saving during a flight.
- [Gamepad](gamepad.md): a mission with nothing but a gamepad, its settings.
- [LAN multiplayer](lan-multiplayer.md): host a room, modes and maps, two players in one battle.
- [Co-op, roguelike and versus](game-modes.md): whole games of the new modes.
- [Mods and Mod Studio](mods.md): turn a mod on in the game, make one with `mc2mod`, the studio window.
- [Updates](updates.md): the notice, download and install.

Not mapped: bug reports (flow `bug_report`), player preferences (`mp_player_prefs`), all hotkeys (`hotkeys`), weather (`rain_mission`), scripts and objectives made for tests (`script_functions`, `objective_types`), memory growth (`memory_missions`, `memory_rooms`), replays and bots (`doc/en/dev/bot.md`).
