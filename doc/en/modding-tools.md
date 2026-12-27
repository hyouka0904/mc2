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
- **Middle, "Effects" tab.** Every weapon and explosion effect and the weapons that use it, played in the preview on the right (pause, time, background, flying speed). Export one to a folder and edit it with the preview following, make one from pictures, and set each weapon's effects, beam and shot (see [Weapon effects](#weapon-effects)).
- **Right: the selected file.** "Add to mod" copies it to the right place under `content/`; then, by type:

| Type | What you can do |
|---|---|
| Textures, interface art (`.tga`, terrain `.txm`, `.bmp`) | Original and mod version side by side, zoom; export PNG, TGA, PSD or BMP, edit it in GIMP, Photoshop or Krita, import PNG, PSD, TGA, JPEG, WebP, DDS, GIF or BMP (or drop it on the window). Sizes the game cannot use are changed and reported, transparency is checked, and the original TGA layout is kept |
| Models (`.tgl`) | 3D preview (drag to rotate, wheel to zoom, textures, wireframe, joints), its animations played on it, and the part list; export as glTF, GLB, FBX, OBJ or Collada and import those and 3DS, X, PLY and STL. When part names differ or something looks wrong, the import shows the result first, with a list of the original's parts to choose from the file's, and buttons to fit the size, turn it and fill in missing parts |
| Animations (`.agl`) | Played on their model with a frame slider; export with the model as glTF, GLB or FBX, import the changed file |
| Text data (`.fit`, `.csv`, `.abl`, strings) | Edit and save into the mod. FIT lines that do not look like "type Name = value" are pointed out; CSV lines are compared column by column with the original; ABL block openings and endings are counted |
| Fonts (`.glyph`, `.bmp`) | Sample text drawn the way the game draws it; a new font from TTF/OTF, or extra characters (such as all Chinese characters of the game strings) added to the original font |
| Sounds (`.wav`) | Play the original and the mod version; import WAV, OGG, MP3 or FLAC, converted to 16-bit WAV with the original's channels and rate |
| Shaders (`shaders/*.vert`, `*.frag`) | Edit the source; "Save and build shaders" makes a complete `shaders/compiled` (SPIR-V, Metal) inside the tool and shows errors. `-renderer gl` uses the source directly |
| Packet files (`.pak`) | Unpack to files, replace some, pack back into the mod |

- **Bottom: messages.** Check results, errors and warnings.

The "Mod" menu has: Check, Build shaders, Package (.mc2mod), Open the mod folder, Start the game. Settings (game folder, mods folder, language) are kept in `modstudio.json` in the user folder; the default mods folder is `mods/` there. The interface is in English and Traditional Chinese. It follows the first language of the system: Chinese shows Traditional Chinese, every other language English. The "Language / 語言" menu chooses one of them or "Same as the system"; `--lang auto|en|zh-TW` does so for one start. Chinese needs a Chinese system font (Microsoft JhengHei on Windows, PingFang on macOS, Noto Sans CJK on Linux).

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
| `mc2mod texture export\|import` | `.tga`, `.txm`, `.bmp` to PNG, TGA, PSD or BMP, and any common picture back; `--like <original>` keeps its layout, sizes are adjusted (`--keep-size` refuses instead) |
| `mc2mod texture export-dir\|import-dir` | whole folders |
| `mc2mod model info\|formats\|export\|import` | `.tgl` to and from glTF, GLB, FBX, OBJ, DAE (and from 3DS, X, PLY, STL); `--game <game> --as data/tgl/<name>.tgl` writes into a mod |
| `mc2mod anim info\|export\|import` | `.agl` to and from an animated glTF, GLB or FBX of its model |
| `mc2mod fx list\|export\|import\|curves\|sequence\|weapons\|weapon\|unpack\|pack` | weapon effects and explosions, see [Weapon effects](#weapon-effects) |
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
- **Models**: a `.tgl` is a list of parts (nodes), each with a centre, a parent part, vertices, triangles and texture numbers. In glTF, z is negated (models face +Z in Blender) and every part is a glTF node with the same name. What glTF cannot hold (exact centres, render flags, face normals, vertex numbers) goes into `extras` and an `_MC2_VERTEX` attribute, so an unchanged model converts back to the same file (checked on all 2030 game models). When a part still has the original's corners, the import gives back whatever the format or the editor lost, so an unchanged model also comes back equal through FBX, OBJ and Collada and through Blender; edited parts get the values computed. Keep the part names: weapons (`weapon_*`), effects (`smoke_*`, `jumpjet_*`, `dust_*`), damage points and animations (`.agl`) find parts by name; a model with other names is mapped on import.
- **Animations**: an `.agl` holds a rotation and, for some parts, a position per frame for each part it moves, at 30 frames per second; the game shows whole frames. An import samples the file at that rate and keeps the original's values where nothing changed (checked on all 697 game animations that hold frames).
- **`.ase` files**: when an `.ase` is on disk the game parses it on every start and tries to save the `.tgl` into the game folder, so ship the converted `.tgl`, not the `.ase` (the check warns).
- **Fonts**: `.glyph` holds the character metrics, `.bmp` the characters; the game uses the red channel as the mask. Extra characters (Chinese and so on) are in the `MCU1` table; adding to an existing font keeps its letters where they were, like the zh-TW patch.
- **Sounds**: the game plays PCM or MS-ADPCM WAV. Converted sounds are 16-bit PCM with the channels and rate of the file they replace.
- **Shaders**: a mod's `shaders/compiled` must be complete (`shaders.txt` names every program), so the studio compiles every program from the mod's sources first and the game's for the rest. Do not ship `dxil/`.


## Editing in outside programs

These workflows were run end to end: the edit went into a mod, the mission was started with `-mods`, and the change showed in the game.

### Models

1. Export, here for Blender; `mc2mod model formats` lists the formats:
   ```bash
   mc2mod model export data/tgl/bushwacker.tgl out --format glb --game <game>
   ```
2. Edit it: move, scale, reshape, change textures. Keep the part names (weapons, effects, damage points and animations find parts by name) and leave animation out of it.
3. Export from the program (settings below) and import into a mod:
   ```bash
   mc2mod model import bushwacker.glb mods/my_mod --game <game> --as data/tgl/bushwacker.tgl
   ```
   ```bash
   mc2mod check mods/my_mod
   ```
   Edited textures are written into the mod too. The game draws a simpler model far away (`bushwackerl1.tgl`) and one for the shadow; the import replaces both as well, or the change would only show up close (`--only-this` leaves them; one you changed yourself is kept).
4. Try it: `mc2 -mods mods -mission mc2_01`.

| Program | Format | Settings |
|---|---|---|
| Blender | GLB or FBX | glTF: File → Export → glTF 2.0, defaults. FBX: defaults |
| Maya, 3ds Max, Cinema 4D, Houdini | FBX | binary FBX, "Embed Media" on or the pictures next to the file, Y up; `.ma`, `.mb` and `.max` files cannot be read |
| SketchUp, older programs | DAE, OBJ or 3DS | OBJ, STL and PLY hold no part tree: joints and points come from the original; write them with Y up (Blender's STL and PLY export defaults to Z) |
| Substance, Photoshop, Krita, GIMP | the texture | PNG, PSD, TGA, JPEG, WebP or DDS; the game reads the colour map only (no normal or roughness maps) |

### A new model in place of an original

The parts of the new model may have any names. Import it in Mod Studio (select the original, "Import model..."): it lists every part the original needs and what it is for, guesses similar names, and lets you choose the rest. On the command line:

```bash
mc2mod model import mymech.fbx mods/my_mod --game <game> --as data/tgl/bushwacker.tgl --map Torso_low=bw_torso --map map.txt --fill-missing --fit --turn 180 --parts
```

- `--map new=original` (or a file with one per line) says which part is which; `--parts` lists the result. Similar names are matched without it (`--no-auto-map` turns that off).
- `--fill-missing` puts weapon and effect points the file lacks where the original has them.
- `--fit` scales and moves the model to the original's height and place; `--turn` turns it (the game's models face +Z in glTF and Blender's -Y). Files in centimetres are recognised without it.
- `--pivots original` keeps the original's joints, so its animations still fit when the new parts were made around other points.

### Animations

```bash
mc2mod anim export data/tgl/bushwackerwalk.agl out --format glb --game <game>
```
```bash
mc2mod anim import bushwackerwalk.glb mods/my_mod --game <game> --as data/tgl/bushwackerwalk.agl
```

The file holds the model and the animation. Set the scene to 30 frames per second (Blender: Output Properties → Frame Rate), animate the parts themselves (no armature) and keep the length: footsteps and similar events use frame numbers. With several animations in the file choose one with `--name`. `--map`, `--fit` and `--turn` work as for models; OBJ and Collada are not written with animations.

Tested: `scripts/run_modkit_test.py` (e2e `modkit`) imports a renamed, reshaped Bushwacker in another unit, a JPEG texture and a changed walk, and compares mission screenshots; unchanged models and animations come back equal through Blender as glTF and FBX.

Limits: the game has no skinned meshes (each part is rigid); wrecks and torn-off arms are models of their own (`…dam.tgl`, `…leftarm.tgl`); some models name a second texture the game does not have (`bushwackerrgbx.tga`), which is normal.

### Weapon effects

Effects are not 3D models: they are particle settings (gosFX), all in the game's `data/effects/mc2.fx`. A mod holds only the effects it changes, one file each (`data/effects/<name>.fx`), and the game puts them in place of its own on load; an effect with a new name is added. Mod Studio's "Effects" tab does everything below with a preview that plays; on the command line:

| What | Commands |
|---|---|
| Find an effect | `mc2mod fx list ppc --game <game>`; `mc2mod fx weapon mods/my_mod PPC --game <game>` shows what a weapon uses |
| Change an effect | `fx export PPC_Hit work --game <game>`, edit, `fx import work mods/my_mod --game <game>` |
| Curves in a spreadsheet | `fx curves export work curves.csv`, edit, `fx curves import curves.csv work` |
| An explosion made in another program | `fx sequence frames/ mods/my_mod --name My_Boom --fps 30 --height 40 --game <game> --weapon PPC --as hit` |
| How a weapon's beam or shot looks, and its effects | `fx weapon mods/my_mod "Medium Laser" MiddleRGB=0x00ff00 BulgeWidth=6 Hit=My_Boom --game <game>` |
| Every effect at once | `fx unpack all --game <game>`, `fx pack all mc2.fx` (unchanged: the same file) |

**An exported effect** is a folder: `effect.txt` with one `[section]` per part (the effect first, then its flashes, smoke, sparks and so on), the pictures as PNG and the shapes as `.glb`. Values are a number (`5`), start to end (`1>0`), points over the life (`keys 0:1 0.5:2 end:0`, times 0 to 1) or `poly a b c d`; `rand 0.5>1.5` after a value multiplies it by a random number for each particle. The file explains itself at the top. Pictures you change become new textures of this effect alone; `--replace-textures` changes them for every effect that uses them. While Mod Studio shows the folder, every save shows at once.

**Picture sequences** (EmberGen, Blender, Houdini, After Effects, Photoshop): numbered pictures (PNG, TGA, WebP and so on) in a folder, or one sheet with `--grid 8x8`. Up to 256 pictures; they are put on one texture of at most 1024 pixels, so 64 pictures get 128 pixels each: 16 to 64 is a good number. Render with a transparent background, or on black with `--additive` for flames. The picture always faces the camera; its centre is at the point of the hit, so for a blast on the ground raise it with `--up` (about half the height). As a flight effect it turns with the shot.

**Weapon looks** are `data/effects/weapon_<row>.fit` with only the changed settings, so a mod for the medium laser and one for the PPC work together. Colours are 0xRRGGBB. Damage, speed and range are not part of it. The whole table (`data/objects/effects.csv`) and `object2.pak` can still be replaced, but then two mods that change them overwrite each other.

Limits: at most 256 cards, 341 shards and 128 trails per part (the importer says so); `mc2mod check` refuses effects the game would skip (it says why in the log, `[mods] effect file skipped`). The preview has no lighting or terrain and approximates one blend mode (`addkeep`). Hits on the ground only show when "Non-weapon effects" is on in the game's options. No node-graph editor, and project files of Unreal, Unity, PopcornFX and Effekseer are not read: render them to pictures.

Tested: `scripts/run_fx_test.py` (e2e `fx`) recolours a laser, changes one effect's colours and particle counts, plays a picture sequence where missiles land, alone and all three together, and compares mission pictures.
