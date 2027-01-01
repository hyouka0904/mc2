# Mods / Modding / Modpacks

[中文版](../zh-TW/modding.md) ｜ [Back to README](../../README.md)

| Term | Meaning in this project |
|---|---|
| **Mod** | A folder: `mod.ini` (description) + `content/` (files). `content/` mirrors the game directory; its files **replace** game files (including files packed in `.fst` archives) or **add** new ones. |
| **Modding** | Creating, checking and debugging mods with the `mc2mod` tool, or using the `mods/mod_system.h` API from code. |
| **Modpack** | A `modpack.ini` listing which mods to enable and which versions they need. It can override priorities and can ship its own mods in a `mods/` folder next to it. |

## What you can change

Almost all of MechCommander 2's content is data files, so mods can change or add:

| Content | Path (under `content/`) |
|---|---|
| Stats for 'Mechs, vehicles, weapons, pilots (items) | `data/objects/*.csv`, `*.fit` |
| Missions and maps (a new mission can be started with `-mission <name>`) | `data/missions/`, `data/terrain/` |
| Game logic and AI (ABL scripts) | `data/missions/*.abl`, `data/missions/warriors/` and others |
| UI layouts and images | `data/art/*.fit`, `*.tga` |
| Panels, buttons, cards, bars and icons this port added (see [Pictures for the interface](#interface-pictures)) | `data/art/ui/<element>.tga`, `.fit` |
| 3D models ('Mechs, vehicles, buildings; export to glTF, FBX, OBJ or Collada and edit in Blender and others, see [tools](modding-tools.md#editing-in-outside-programs)) | `data/tgl/*.tgl` |
| Movement of models (walk, run, fall, doors, turrets; see [tools](modding-tools.md#animations)) | `data/tgl/*.agl` |
| Weapon effects and explosions, one file per effect, and how each weapon's beam or shot looks (see [tools](modding-tools.md#weapon-effects)) | `data/effects/<name>.fx`, `data/effects/weapon_<row>.fit`; effect textures `data/tgl/128/fx*.tga` |
| Sounds, streamed music and voice | `data/sound/` |
| Fonts (`.glyph` metrics + `.bmp` glyph image, replace both) | `assets/graphics/`; Traditional Chinese fonts in `localization/zh-TW/fonts/` |
| Shaders (default GPU renderer) | `shaders/compiled/`: edit the GLSL in `shaders/`, compile with `scripts/build_shaders.py <source dir> <out dir>` and put its `shaders.txt`, `spirv/` (Windows, Linux) and `msl/` (macOS) here; leave out `dxil/` (releases do not use D3D12) |
| Shaders (`-renderer gl`) | `shaders/*.vert`, `*.frag`, `shaders/include/` (compiled at run time, ship the source) |
| Game text: buttons, briefings, unit names (see [Game text](#game-text)) | `localization/<language>/strings.txt` |
| A new language | `localization/<code>/language.ini`, `strings.txt`, `fonts/` |

File names are case-insensitive (the game lower-cases names before opening), and `\` and `/` are treated the same.

## Mod layout

```
mods/
└── laser_rebalance/
    ├── mod.ini
    └── content/
        └── data/objects/...
```

```ini
[mod]
id = laser_rebalance          ; lower-case letters, digits, _ . -; must be unique
name = Laser Rebalance
name.zh-TW = 雷射平衡          ; optional: the name (and description.<code>) shown in that language
version = 1.2.0
author = Your Name
description = Rebalances laser weapons
priority = 0                  ; higher loads later; for the same file the later mod wins
enabled = true                ; enabled when no modpack is used

[dependencies]                ; mods that must be present, with version requirements
core_tweaks = ^1.0

[optional]                    ; only affect load order when present
fancy_ui = >=2.0

[conflicts]                   ; mods (and versions) that cannot be used together
old_lasers = *
```

Version requirements: `*`, `1.2.3` (exactly), `>=1.0`, `>1.0`, `<=2`, `<2`, `^1.2` (≥1.2.0 and <2.0.0),
`~1.2` (≥1.2.0 and <1.3.0); join several with commas for "and": `>=1.0, <1.5`.

<a id="interface-pictures"></a>
## Pictures for the interface

The panels, buttons, cards, bars and icons this port added are drawn by the program, in the plain colours of the original screens. Each of them can take a picture instead. Put the files in the game folder, or in a mod's `content/`; no list has to be edited, and several mods can each bring some of them:

| File | What it does |
|---|---|
| `data/art/ui/<element>.tga` | The element's picture, 24 or 32 bit TGA (32 bit has transparency), any size up to 4096. It replaces the fill and the border |
| `data/art/ui/<element>.fit` | Optional: colours and how the picture is cut |

A picture is cut in nine: the corners keep their size, the edges stretch one way and the middle both ways, so one picture fits a box of any size. Without a `.fit` a third of the picture on each side belongs to the edges. Icons are not cut, they are scaled as a whole. The `.fit` file, every line optional:

```ini
FITini

[Skin]
ul Fill = 0xff101820
ul Border = 0xff80c0ff
ul Text = 0xffffffff
f MarginLeft = 22.0
f MarginTop = 22.0
f MarginRight = 22.0
f MarginBottom = 22.0
f Scale = 0.5

FITend
```

- `Fill`, `Border`, `Text`: colours as `0xAARRGGBB` (alpha, red, green, blue). `Fill` and `Border` show only without a picture. `Text` is the main text; names and warnings in special colours keep theirs.
- `Margin...`: pixels of the picture that belong to that edge.
- `Scale`: screen pixels per picture pixel. The screens are laid out for 800×600 and stretched to the window, so draw pictures in double or triple size and write `0.5` or `0.3333`: they stay sharp in a big window.

An element without a picture takes the one of its family (and how it is cut, never its colours): `panel.tga` alone changes every panel, `button.tga` every button state. Give the hovered and disabled state their own pictures so that players can tell them apart. "Tinted" pictures are multiplied with the colour of a side or player: paint them white and grey.

The log lists every file it took as `[skin] ...`, and says why when a picture cannot be used. Files are read when the element first shows: restart the game to see a change.

| Element | Where | Family |
|---|---|---|
| `button`, `button_hover`, `button_disabled` | Text buttons: Options, tutorial, the questions before a mission | `button` |
| `checkbox`, `checkbox_disabled`, `tick`, `tick_disabled` | Check box and its tick in Options > Mods | `checkbox`, `tick` |
| `mod_list`, `mod_list_chosen` | The list there, and its chosen row |  |
| `dropdown`, `dropdown_hover`, `dropdown_disabled` | Mode box of the multiplayer room | `dropdown` |
| `dropdown_list`, `dropdown_row_hover` | Its open list, and the row under the pointer |  |
| `filter`, `filter_hover` | Mode filter under the LAN room list | `dropdown`, `filter` |
| `chat_target`, `chat_target_chosen` | Rows of the box that says who gets a chat message |  |
| `panel` | Family picture only: every box below that has the family `panel` |  |
| `system_menu` | System menu of the multiplayer screens | `panel` |
| `question` | Question with buttons ("see the tutorial?") | `panel` |
| `tutorial_card`, `mission_card` | Tutorial cards in the room, and in a mission | `panel` |
| `tutorial_frame` | Frame around what a tutorial card is about; leave the middle clear |  |
| `tooltip`, `address_list` | Name of a room button under the pointer; the computer's addresses | `panel` |
| `design_hint`, `loadout` | Empty design area in 'Mech Designs; a player's loadout in the room | `panel` |
| `stats_panel`, `score_panel` | Match stats (hold Tab); score of the two sides in versus | `panel` |
| `score_bar`, `share_bar`, `bar_fill` | Empty bar in versus and on the results screen; the filled part of every bar (tinted) | `score_bar` |
| `score_point` | Box of a capture point (tinted) |  |
| `shop_item`, `shop_item_hover`, `shop_item_chosen`, `shop_item_locked` | Offers in the shop of a roguelike run; the frame in the tier's colour is drawn over them | `shop_item` |
| `results_panel`, `results_won`, `results_lost` | Results of the new modes: background, banner of a won and a lost mission |  |
| `results_card`, `results_award`, `results_row`, `results_row_odd` | A player's card, its award, and its rows of numbers | `panel`, `results_row` |
| `icon_kills`, `icon_mech_kills`, `icon_losses`, `icon_damage_dealt`, `icon_damage_taken` | Statistics (tinted; 11×11 pixels and multiples) |  |
| `icon_arrow_down`, `icon_arrow_up` | Arrow of a drop-down box (8×4 pixels) |  |
| `icon_supply_crate` | Supply crate on the map (18×18, in big windows 28×28) |  |

The boxes keep their place and size. Original screens have their own layouts and pictures (`data/art/*.fit`, `*.tga`), and the original game's own code-drawn parts (health bars, unit information) take no pictures.

## Game text

A mod changes any text of the game with `content/localization/<language>/strings.txt`, one line per text it changes:

```
IDS_MM_EXIT	LEAVE BASE
IDS_MM_LOAD_HELP	Load a saved mission.\nOr keep fighting.
```

- The name (`IDS_...`) and the text are separated by one tab; `\n` is a line break. Lines starting with `#` are comments. Only list the texts the mod changes.
- `<language>` is `en` for English or the code of a language pack (`zh-TW`). Each language is changed on its own: a mod's English text is shown in another language only where that language has no text of its own.
- With several mods the one that loads later wins, text by text (see [Load order](#load-order)); two mods can change different texts of the same language.
- The game checks every line against the original English text and skips (and writes to the log, `[mods] text skipped:`) a line that would break the game: an unknown name, printf placeholders (`%d`, `%s`, ...) other than the original's, in the same order, or a font file name (`AgencyFB11.d3f`) changed into anything but another file name. Text never names a file: the game names files in English.
- The names and English texts are in `res/strings/strings.res.cpp` of the source, or in Mod Studio's "Game text" tab. `mc2mod check` and `mc2mod validate` make the same checks.

A whole new language: put `localization/<code>/language.ini` (`[language]` `code`, `name`, `english_name`; see `GameOS/include/gos_language.h`), `strings.txt` with every text, and `fonts/` with the game's fonts holding the language's characters (`scripts/build_language_pack.py` makes them) into the mod. The language then appears in Options; texts it does not translate stay English.

## Load order

1. A mod always loads **after** the mods it depends on (an installed dependency that was not selected is added automatically).
2. Otherwise mods load by `priority`, lowest first, then by id alphabetically.
3. When several mods provide the same file, **the last one loaded wins**.
4. On a missing dependency, version mismatch, conflict or dependency cycle, the game lists the reasons and exits with code 3 rather than running with a broken setup.

## Modpacks

```ini
[modpack]
id = hardcore
name = Hardcore Pack
version = 1.0.0

[mods]                        ; mods to enable = version requirement (only these are enabled)
laser_rebalance = ^1.2
core_tweaks = *

[priority]                    ; optional: override individual mod priorities
laser_rebalance = 50
```

If the modpack folder has a `mods/` subfolder, the mods in it take precedence over mods with the same id in the global mod folder.

## Using mods in the game

| How | Effect |
|---|---|
| Put a mod into `mods/` in the user folder | Used at the next start when it is on: a `.mc2mod` package as downloaded, or a mod folder |
| A `mods/` folder in the game directory | Also scanned; a mod in the user folder with the same id wins |
| `./mc2 -mods <folder>` | Use only the enabled mods in that folder (folders and packages) |
| `./mc2 -mods <folder> -modpack <modpack.ini>` | Use only the mods listed in the modpack |

The user folder is where saves are: `%APPDATA%\MechCommander2` on Windows, `~/.local/share/MechCommander2` on Linux, `~/Library/Application Support/MechCommander2` on macOS. The game creates `mods/` there at start.

**Options > Mods** lists the installed mods with a check box each (name, version, author, description, and why a mod cannot be used). Ticking a mod that needs another ticks that one too; unticking a mod unticks the mods that need it. Apply asks to restart the game: Yes saves the choice and restarts, No goes back to the tab and keeps the ticks. Leaving Options (Accept or Cancel) with ticks that differ from the saved choice asks first: Go back, or Discard the changes. The tab cannot change mods chosen with `-mods` / `-modpack`, and is not available during a mission. LAN games: see below.

Which mods are on is kept in `mods.cfg` next to it (`id = on` / `off`); a mod not listed there uses `enabled` of its `mod.ini`. A mod that cannot be used (a damaged or unsafe package, a missing dependency, a conflict) is reported and skipped, and the game still starts. With `-mods` or `-modpack` the game uses exactly what you asked for and stops when something is wrong.

With mods active, the game prints the load order and the list of overridden files on stderr, in lines starting with `MODS:`.

### LAN games: client part and game part

The files of a mod fall into two parts, decided from their game paths alone (nothing to set in `mod.ini`):

- **Client part**: only changes what a player sees or hears — textures and UI art (`data/art` pictures and layouts, `data/textures`), models and animations (`data/tgl` `.tgl/.ase/.agl` and their textures), sounds and music (`data/sound`, `.pak` files there included), movies, fonts (`assets/`, `data/fonts`), shaders, effects, cameras, insignia and `localization/` texts.
- **Game part**: changes how the game plays — `data/objects` (unit and weapon tables), missions, maps and terrain, the campaign, ABL scripts anywhere, data tables in `data/art` (`buildings.csv`), model settings (`data/tgl/*.ini`), and every file the rules do not know (strict). A `.fst` archive counts by its entries; a `.pak` by its own path.

In a LAN game only the game part has to match. The room list marks a room whose host's game part differs "(OTHER GAME MODS)"; you can still join, the chat says which game mods the host and you use, every player is told who differs, and the host cannot start until everyone matches (clicking Start says why). Mods that only have a client part never matter: each player keeps their own. `mc2mod validate` lists each file's part and why, `mc2mod list` counts them, and Mod Studio marks each file [client] or [game]. Single player is not affected.

### Mod packages (.mc2mod)

A package is a zip with one mod: `<id>/mod.ini` and `<id>/content/...` (`mc2mod package` and Mod Studio write this), or `mod.ini` and `content/` at the top. The game does not unpack it into the mods folder: it checks the package and unpacks it into `mods-cache/` in the user folder, again only when the file changes. A package is refused (and listed with the reason) when it is not a readable zip, has encrypted entries, names that leave the mod folder (`..`, absolute paths, drive letters, backslashes), names that differ only in case, more than one `mod.ini`, data that unpacks to more than its stated size, or more than 2 GB in total. In one folder, a mod folder wins over a package with the same id, so authors can test their folder while the package is installed.

## Tools

The `mc2mod` command line tool to create, check and package mods, the visual Mod Studio, conversion of textures, models, fonts, sounds and shaders, and tested workflows with outside programs such as Blender are in [Mod tools](modding-tools.md).

## Programming interface

- `GameOS/gameos/mods/mod_system.h` (namespace `mc2mod`): `Version` / `VersionReq`, `ModManifest`, `ModpackManifest`,
  `ModRegistry`, `resolveLoadOrder()`, `Overlay` (virtual file system), `describe()`, `createModSkeleton()`, `validateMod()`.
  It does not depend on the rest of the game, so tools and other programs can use it.
- `GameOS/gameos/mods/gos_mods.h`: the game-side interface `gos_ModsInit()`, `gos_ModResolvePath()`, `gos_ModsShutdown()`.
  `File::open()` and `fileExists()` in `mclib/file.cpp` ask the overlay before reading, so any data read through the game's file layer can be replaced by a mod.

## Examples

`examples/mods/` has small example mods. Two replace the main menu background `data/art/mcl_mm_1.tga` (originally inside `art.fst`):
`red_main_menu` (red) and `blue_main_menu` (blue, `priority = 5`). With both enabled, blue wins;
`examples/modpacks/red_menu_pack` overrides that with `[priority]` so red wins.

```bash
./mc2 -mods ../examples/mods
```

```bash
./mc2 -mods ../examples/mods -modpack ../examples/modpacks/red_menu_pack/modpack.ini
```

`ui_skin` gives the panels and buttons this port added [pictures](#interface-pictures) in double size, with a family picture, one per button state and their `.fit` files (`scripts/make_ui_skin_example.py` draws them). It is off by default; its modpack turns it on:

```bash
./mc2 -mods ../examples/mods -modpack ../examples/modpacks/ui_skin_pack/modpack.ini
```

## Mod Starter Kit

The game ships a sample mod, **Mod Starter Kit** (`mods/starter_kit.mc2mod` in the game folder, id `starter_kit`, off by default). It has one small, visible example of each kind of change, and its `guide/` folder says for each one which file changed, how to make the change and how to see it:

| Example | File | What you see |
|---|---|---|
| Texture | `data/art/mcl_mm_1.tga` | "MOD STARTER KIT" stamp at the bottom of the main menu |
| Text | `localization/en`, `zh-TW/strings.txt` | ENCYCLOPEDIA button reads "ENCYCLOPEDIA (MOD)" / 「百科全書（Mod）」 |
| Unit stats | `data/objects/compbas.csv` | ER Laser damage 2.5 → 9.9 in the 'Mech lab (and its help line, a text) |
| Music | `data/sound/music27.wav` | The main menu music is a short tune |
| Packet file | `data/sound/support.pak` | Packet 0 (a support sound) is a beep |
| Font | `assets/graphics/agencyfb17.*` | Main menu buttons in bold (English; Traditional Chinese uses the language pack's fonts) |

To try it: Options, Mods tab, tick "Mod Starter Kit", Apply and restart. To learn from it: in Mod Studio choose New mod, "Copy of the Mod Starter Kit"; the copy is your own mod (new id, on) to change. Its source is `examples/mods/starter_kit/`; `scripts/make_starter_kit.py <game folder>` makes its changed files again from the original game files, and `scripts/prepare_game_dir.sh` packages it into the game folder. The stats change makes it an authoritative mod: in a LAN game every player needs it.

## Tests

| Test | What it covers |
|---|---|
| `unit_mods` | 18 cases: versions and requirements, INI parsing, manifest error reporting, modpacks, dependency ordering, automatically added dependencies, missing dependency / version mismatch / cycle / conflict, optional dependencies, overlay and case handling, skeleton and validation, game-side hooks |
| `tool_mc2mod` | Runs the whole workflow through `mc2mod` (create → add content → validate → add dependency → resolve → which → broken modpack) and checks the examples |
| `tool_mc2mod`, `tool_modstudio` (starter kit) | The kit is valid and has every example; `new-from` and Mod Studio's `--new-from-kit` make a working copy |
| Flows `starter_kit`, `starter_kit_stats`, `starter_kit_off` | With the kit on (`mods.cfg`), all six files are opened (`MC2_TEST_MOD_FILES`), its text shows in both languages and the 'Mech lab shows 9.9; installed but off, nothing of it is used |
| Screenshot tests `main_menu_mods` / `main_menu_modpack` | Start the game with the example mod and modpack and check that the menu background turns blue and red respectively |
| Screenshot tests `ui_skin_ask` / `ui_skin_card`, flow `ui_skin_files`, ctest `ui_skin_docs` | Panels and buttons take the pictures of `ui_skin`; broken picture files are refused; the element tables above match the code |
