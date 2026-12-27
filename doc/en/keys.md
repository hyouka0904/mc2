# Key table

[中文版](../zh-TW/keys.md) ｜ [Development guide](DEVELOPMENT.md)

Every key, mouse and gamepad control in the game. When a binding changes (`commands[]` in `code/missiongui.cpp`, `code/mission.cpp`, `code/mechcmd2.cpp`, the gamepad in `GameOS/gameos/utils/gamepad_map.*`), update this table in both languages.

"Rebindable": listed in Options > Hotkeys, where players can change it (the tables show the defaults).

## Mission: orders

| Key | Action | Rebindable |
|---|---|---|
| S | Short-range attack | ✓ |
| M | Medium-range attack | ✓ |
| L | Long-range attack | ✓ |
| A | Conserve ammo (energy weapons only) | ✓ |
| D (hold + click a target) | Attack | |
| J (hold + click a spot) | Jump | ✓ |
| C (hold + click a target) | Fire from position (no pursuit) | ✓ |
| G (hold + click a friend or a spot) | Guard | ✓ |
| F (hold + click a target) | Force fire (ground, buildings, friends) | ✓ |
| Space (hold + click a spot) | Run | ✓ |
| Keypad 2 / 5 / 8 (hold + click a target) | Aim at legs / arms / head | ✓ |
| Backspace | Stop / cease fire | ✓ |
| Page Down | Power down | ✓ |
| Page Up | Power up | ✓ |
| End | Eject | ✓ |
| H | Toggle hold position | |
| V | Special unit order (repair truck, mine layer, ...) | ✓ |
| Keypad * (hold + click a spot) | Air strike | ✓ |
| Keypad / (hold + click a spot) | Sensor probe | ✓ |
| K | Call a supply drop at the cursor (new LAN modes; costs resource points, has a cooldown) | ✓ |
| Left Ctrl (hold) | Way points: click several spots, carried out in order on release; works with J and Space | |

## Mission: selection and groups

| Key | Action | Rebindable |
|---|---|---|
| E | Select the units on screen | ✓ |
| Shift+E | Add the units on screen to the selection | |
| 0–9 | Select a group | |
| Shift+0–9 | Add a group to the selection | |
| Ctrl+0–9 | Make the selection a group | |
| I (hold) | 'Mech info | ✓ |

## Mission: camera

| Key | Action | Rebindable |
|---|---|---|
| Arrow keys | Move the camera | ✓ |
| Shift+← / → | Rotate the camera | ✓ |
| Shift+↑ / ↓ | Tilt the camera | ✓ |
| Keypad +, =, Shift+= | Zoom in | ✓ (keypad +) |
| Keypad −, − | Zoom out | ✓ (keypad −) |
| Home | Default camera angle | |
| F2 / F3 / F4 / F5 | Camera height and angle presets 1–4 (F2 is the default) | |
| Ctrl+F2–F5 | Store the current camera height and angle in that preset | |
| N | Camera to the next nav point | |
| \ | Toggle the compass | ✓ |

## Mission: interface

| Key | Action | Rebindable |
|---|---|---|
| Esc | Pause and open the menu (again to resume); in LAN games it opens the menu only, without pausing | ✓ |
| P, Pause | Pause / resume; does nothing in LAN games | |
| F1 | Hotkey help | |
| F9 | Objectives | ✓ |
| Tab (hold) | Match stats: kills, losses, damage dealt and taken, ping; gone when released | ✓ |
| Q / Shift+Q | Next / previous tab of the control panel (bottom left); this used to be Tab, and Tab in old settings becomes Q | ✓ |
| Enter | Chat (LAN) | ✓ |
| Shift+Enter | Team chat (LAN) | ✓ |
| Alt+F | Show the frame rate | |
| Ctrl+O | Options screen | |

## Mouse

Options > Game, "LEFT-CLICK/RIGHT-CLICK", picks the mouse scheme; left/right click is the default.

| Action | Left/right click (default) | Classic (MC1) |
|---|---|---|
| Left button | Select | Select and give orders |
| Right button | Give orders (move, attack) | Click a unit: camera follows; drag: rotate the camera |
| Left drag | Box select | Box select |
| Double-click a unit, T+left click | Camera follows | |
| Wheel | Zoom | Zoom |
| Cursor at the screen edge | Scroll the map | Scroll the map |

## Gamepad (F10)

The gamepad stands in for mouse and keyboard and sends the default keys above (it does not follow rebound hotkeys). Below the hotkey list in Options > Hotkeys you can turn the gamepad off and set the cursor speed.

| Gamepad | Action | Same as |
|---|---|---|
| Left stick | Move the cursor | Mouse |
| Right stick | Scroll the map | Arrow keys |
| LT / RT | Zoom out / in | Keypad − / + |
| A | Left mouse button | |
| B | Right mouse button | |
| X (hold) | Attack | D |
| Y (hold) | Run | Space |
| LB (hold) | Add to the selection | Left Shift |
| RB | Select the units on screen | E |
| D-pad up / down / left / right | Guard / jump / force fire / fire from position | G / J / F / C |
| Start | Menu | Esc |
| Back | Pause (does nothing in LAN games) | Pause |

## Menus and preparation screens

| Key | Action |
|---|---|
| Enter | OK in dialogs |
| Esc | Cancel in dialogs, back |
| Space, Esc, left mouse button | Skip the intro movie |
| Keypad | Digits in edit boxes while Num Lock is on |

## Debug keys (not in player builds)

The original release build (with `FINAL` defined) has none of these. This port turns them off as the original did; they work only with the environment variable `MC2_DEBUG_KEYS=1` (the automated tests set it). Exceptions: Ctrl+R and the two right-Alt keys always work (the original release had them / they belong to GameOS).

| Key | Action |
|---|---|
| Ctrl+Alt+Shift+W / L | Win / lose at once |
| Ctrl+Alt+Shift+0–9, − | Cheats |
| Ctrl+Alt+Shift+X / Z | Save / load in the mission |
| Ctrl+Alt+Shift+R | Forced slow motion (cycles 2, 5, 10 times) |
| Ctrl+Alt+Shift+C | The mission never ends |
| Ctrl+Alt+Shift+P | Resource points set to 100000 |
| Ctrl+X, Y, N | Collision, camera angle display, sensors on / off |
| Ctrl+R | Toggle the coordinate transform path (always works, regardless of `FINAL`) |
| Ctrl+arrow keys | Turn the light |
| Ctrl+Alt+T / O / B / G / Q / C / F / P / S / V / W / D / L / Z | Terrain, textures, buildings, grid, light, clouds, fog, perspective, models, water, shadows, lighting, interface on / off |
| Alt+1–3, Ctrl+Alt+1–3, Alt+/, Alt+Shift+/ | Debug windows |
| Alt+4–0 | Repair or damage the object under the cursor |
| Alt+T | Teleport the selected units to the cursor |
| Alt+W / M / C / Z / A / G / B / P / V, Ctrl+Alt+P | AI and pathfinding debug |
| Alt+. / , | Rotate objects |
| Right Alt+Esc | Quit at once |
| Right Alt+D | Render debug |
