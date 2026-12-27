# L line: Traditional Chinese pack

[中文版](../../zh-TW/roadmap/l.md) ｜ [Roadmap overview](../roadmap.md) ｜ Provisional values: [adjustable settings](../roadmap.md#adjustable-settings-provisional)

Fully independent of LAN play; it can fit in at any time.

| No. | Task | Size | Depends on |
|---|---|---|---|
| L1 | UTF-8 text drawing and line breaking ✅ | L | — |
| L2 | Chinese fonts (multi-page, sparse character sets) ✅ | L | L1 |
| L3 | Full translation (about 3600 entries, about 2,100 done) | XL | — |
| L4 | Edit boxes, buffers, Chinese input methods ✅ | M | L1 |
| L5 | Language switching ✅ | M | L3 |
| L6 | Tests and docs ✅ | M | all |

## L1–L3, L5 done

- L1: UTF-8 drawing and line breaking, with Chinese punctuation rules; English screenshots unchanged.
- L2: `.glyph` supports sparse code point tables and extended glyphs; 12 font sets made from Noto Sans CJK.
- L3: about 2,100 entries in `localization/zh-TW/strings.txt`, covering the interface, briefings, objectives and encyclopedia; 'Mech models, call signs and file names stay English.
- L5: switch language on the options screen (stored in `language.cfg`) and restart. The environment variable `MC2_LANGUAGE` also works.
- How to build it and caveats: [language packs](../localization.md). Still open: real Windows machines, other resolutions, legibility of small text.

## L4 edit boxes and buffers ✅

- When an edit box (`gui/aedit.cpp`) has focus and the original allows the IME there, it calls `gos_RequestTextInput` every frame: GameOS turns on SDL3 text input and the system draws the IME's composition and candidate windows next to the box; a frame with no box asking turns it off, so in-game hotkeys are not eaten by the IME.
- Characters from the IME come from `gos_GetTextInput`, which takes only non-ASCII characters; letters, digits and punctuation still come from key presses, and the original character filter is unchanged.
- Length limits still count bytes (buffer and LAN message sizes unchanged): one Chinese character is 3 bytes, and a character that does not fit is dropped whole, never cut. Player and unit names hold 24 bytes (8 Chinese characters), save names 20 (6 characters).
- Boxes that allow the IME: chat, player name and unit name (off in the original, turned on per the roadmap), and the save dialog (though the title menu's "Save game" is always greyed out in this port, so it is unreachable now). 'Mech design names, room names, IP and number fields stay off as in the original (design names become file names).
- Windows: `mc2.exe`'s manifest sets the code page to UTF-8 (Windows 10 1903 and later), so ANSI calls such as `fopen` open Chinese file names, and the save folder opens when the user account name is Chinese (`unit_win_manifest` checks it).
- Tests: the input script's `text` action simulates IME input; flow `mp_player_prefs_ime` (English and zh-TW). Still needs a real machine: Windows Zhuyin and Cangjie, IME window position on macOS and Linux.

## L6 tests and docs ✅

- Screenshots: `tests/golden/l10n/manifest.txt` lists 11 screens (main menu, campaign select, pilot evaluation, mission select, briefing, 'Mech bay, pilots, single mission, mission HUD, pause menu, co-op tutorial card); `run_screenshot_tests.py --language <code>` compares with `tests/golden/l10n/<code>/`; `run_e2e.py` adds `shots-<code>` for each pack. GL and GPU backends match the same images.
- Text overflow: translated test games (`MC2_L10N_MARK`) check while drawing text whether translated text fits its area (`gosRenderer::drawText`) and log `[l10n] text overflow` when it does not, which fails every e2e test. Unlike the plan, it does not scan every text box in advance but checks the screens tests actually visit (flow, LAN, smoke tests); English and untranslated text keep the original layout and are not checked. The first run caught only the update dialog (it had a blank line, overflowing in both languages); the blank line is gone.
- Font coverage: `build_language_pack.py` stops when the source font lacks a character (it always did), so CI fails while building the pack.
- Docs: README (both languages), the package `README.txt` (corrected language switching steps: it is a button, not a checkbox), Release Notes, "Other automatic checks" in [language packs](../localization.md), the testing guide.
