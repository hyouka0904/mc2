# Mods and Mod Studio

A player turns mods on in Options > Mods and restarts. A modder makes them with the Mod Studio window or the `mc2mod` command line: copy game files into a mod, change them, check, package.

## Sub-features

- `mods-enable` ticks a mod, applies and asks to restart.
- `mods-loaded` shows the mod's changes from the next start on.
- `mods-pictures` gives the panels, buttons, bars and icons the port draws other pictures (`data/art/ui/`).
- `mods-make` creates a mod and copies a game file into it.
- `mods-check` reports what is wrong with a mod.
- `studio-open` shows a mod's file beside the game's own.
- `studio-language` follows the system language or the Language menu.

## How to get to it (user POV)

- In the game: Options > Mods.
- `mc2 -mods <dir>` or `mc2 -modpack <file>`.
- Mod Studio: `mc2modstudio` next to the game; on Windows also the start menu.
- `mc2mod <command>` in a terminal.

## Driving it with drive.py

Preconditions:

- `game/mods/starter_kit.mc2mod` exists (`drive.py setup` makes it with the game folder); it is off by default.

- **Turn a mod on or off.** Run `$V flow mods_tab`. Its user folder holds a blue and a red main menu mod. Frame 900 shows the blue one `OFF AFTER RESTART`, frame 2400 the question before the restart; `mods.cfg` has `blue_main_menu = off`.
- **See it after the restart.** Run `$V run mods-red-menu` after `mods_tab`: frame 600 is the main menu with red blocks at the top left and below the buttons. The flow `mods_after_restart` checks only the load order in the log and ends before the menu. `$V flow starter_kit` plays the kit: a `MOD STARTER KIT` sign, another font and the button `ENCYCLOPEDIA (MOD)`; `$V flow mod_text` has a mod that changes only texts.
- **Interface pictures.** Run `scripts/run_screenshot_tests.py game build/verify/skin --only ui_skin_ask ui_skin_card` and look at the two images: rounded blue panels and buttons instead of black boxes with orange lines. For your own pictures pass the mod with `--mods`; the log has one `[skin]` line per file it took or refused. Elements and file names: `doc/en/modding.md`, "Pictures for the interface".
- **Make a mod.** The four commands must exit 0 and `check` prints `ok:`:

  ```bash
  S=$PWD/build/verify/mod-studio; rm -rf "$S"; mkdir -p "$S"; T=build/out/tools
  $T/mc2mod/mc2mod new "$S/mods" demo "Demo"
  $T/mc2mod/mc2mod add game "$S/mods/demo" data/art/mcl_mm_1.tga
  $T/mc2mod/mc2mod check "$S/mods/demo"
  SDL_VIDEO_DRIVER=offscreen SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy MC2_USER_DIR="$S/User Data" \
    $T/mc2modstudio/mc2modstudio --game game --mods "$S/mods" --open demo --select data/art/mcl_mm_1.tga \
    --lang en --screenshot "$S/studio.png"
  ```

  `studio.png` shows the mod `demo`, its file, and `Original` beside `Mod`.
- **Your mod in the game.** Run `$V run options-language --name my-mod --mods build/verify/mod-studio/mods` or your own script with `--mods`; the log lists `1. demo 0.1.0` under `MODS: Load order`. Run it once without `--mods` under another name to compare.
- **Proof.** The `sheet.png` files, `mods.cfg`, `studio.png`.

## Gotchas

- `--screenshot` starts the studio, draws a few frames and quits; it takes no clicks. Tabs come from options: `--text en`, `--fx PPC_Hit --fx-time 0.4`. `--import FILE` puts the file in place of the one named by `--select`. For menu clicks use an Xvfb display and XTest.
- `--screenshot` ignores the last game and mod of the settings but follows the language: pass `--lang`.
- With `-mods` (`--mods`) or `-modpack` the Mods tab is read only, and only mods with `enabled = true` load.
- Mods whose files count as game part (stats, missions) must match between LAN players (`run_net_test.py --scenario gamemods`); pictures and sounds need not.
