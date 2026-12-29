# Encyclopedia

The player reads about 'Mechs, vehicles, buildings, weapons, people and history, each with a picture or turning model.

## Sub-features

- `encyclopedia-sections` switches between the six sections.
- `encyclopedia-entry` shows the chosen entry's text, model and stats.
- `encyclopedia-close` goes back to the main menu.

## How to get to it (user POV)

- Main menu > Encyclopedia.

## Driving it with drive.py

Preconditions:

- None beyond the baseline.

- **Every section.** Run `$V flow encyclopedia`. Frames 700 to 1200 show one section each, for example 1000 weapons with `ARMOR` chosen and its stats; 1300 is the main menu.
- **Another entry.** Copy `build/verify/encyclopedia/input.txt`, add a `move` and `click left` on a list row (left column, from y 470) and play it with `$V run`.
- **Proof.** `build/verify/encyclopedia/sheet.png`.

## Gotchas

- Text runs longest here: check changes to fonts or line breaks also with `--language zh-TW`, and with `$V flow big_window_text` for a 1600x1200 window.
