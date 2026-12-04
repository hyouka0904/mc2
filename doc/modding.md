# Mods / Modding / Modpacks

[中文版](modding.zh-TW.md) ｜ [Back to README](../README.md)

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

## The mc2mod tool

After building, it is at `build/out/tools/mc2mod/mc2mod`:

```bash
mc2mod new mods laser_rebalance "Laser Rebalance"
```

```bash
mc2mod validate mods/laser_rebalance
```

```bash
mc2mod list mods
```

```bash
mc2mod resolve mods --pack packs/hardcore/modpack.ini
```

```bash
mc2mod which mods data/objects/pilots.csv
```

```bash
mc2mod new-pack packs/hardcore/modpack.ini hardcore laser_rebalance=^1.2 core_tweaks
```

| Command | Description |
|---|---|
| `new` | Create a mod skeleton (`mod.ini`, `content/data/...`, README) |
| `new-from` | Copy a mod (folder or `.mc2mod`) as a new one with its own id, such as the [Mod Starter Kit](#mod-starter-kit): `mc2mod new-from mods <game>/mods/starter_kit.mc2mod my_mod "My Mod"` |
| `validate` | Check the manifest, that `content/` is not empty, and for file names that differ only in case |
| `list` | List installed mods |
| `resolve` | Show the load order, files provided by several mods, and all errors (exit code 1 on errors) |
| `which` | Show which mod finally provides a game file and what it overrides |
| `new-pack` | Write a modpack manifest |

## The visual mod tool mc2modstudio

`mc2modstudio` (Mod Studio) is installed with the game: tick "Mod Studio" in the Windows installer; the zip, the Linux tarball and macOS always include it. It creates, edits and packages mods without the command line.

| Platform | How to start it |
|---|---|
| Windows | Start menu "MechCommander 2 Mod Studio", or `mc2modstudio.exe` in the game folder |
| Linux tarball | `./mc2modstudio` in the extracted folder |
| Linux AppImage | `MechCommander2-…AppImage --modstudio` |
| macOS | "MechCommander 2 Mod Studio" in the dmg, next to `MechCommander 2.app` or in Applications |
| Own build | `build/out/tools/mc2modstudio/mc2modstudio --game <game folder>` |

The window has four parts:

- **Left: mods.** Create (empty, or a copy of the [Mod Starter Kit](#mod-starter-kit)) or pick a mod and edit `mod.ini` in a form (name, version, required mods, conflicts). Before saving it checks the id, the version syntax, and whether required mods are installed in a matching version. Below are the mod's files; "Start the game with this mod" runs the game with only this mod (and the mods it needs).
- **Middle: game files.** Every file of the game folder and its `.fst` archives, with search and a type filter. Green files are replaced or added by the mod.
- **Middle, "Game text" tab.** Every text of the game with its English original, the game's translation and the mod's version, in the language chosen at the top (English, the installed language packs and the languages the mod adds). Search finds names and texts. Pick a text, change it, and "Save into the mod" writes it to `localization/<language>/strings.txt`; the check under the box says at once whether the game can use it (placeholders, font names) and saving is refused when it cannot. "Use the game's text" removes the mod's version.
- **Right: the selected file.** "Add to mod" copies it to the right place under `content/`; then, by type:

| Type | What you can do |
|---|---|
| Textures, interface art (`.tga`, terrain `.txm`, `.bmp`) | Original and mod version side by side, zoom; export PNG, edit it in GIMP, Photoshop or Krita, import it (or drop it on the window). Sizes are checked (powers of two when the original has them), transparency too, and the original TGA layout is kept |
| Models (`.tgl`) | 3D preview (drag to rotate, wheel to zoom, textures, wireframe, joints) and the part list; export glTF for Blender and import the result. The import checks part names, triangle counts and textures and converts changed textures back to TGA |
| Text data (`.fit`, `.csv`, `.abl`, strings) | Edit and save into the mod. FIT lines that do not look like "type Name = value" are pointed out; CSV lines are compared column by column with the original; ABL block openings and endings are counted |
| Fonts (`.glyph`, `.bmp`) | Sample text drawn the way the game draws it; a new font from TTF/OTF, or extra characters (such as all Chinese characters of the game strings) added to the original font |
| Sounds (`.wav`) | Play the original and the mod version; import WAV, OGG, MP3 or FLAC, converted to 16-bit WAV with the original's channels and rate |
| Shaders (`shaders/*.vert`, `*.frag`) | Edit the source; "Save and build shaders" makes a complete `shaders/compiled` (SPIR-V, Metal) inside the tool and shows errors. `-renderer gl` uses the source directly |
| Packet files (`.pak`) | Unpack to files, replace some, pack back into the mod |

- **Bottom: messages.** Check results, errors and warnings.

The "Mod" menu has: Check, Build shaders, Package (.mc2mod), Open the mod folder, Start the game. Settings (game folder, mods folder, language) are kept in `modstudio.json` in the user folder; the default mods folder is `mods/` there. The interface is in English and Traditional Chinese ("View" menu); Chinese needs a Chinese system font (Microsoft JhengHei on Windows, PingFang on macOS, Noto Sans CJK on Linux).

### Versions and updates

The studio is built from the same source as the game and has the same version. When it starts it:

- compares the game version in the game folder with its own and warns when they differ (file checks may not match what that game does);
- checks GitHub for a newer release with the game's settings (including "receive test versions"). When there is one, a notice offers to start the game, whose main menu installs the update: game and studio update together;
- is an optional part in part updates: installs that have the studio get it updated, installs without it do not get it added.

### License

The original game data is under Microsoft's Shared Source license (`EULA.txt`): you may change it and distribute derived works, but the art only non-commercially, and no trademark rights are granted. "Package" adds the game's `EULA.txt` to the package. When you share a mod with original art (or art derived from it), keep that license with it and do not use it commercially.

## Conversion commands

`mc2mod` offers the studio's conversions on the command line, for batches and scripts:

| Command | What it does |
|---|---|
| `mc2mod check <mod> [mods]` | manifest, files and required mods |
| `mc2mod add <game> <mod> <game path>...` | copy game files (also from archives) into a mod |
| `mc2mod package <mod> <out.mc2mod> --game <game>` | mod package with the EULA |
| `mc2mod install <file.mc2mod> <mods>` | check a package and copy it into a mods folder |
| `mc2mod fst list\|extract` | list or extract game files |
| `mc2mod texture export\|import` | `.tga`, `.txm`, `.bmp` to and from PNG; `--like <original>` keeps its layout and checks sizes |
| `mc2mod texture export-dir\|import-dir` | whole folders |
| `mc2mod model info\|export\|import` | `.tgl` to and from glTF / GLB; `--game <game> --as data/tgl/<name>.tgl` writes into a mod |
| `mc2mod font bake\|extend\|preview` | font from TTF/OTF, characters added to a game font, preview image |
| `mc2mod sound convert\|info` | to the game's WAV; `--like <original>` keeps its channels and rate |
| `mc2mod pak unpack\|pack` | packet files |
| `mc2mod shaders build <mod> --game <game>` | the mod's `shaders/compiled` |

```bash
mc2mod model export data/tgl/atlas.tgl out --game ~/MechCommander2
```

```bash
mc2mod model import out/atlas.glb mods/my_atlas --game ~/MechCommander2 --as data/tgl/atlas.tgl
```

### Format notes

- **Textures**: the game's TGA files are uncompressed 24-bit, 32-bit or 8-bit grey, bottom-up or top-down. Conversion keeps these settings and the extra fields, so an unchanged image converts back to the same file. `.txm` terrain tiles are zlib-compressed 64x64 BGRA and keep their size.
- **Models**: a `.tgl` is a list of parts (nodes), each with a centre, a parent part, vertices, triangles and texture numbers. In glTF, z is negated (models face +Z in Blender) and every part is a glTF node with the same name. What glTF cannot hold (exact centres, render flags, face normals, vertex numbers) goes into `extras` and an `_MC2_VERTEX` attribute, so an unchanged model converts back to the same file (checked on all 2030 game models). Edited models get these values computed; tick "Custom Properties" when exporting from Blender to keep the extras. Keep the part names: weapons (`weapon_*`), effects (`smoke_*`, `jumpjet_*`, `dust_*`), damage points and animations (`.agl`) find parts by name. Animations are not converted and stay as they are.
- **`.ase` files**: when an `.ase` is on disk the game parses it on every start and tries to save the `.tgl` into the game folder, so ship the converted `.tgl`, not the `.ase` (the check warns).
- **Fonts**: `.glyph` holds the character metrics, `.bmp` the characters; the game uses the red channel as the mask. Extra characters (Chinese and so on) are in the `MCU1` table; adding to an existing font keeps its letters where they were, like the zh-TW patch.
- **Sounds**: the game plays PCM or MS-ADPCM WAV. Converted sounds are 16-bit PCM with the channels and rate of the file they replace.
- **Shaders**: a mod's `shaders/compiled` must be complete (`shaders.txt` names every program), so the studio compiles every program from the mod's sources first and the game's for the rest. Do not ship `dxil/`.

## Programming interface

- `GameOS/gameos/mods/mod_system.h` (namespace `mc2mod`): `Version` / `VersionReq`, `ModManifest`, `ModpackManifest`,
  `ModRegistry`, `resolveLoadOrder()`, `Overlay` (virtual file system), `describe()`, `createModSkeleton()`, `validateMod()`.
  It does not depend on the rest of the game, so tools and other programs can use it.
- `GameOS/gameos/mods/gos_mods.h`: the game-side interface `gos_ModsInit()`, `gos_ModResolvePath()`, `gos_ModsShutdown()`.
  `File::open()` and `fileExists()` in `mclib/file.cpp` ask the overlay before reading, so any data read through the game's file layer can be replaced by a mod.

## Examples

`examples/mods/` has two example mods; both replace the main menu background `data/art/mcl_mm_1.tga` (originally inside `art.fst`):
`red_main_menu` (red) and `blue_main_menu` (blue, `priority = 5`). With both enabled, blue wins;
`examples/modpacks/red_menu_pack` overrides that with `[priority]` so red wins.

```bash
./mc2 -mods ../examples/mods
```

```bash
./mc2 -mods ../examples/mods -modpack ../examples/modpacks/red_menu_pack/modpack.ini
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
