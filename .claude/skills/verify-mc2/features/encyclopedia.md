# Encyclopedia

The player reads about 'Mechs, vehicles, buildings, weapons, people and history, each with a picture or turning model.

## Sub-features

- `encyclopedia-sections` switches between the six sections.
- `encyclopedia-entry` shows the chosen entry's text with its model and stats; people and history have a picture only.
- `encyclopedia-close` goes back to the screen it was opened from.

## How to get to it (user POV)

- Main menu > Encyclopedia.
- On logistics screens: System > Encyclopedia; no flow goes this way.

## Driving it with drive.py

Preconditions:

- None beyond the baseline.

- **Every section.** Run `$V flow encyclopedia`. Frames 700 to 1200 show one section each, for example 1000 weapons with `ARMOR` chosen and its stats; 1300 is the main menu.
- **Another entry.** Copy `build/verify/encyclopedia/input.txt`, add `640 move 100 344` and `650 click left`, and play it with `$V run FILE --name encyclopedia-entry --frames 1300`: frame 700 shows BLOOD ASP instead of ANUBIS. The rows start at y 282 and are 31 apart.
- **Proof.** `build/verify/encyclopedia/sheet.png`.

## Gotchas

- Text runs longest here: check changes to fonts or line breaks also with `--language zh-TW`, and with `$V flow big_window_text --language zh-TW` for a 1600x1200 window ('Mechs section only).
