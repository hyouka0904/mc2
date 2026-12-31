# Gamepad

The player can play without mouse and keyboard: the left stick moves the pointer, the buttons select, order, zoom and open the menu. Options > Hotkeys turns it off and sets the pointer speed.

## Sub-features

- `gamepad-menus` drives menus with stick and A.
- `gamepad-orders` selects, moves, guards and force fires.
- `gamepad-camera` scrolls and zooms.
- `gamepad-pause` pauses and opens the menu.
- `gamepad-options` turns it off, changes the speed.

## How to get to it (user POV)

- Connect a gamepad; the button table is in `doc/en/keys.md`.
- Options > Hotkeys for the settings.

## Driving it with drive.py

Preconditions:

- None: the script plays the gamepad.

- **A mission by pad.** Run `$V flow gamepad`. It goes from the main menu into the first mission, gives orders, pauses, aborts; frame 1900 is the mission zoomed in, 2400 the main menu again. The flow fails unless the lance moved and got guard and attack orders.
- **Settings.** Run `$V flow gamepad_options`; `options.cfg` has `UseGamepad = FALSE` and `GamepadCursorSpeed = 150`.
- **Proof.** `build/verify/gamepad/sheet.png`, the `[track]` lines in its `game.log`, and that `options.cfg`.

## Gotchas

- Script verbs: `pad a`, `paddown` / `padup`, `padaxis leftx 0.5`. The pointer moves by time, not to a place: generate positions with `Pad` in `scripts/run_flow_tests.py`.
- The test preset has the classic mouse buttons, so A orders. Players start with left select, right order: there A selects and B orders, which no flow plays.
- Real devices (layouts, plugging in and out) need a real machine.
