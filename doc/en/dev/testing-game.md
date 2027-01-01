# Tests that run the game: smoke, screenshots, UI flows

[中文版](../../zh-TW/dev/testing-game.md) ｜ [Development guide](../DEVELOPMENT.md)

The game runs under Xvfb with Mesa software rendering, so no GPU is needed. These suites are part of `scripts/run_e2e.py` (see [Automated tests](testing.md)); bot-driven games are in [Bots, replays and machine learning](bot.md), LAN tests in [LAN multiplayer](multiplayer.md). The game's command-line options are listed in [Command-line options](cmdline.md).

## End-to-end smoke test (runs the game)

Plays a mission under an Xvfb virtual display with Mesa software OpenGL; no GPU needed:

```bash
sudo apt-get install xvfb x11-utils imagemagick libgl1-mesa-dri
```

```bash
scripts/smoke_test.sh game mc2_01 60
```

The last argument is how many seconds of mission the game must play, counted from the mission's first frame (`MC2_PROFILE_SIM=1` prints a `[sim]` line each second); loading may take up to `MC2_SMOKE_LOAD_SECONDS` (default 90). `run_e2e.py` plays 10 seconds (`--smoke-seconds`).
The test uses a fresh user data folder (`MC2_USER_DIR`), so it also checks the first start: the game must go straight into the mission and write `options.cfg` to the user folder.
It fails if the game exits early (crash), does not get to play the seconds asked for, shows a message box, reports an OpenGL error, ignores SIGTERM, writes no settings file, or the screen is black.
The screenshot is saved as `game/smoke.png`. Extra game options go in `MC2_SMOKE_ARGS`, e.g. for the SDL3 GPU backend:

```bash
MC2_SMOKE_ARGS="-renderer gpu" scripts/smoke_test.sh game mc2_01 60
```

Without a GPU, the SDL3 GPU backend uses Mesa's software Vulkan (lavapipe): `sudo apt-get install mesa-vulkan-drivers vulkan-validationlayers`.

## Screenshot comparison tests (deterministic mode)

Besides the comparison, `PIXEL_CHECKS` in `scripts/run_screenshot_tests.py` checks single pixels of colours the project draws itself (ARGB through the untextured `gos_vertex` path): a red/blue swap fails even under `--update`.


The tests run in an 800×600 Xvfb screen with `-windowed`, each game run with its own fresh user folder seeded with the low quality preset (`minprefs.cfg`, which the golden images were made with), so the runs go side by side (`--jobs`, default all CPUs; `run_e2e.py` gives each screenshot job two) and none sees what another left behind. `tests/golden/manifest.txt` lists 20 golden images: 3 frames each from 4 missions, the main menu, campaign selection, the Solo Mission screen,
a paused mission, the main menu with the example mod / modpack, and the co-op room's tutorial question and first card. A row may start with `NAME=value` environment variables for its run; the tutorial rows host a room with `MC2_TEST_LAN_ADDRESS` fixing the address line. Run and compare:

```bash
sudo apt-get install python3-pil python3-numpy
```

```bash
scripts/run_screenshot_tests.py game shots
```

A pixel counts as "different" when any channel differs by more than 8/255; a test fails at 0.5% different pixels and writes a heat map to `shots/diff/`. Spots too small for that limit are checked by single pixels (`PIXEL_CHECKS` in the script).
The golden images come from the OpenGL backend; the SDL3 GPU backend compares against the same set (`--renderer gpu`; `--gpu-validation` enables the Vulkan validation layers and fails on any validation message in the log).
Measured on lavapipe, the two backends differ by 0% on menus and UI and at most 0.25% on mission frames (rasterization differences at 3D model edges), so the threshold stays at 0.5%.
After an intentional visual change (e.g. a shader edit), regenerate the golden images with `--update` and commit them.
`scripts/compare_screenshots.py` compares two images or two folders on their own.

Each language pack has its own images of the screens with the most text: main menu, campaign selection, pilot review, mission selection, briefing, 'Mech bay, pilots, solo mission, the mission HUD, the pause menu and a tutorial card. The rows are in `tests/golden/l10n/manifest.txt` (no language named there) and the images in `tests/golden/l10n/<code>/`; `--language <code>` plays them with `MC2_LANGUAGE` (without marks, as players see them), and `run_e2e.py` adds a `shots-<code>` job for every pack in the game directory. A new pack makes its images with `--language <code> --update`. The images depend on the font the pack was built from (`[build] font` in `language.ini`; CI installs `fonts-noto-cjk`).

## UI flow tests (walk through every screen)

```bash
scripts/run_flow_tests.py game --renderer gl          # all flows
scripts/run_flow_tests.py game --only pause_menu      # only the named flow
```

Flows run in parallel (`--jobs`, default the number of CPUs). A flow that uses another flow's saves starts once that flow is done.

Scripted mouse and keyboard input plays through every screen for real. Each flow has a timeout (300 seconds by default); running past it counts as a hang. The log must not contain STOP, FATAL, ASSERT, MSGBOX, Segmentation or a translated file name (`scripts/log_checks.py`). `--language <code>` plays every flow in that language pack with untranslated text marked (`MC2_L10N_MARK`); the log must say `language: <code>`. A flow can add environment variables and expected log lines per language (`by_language`); `MC2_TEST_SHOW_TEXT=<part>[|<part>...]` makes the game log the first drawn text containing each part (`=<text>`: exactly that text) as `[text] shown: ...`, which is how the mod text flows see the button text in each language; `MC2_TEST_MOD_FILES=1` logs `[mods] file: <path> from <mod>` the first time each mod file is opened (the starter kit flows check that every example is used). The user folder path deliberately contains upper-case letters and spaces, like the default `~/.local/share/MechCommander2`. A screenshot is taken every 300 frames and of the last frame (`--capture-every N` changes the step) and kept with the log in `<out>/<flow>/` to show where a flow went wrong.

| Flow | Steps and checks |
|---|---|
| `options` | Main menu → Options, switch through the four tabs, Accept; the resolution must not change |
| `encyclopedia` | The encyclopedia's six categories → Close |
| `exit` | Exit → Yes; the game must quit before the timeout |
| `campaign` | New campaign → first mission (won instantly with the debug key Ctrl+Alt+Shift+W) → debriefing → mission selection → briefing → 'Mech bay → pilots → launch mission two; a campaign save must be left behind |
| `load_game` | Load Game must list the save from `campaign`; loading it enters the logistics screens |
| `solo_mission` | Solo Mission must list completed missions; selecting one enters the briefing; buy a 'Mech, add it, give it a pilot, launch: the mission must hold exactly that one player unit (`[track]`) |
| `salvage` | Load the `campaign` save, win mission 2 (the first with salvage): the salvage screen (take a 'mech), the debriefing, a pilot promotion and Pilot Review; `After_Mission_mc2_02.fit` must be written |
| `salvage_list` | Mission 2 with two enemy 'Mechs disabled (debug keys): the salvage list has both; taking one costs its price and puts it in the storage (`[logistics]`) |
| `campaign_save` | From the `campaign` save: System → Save Game with a typed name, save again over an older save, cancel a third time, leave without the autosave, and load the named save |
| `campaign_variant` | From the `campaign` save: take a weapon out in the 'Mech lab, save the variant as `golf`, open the lab again, and leave with a save; `Autosave.fit` must hold the variant |
| `resolution_between` | From the `campaign` save: lose a mission, choose 1600x1200 in the System menu's options, and play the mission again at the new size |
| `mission_lost` | From the `campaign` save: lose the second mission, come back to its briefing, leave the mech lab by Accept with nothing changed, and drop again |
| `trade_and_drag` | From the `campaign` save's solo mission: buy, sell, deploy, take back, give and take a pilot, each by dragging and by the buttons; the `[logistics]` lines (stored, deployed, with a pilot) must come in that order |
| `pilot_killed` | A pilot with five wounds (test mod `tests/fixtures/mods_pilot`) is ordered to eject and dies; Pilot Review lists them (`[pilots] killed in action`) |
| `match_stats` | mc2_01: holding Tab shows the match stats panel and releasing it hides it (F12); Q switches the control panel tab |
| `debug_keys_off` | mc2_01: without `MC2_DEBUG_KEYS` (as players run the game) the in-mission save, load and win debug keys must do nothing |
| `quick_save` | With hotkeys: Quick Load before any save exists (the mouse must not stay locked), then Quick Save and Quick Load; the log must contain `Saved game` / `Loaded game` |
| `mech_designs` | Title menu → 'Mech Designs: modify the Atlas, save the design as "test", Back; `designs/test.var` must exist in the user folder |
| `mech_designs_again` | After `mech_designs`, 'Mech Designs a second time (its data is a new copy; the parts list used to keep the old one and crash): a part removed and another dragged in, the same with Add, the design deleted from the save dialog (`"absent_files"`: `designs/test.var` is gone), everything else cancelled |
| `mech_swap` | Title menu → 'Mech Designs → Atlas: drag the ER laser onto the LRM rack; the two must trade places (log `mech lab: swapped`) |
| `pause_menu` | Box-select units, then use the pause menu: Quick Save, Quick Load, Options → Accept, Exit → Yes |
| `old_campaign_save` | Load Game with the campaign save of every release in `tests/saves`; the log must show the format, 3 'mechs and 80000 C-Bills and nothing left out |
| `old_quick_save` | Quick Load of the 0.1.0 quick save; must print `Loaded game` |
| `foreign_quick_save` | Quick Load of a quick save with another build's stamp; must be refused with a message, no `Loaded game`, the mission goes on |
| `update_notice` | A newer release (9.9.9) on a local server (`MC2_UPDATE_URL`): the main menu shows the notice, clicking it opens the update dialog, Later closes it (log `[update] dialog 1 ...`) |
| `update_install` | The same notice in a tar.gz install layout (`usr/bin/mc2`, `usr/share/mechcommander2`): Download, the package is checked against `SHA256SUMS.txt`, Install replaces the files (the old ones kept as `.mc2old`) and would restart the game (`MC2_TEST_NO_RELAUNCH`) |
| `update_options` | The same update from the button in Options > Gameplay: it downloads at once, the main menu then offers to install it |
| `update_bad_package` | A package that does not match `SHA256SUMS.txt`: the failure dialog, no install, the files stay as they were |
| `mp_mode` | Host a room alone, open the room's game mode list and pick co-op (F13): the room loads the first co-op map, and LOAD MAP lists only co-op maps (one heading) |
| `ui_skin_files` | A mod brings interface pictures (F18), three of its files broken: each is refused with its reason in the log and the game goes on; the good one is used |
| `mp_player_prefs` | Host a room alone and open Player Preferences: rename the player (the last digits typed on the keypad: none with Num Lock off, digits with it on), type a unit name, pick base and stripe colours and an insignia, Accept; `options.cfg` must hold the new names, colours and insignia. Opened again, its Main Menu button opens the system menu |
| `mp_player_prefs_ime` | The player name typed with keys plus an input method (script `text`): Chinese is added, a commit that does not fit whole is refused, `options.cfg` holds the UTF-8 name |
| `mission_commands` | mc2_01: box-select, move, run, the three command tabs, guard, a minimap click, arrow-key scrolling and stop; the tracked units must move (`MC2_TRACK_UNITS`) |
| `save_in_action` | Quick Save in mc2_01 while a minelayer works and an air strike is on its way, then Quick Load: every unit is back where it was with its armor, the minelayer goes on with the mines it had left, the strike hits and a mine goes off |
| `save_transport` | mc2_01: Quick Save while the transport brings a minelayer, Quick Load after the drop: it goes on from where it was, so the vehicle arrives at the same second |
| `save_transport_leaving` | The same after the drop: the transport is back in the air after the load and flies off; the vehicle does not come twice |
| `load_sky` | tut_01: the map's sky (the last of 21) is the same after Quick Save and Quick Load |
| `load_borrowed_ground` | Quick load on a map that borrows its ground texture from another one (mc2_m02a): the ground keeps it |
| `rain_mission` | mc2_10 with non-weapon effects on (`"prefs"` overrides a line of the copied `minprefs.cfg`): the rain runs (log `[weather] active: rain level 3.0`), then Quick Save and Quick Load |
| `objective_types` | A mission made by `scripts/test_mods.py` whose eight objectives use every condition and action (destroy, capture, dead or fled, move, guard, areas, flags, timers); saved and loaded, then won (`[objective] All: done`) |
| `script_functions` | mc2_01 and a pilot with scripts made by `scripts/test_mods.py` that call every script function with sensible and with wrong values; a sensor strike in the log shows that all calls are through |
| `gate_destroyed` | mc2_06: an air strike takes down a gate of the player's base; after Quick Save and Quick Load it is still down (a second strike cannot destroy it again) |
| `hotkeys` | mc2_01 with the lance selected: the F1 hotkey list, Tab, compass, objectives, camera keys, zoom, guard, power down and up, run, jump, info, nav marker, force groups, hold, force fire, attack ranges, fire from position, aimed shot, eject cursor; the tracked units must get the guard, power down, power up and attack point orders. Every flow fails on `input script: unknown key`, so a misspelt key cannot pass unnoticed |
| `group_speed` | mc2_01: the whole lance runs to one point; the Werewolf (runs faster) is capped at the Bushwackers' speed (`cap` in `[track]`) and moves as fast as they do |
| `group_speed_alone` | The same run with only the Werewolf selected: no cap, and it runs faster than in `group_speed` |
| `gamepad` | Gamepad only (input script `pad`, `padaxis`): from the main menu into the first campaign mission, select the lance (RB), move, guard (d-pad up), force fire (d-pad left), scroll and zoom, pause and resume (Back), the menu (Start) and abort; the tracked units must move and get the guard and attack point orders |
| `gamepad_options` | Options > Hotkeys: gamepad off and the cursor speed one step up, Accept; `options.cfg` must hold `UseGamepad = FALSE` and `GamepadCursorSpeed = 150` |
| `options_default` | Options: the Default button takes back a changed hotkey (Hotkeys tab), then unlimited ammo and the difficulty (Gameplay tab); Veteran picked after it stays in `options.cfg` |
| `mp_direct_ip_nobody` | Internet (Direct TCP/IP) with nobody at the address: the search gives up after 20 seconds with a dialog. Then `mc2 -genmap` writes a map's files and refuses a bad seed |
| `rejoin_failed`, `rejoin_declined` | A LAN game's rejoin ticket whose host is gone: the main menu offers to go back in; Yes tries for a minute and tells that it failed, No forgets the ticket |
| `hotkey_change` | Options > Hotkeys: Control + Y for one command, then for a second one (the question, Yes: the first gets its default back), Y for a third; `options.cfg` must hold the three keys |
| `support_repair` | mc2_01: a lance mech is damaged with the debug key Alt+6 (the unit under the cursor), the support palette's repair truck flies in (log `[support] vehicle 182 called` / `arrived`) and, selected, gets the repair order on that mech (`TACTICAL_ORDER_REFIT` in `[track]`) |
| `support_recovery` | mc2_01: a lance mech is disabled with Alt+0, the recovery team's Karnov picks it up and a new pilot takes it over (log `[support] vehicle 147 called`, `[support] mech recovered`) |
| `airstrike` | mc2_01 support palette: an air strike and a sensor probe on terrain the lance cannot see yet (the air strike falls back to the small, scattered one); log `[artillery] ... called` and `[artillery] strike hit` |
| `support_units` | mc2_01 support palette: fixed artillery, scout 'copter and minelayer flown in one after another (log `[support] vehicle 415 / 393 / 120 called`, `arrived`), then an air strike the lance can see (log `[artillery] large strike called`) |
| `minelayer` | mc2_01: a minelayer lays mines on its way (V and a click; log `[mine] laid`), a 'Mech sent across them sets one off (`[mine] unit of team 0 set one off`) and loses armor (`[track]`) |
| `fixed_artillery` | mc2_01: the artillery piece gets an attack point order (V and a click) and the 'Mech standing there loses armor |
| `right_button_orders` | mc2_01 with the default mouse buttons (left selects, right orders; the test user folder has the other scheme): jump, move, eject a pilot, large strike and sensor probe by key, a right click on the minimap |
| `info_window` | mc2_01: the unit info window at the bottom left scrolls by its buttons, a click under the thumb and dragging the thumb; Shift+Q and Q change the tab; a unit is damaged and repaired (debug keys); the Info command is given up with a click on the ground. The screenshot test `info_window` checks what it lists |
| `unit_bar` | mc2_01: the bar of units at the bottom: click selects, Shift adds, right click takes the camera to the unit, a double click selects its whole group; the move order must reach exactly that group |
| `called_shots` | mc2_17 with the default mouse buttons: attack orders at the arm, head and leg, at medium and short range, saving ammo, without pursuit; each must reach the units (`[track]` aim, range, type, pursue) |
| `camera_keys` | mc2_01: save camera views (Ctrl+F2 to F5), go back to them, scroll and turn with the arrows, zoom with the wheel (input script `wheel`) |
| `capture_building` | mc2_02: a right click on the resource building gives the capture order |
| `repair_bay` | mc2_06: a damaged 'Mech captures a repair bay, is sent into it and has its armor back |
| `memory_missions`, `memory_rooms` | Five campaign missions / six LAN rooms in a row, back to the main menu each time (`MC2_MEM_REPORT` prints the C allocator's live bytes there); after the first rounds the total must stay within 64 KB per round. GL renderer only: SDL's Vulkan backend grows its descriptor pools for a while |

`load_game` and `solo_mission` use the save left by `campaign`, so run them together with it or after it.

Bugs these flows caught (all fixed):

- The options screen's text wrapping looped forever on a long graphics card name.
- Accept on the options screen changed the resolution: SDL3 reports 24-bit color, the settings file stores 32, and with no match the list picked the first entry.
- The whole user folder path was lower-cased, so every save failed on Linux.
- The mouse was not restored after a failed load.
- Pause menu buttons ignored clicks: the "was that a drag" check used the previous click's state, which was never initialized. The first click after a box selection was always swallowed.
- Solo Mission dropped the mission's own lance instead of the bought one: the flag was never set.
- Accept in the pause menu's Options crashed in a mission started with `-mission`.
