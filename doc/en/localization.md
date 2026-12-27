# Language packs and Traditional Chinese

[中文版](../zh-TW/localization.md) ｜ [Development guide](DEVELOPMENT.md)

The translation now covers the main menu, options, save and load, mission selection, pre-mission deployment, battle orders, results, the encyclopedia screens, the multiplayer room and the update notices. It covers the briefings and objectives of the original campaign, the training and the multiplayer maps, the encyclopedia's history, character, 'Mech, vehicle, equipment and building texts, and the names of battlefield objects.

## Language packs

A language is data, not code. English is built into the game (the resource library's string table and the original fonts); every other language is a folder `localization/<language code>/` in the source tree:

| File | Contents |
|---|---|
| `language.ini` | `[language]`: `code` (must match the folder name; letters, digits and `-` only), `name` (the language's name in that language), `english_name`. `[ui]`: layout settings for this language only, such as `main_menu_help_font` (the font of the main menu's right-hand help). `[build]`: `font` (font file name) and `font_index` (which face of a font collection) used to make the fonts |
| `strings.txt` | One line per entry: resource ID, Tab, UTF-8 translation. Only translated entries are listed; the rest show English |
| `glossary.md` | Optional: term list |

At start the game lists every language pack in the game folder that has `language.ini` and `strings.tsv` (`GameOS/include/gos_language.h`), and the language button in Options → Gameplay cycles through them. The code names no language code, so adding a language needs no change to code, tools, tests or CI.

### Adding a language

1. Create `localization/<code>/language.ini` (follow `zh-TW`) and `strings.txt`.
2. Check it with `python3 scripts/check_translations.py <code>` (ctest's `translations` checks every language).
3. Put a font file name that covers the language's script under `[build]`; CI must install that font's package first.
4. `python3 scripts/build_language_pack.py game --all` makes the packs the game uses.

The automated tests share the game folder's language packs out among the suites that need a translation (`scripts/run_e2e.py`), so more languages do not mean more suites or more time; each pack's static checks run in ctest without starting the game.

## Preparing

Test builds from `dev` ship the translation and fonts and can switch right away. For a local build from source, make the pack as follows.

1. Build the game and prepare a separate game folder; see the [development guide](DEVELOPMENT.md). When an existing Windows test build is the data source, put your locally built `mc2.exe` and `mc2res_64.dll` into a separate copy of it.
2. Install Python's Pillow and get Noto Sans TC as OTF or TTF. Noto Sans TC uses the SIL Open Font License 1.1. You supply the font file yourself.
3. Run the commands below in the source folder. The tool reads the original bitmap fonts in the game folder and writes `language.ini`, the translation (`strings.tsv`) and the fonts to the game folder's `localization/zh-TW/`. Each font also gets a double-size `<font>.x2.glyph` / `.bmp` (8-bit grey): when the window is at least 1.5 times 800×600 the game draws text with it, so the layout stays and the text is finer (the log prints `[font] big glyphs: <font>`).

```sh
python3 -m pip install Pillow
python3 scripts/build_language_pack.py game zh-TW /path/to/NotoSansTC-Regular.otf
```

With Linux's Noto Sans CJK installed (`fonts-noto-cjk`), `--all` finds each language's font from the `[build]` section of its `language.ini` and makes every pack at once:

```sh
python3 scripts/build_language_pack.py game --all
```

## Checking translations

After changing any language's `strings.txt`, run `python3 scripts/check_translations.py` (no font or Pillow needed; it checks every pack by default). It checks `language.ini`, that names exist, duplicates, that placeholders such as `%d` and `%s` match the English, and that strings whose original is a file name are still ASCII file names. ctest's `translations` runs it, so CI checks it on every push.

Other automatic checks (run in CI every time; see [Automated tests](dev/testing.md)):

- **Font coverage**: when `build_language_pack.py` makes the fonts, every character the translation uses must be in the source font; a missing one stops it with that character listed (`Missing glyph ...`), and no pack is made.
- **Text overflow**: in the translated flow and LAN tests, when translated text does not fit its text area (one character wider than the area, or more wrapped lines than the area is high), the game logs `[l10n] text overflow: "<text>" needs <w>x<h>, region <w>x<h>` and the test fails. Shorten the translation or break the line in a good place. English and untranslated text keep the original layout and are not checked.
- **Screenshots**: 11 screens (main menu, preparation, briefing, mission HUD and others) are compared with the golden images in `tests/golden/l10n/<code>/`. After changing translations on those screens, update the goldens with `scripts/run_screenshot_tests.py game shots --language <code> --update`, look at the new images, then commit.

## Switching language

In the main menu open Options → Gameplay, press "LANGUAGE: English" until it shows the language you want, press Accept, and choose to restart now. The button shows the current language in its own name and the others by their English names (the current font may lack the other script). The setting is stored in `language.cfg` (the language code) in the save folder.

Before a language has been saved in the game, the environment variable `MC2_LANGUAGE=<language code>` also works.

Linux, from the game folder:

```sh
cd game
MC2_LANGUAGE=zh-TW timeout 120 ./mc2
```

Windows PowerShell, from the game folder with `mc2.exe`:

```powershell
$env:MC2_LANGUAGE = 'zh-TW'
.\mc2.exe
```

As long as no language has been saved in the game, removing `MC2_LANGUAGE` and restarting goes back to English. In PowerShell: `Remove-Item Env:MC2_LANGUAGE`.

## Editing the translation

Each line of `localization/zh-TW/strings.txt` is a resource ID, a Tab and the UTF-8 translation. `\n` is a line break. Keep the original's format arguments (such as `%s` and `%ld`) in their order; the tool compares them. Run the tool again after a change so the fonts include new characters. For terms, see the [Traditional Chinese glossary](../../localization/zh-TW/glossary.md).

The pack's fonts use one texture page each; the tool checks the character limit for the font size. 'Mech and vehicle model names, pilot call signs, player input, movie voice-overs and text inside the original pictures stay in the original language. Third-party maps and mods use their own resources. Chinese can be typed with the system input method in edit boxes (names, LAN chat).
