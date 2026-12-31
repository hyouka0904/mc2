# Options and language

The player changes graphics, audio, gameplay, hotkey and mod settings on five tabs. Accept keeps them, Cancel drops them. The language of the game is a button on the Gameplay tab and takes effect after a restart.

## Sub-features

- `options-tabs` shows Graphics, Audio, Gameplay, Hotkeys and Mods.
- `options-accept` writes `options.cfg`, and `language.cfg` for the language; `options-cancel` leaves it alone.
- `hotkey-change` gives a command another key.
- `language-choose` goes through the installed packs, one per click.
- `language-restart` asks Later / Restart now after Accept.
- `language-applied` shows the chosen language from the next start on.

## How to get to it (user POV)

- Main menu > Options.
- In a mission: Esc > Options; the Gameplay and Mods tabs are grey there. Not in a LAN game.
- On logistics and room screens: System (top right) > Options.

## Driving it with drive.py

Preconditions:

- The doctor lists `language pack zh-TW`.

- **Choose a language.** Options, Gameplay tab, click `LANGUAGE: ENGLISH`, Accept, `Restart now`. Run `$V run options-language`. Frame 900 shows the changed button, frame 1000 the question, and the game ends with `restart: would start` in the log.
- **It holds.** Start the game again. Run `$V run options-language-after`. Frame 500 is a Chinese main menu, frame 800 the Chinese Gameplay tab; the log has `language: zh-TW`.
- **Change a hotkey.** Run `$V flow hotkey_change`: click a row, press the key; a key in use asks first. `options.cfg` holds `Key2 = 268435545` (Control + Y).
- **Another setting.** Tab ids: Graphics 200, Audio 201, Gameplay 202, Hotkeys 203, Mods 204; Accept 7, Cancel 8. Copy `options-language.txt`, change the click and read the log: `options: saved (N settings changed)` with each old and new value. Hotkeys are not logged: look for `KeyN` in `options.cfg`.
- **Default button.** Run `$V flow options_default`: a changed hotkey, unlimited ammo and the difficulty go back; Veteran picked after it stays in `options.cfg`. On the Gameplay tab Default also goes back to English.
- **Proof.** `build/verify/options-language/sheet.png` and `build/verify/options-language-after/sheet.png` together: the choice and the next start.

## Gotchas

- The language button is drawn by the tab and has no id: click (457, 266).
- `--language zh-TW` sets the language from outside; it does not prove the button. A `language.cfg` in the user folder (`--user-from`) wins over it.
- The resolution stays 800x600 on the test display unless the script changes it; then coordinates no longer fit.
- The button is as wide as the longest language name needs (220 to 340 pixels), so it differs between interface languages.
