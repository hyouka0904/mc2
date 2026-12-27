# Mod tools

[中文版](../zh-TW/modding-tools.md) ｜ [Back to Mods](modding.md)

The `mc2mod` command line tool, the visual Mod Studio (`mc2modstudio`), format conversion, and how to edit models and effects in outside programs such as Blender. Mod layout, load order and using mods in the game are in [Mods](modding.md).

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
| `new-from` | Copy a mod (folder or `.mc2mod`) as a new one with its own id, such as the [Mod Starter Kit](modding.md#mod-starter-kit): `mc2mod new-from mods <game>/mods/starter_kit.mc2mod my_mod "My Mod"` |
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

- **Left: mods.** Create (empty, or a copy of the [Mod Starter Kit](modding.md#mod-starter-kit)) or pick a mod and edit `mod.ini` in a form (name, version, required mods, conflicts). Before saving it checks the id, the version syntax, and whether required mods are installed in a matching version. Below are the mod's files; "Start the game with this mod" runs the game with only this mod (and the mods it needs).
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


## Editing in outside programs

These workflows were run end to end on 2026-12-27: the edit went into a mod, the mission was started with `-mods`, and the change showed in the game.

### Models (Blender)

1. Export:
   ```bash
   mc2mod model export data/tgl/bushwacker.tgl out --game <game>
   ```
2. In Blender, open `out/bushwacker.gltf` with File → Import → glTF 2.0. Keep the part names (weapons, effects, damage points and animations find parts by name); move, scale, edit vertices and change textures freely.
3. File → Export → glTF 2.0, as GLB or glTF. Ticking Custom Properties keeps the extras; without them the import still works, but centres, normals and similar values are recomputed.
4. Import into a mod and check it:
   ```bash
   mc2mod model import bushwacker.glb mods/my_mod --game <game> --as data/tgl/bushwacker.tgl
   ```
   ```bash
   mc2mod check mods/my_mod
   ```
   Edited textures are written into the mod too.
5. Try it: `mc2 -mods mods -mission mc2_01`.

Tested: the Bushwacker's torso and both arm guns scaled 1.6 times in Blender and the texture tinted red; both Bushwackers in the first mission changed, the Werewolf did not.

Limits: glTF only; a new model must keep the original part names; animations (`.agl`) are not converted; the Atlas, Bushwacker and others have a second `…rgbx.tga` that is not exported. More formats and replacing a whole model: `doc/en/backlog.md` F16.

### Weapon effects

Effects are not 3D models: their particle settings are in `data/effects/mc2.fx` (a gosFX binary file that no tool can edit yet, see `doc/en/backlog.md` F17). What you can change now:

| What | File | How |
|---|---|---|
| Effect textures (explosions, flames, smoke, missile trails, PPC, laser beam pattern) | `data/tgl/128/fx*.tga` (14 files) | `mc2mod texture export data/tgl/128/fx_ppc.tga fx_ppc.png --game <game>` to PNG, edit in any paint program, `texture import --like <original>` back |
| Laser beam colour and width | the beam entries in `data/objects/object2.pak` (`MiddleRGB`, `FrontRGB`, `BackRGB`, `BulgeWidth`, `TextureName` and more) | `mc2mod pak unpack`, edit as text, `pak pack` |
| Which effect a weapon uses | `data/objects/effects.csv` | edit directly |

Tested: the 14 effect textures recoloured green turned the hangar's explosion green; 12 lasers set to green and three times as wide drew wide green beams.

Note: changing lasers replaces the whole `object2.pak` (it holds every object's data), so two mods that both change it overwrite each other; it is also part of the game data that must match in LAN games.
