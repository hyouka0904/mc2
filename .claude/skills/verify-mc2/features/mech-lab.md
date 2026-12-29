# 'Mech designs and 'Mech lab

The player changes the weapons, armor and equipment of a 'Mech and saves it as a design to buy later. 'Mech Designs in the main menu does it without a campaign; Modify 'Mech in the 'Mech bay does it for an owned 'Mech.

## Sub-features

- `design-pick` chooses a 'Mech and variant.
- `design-edit` removes and adds parts within weight, heat and space.
- `design-swap` trades two parts of the same shape by dragging.
- `design-save` asks for a name and writes the design.

## How to get to it (user POV)

- Main menu > 'Mech Designs > Modify 'Mech.
- 'Mech bay > a 'Mech > Modify 'Mech.

## Driving it with drive.py

Preconditions:

- None beyond the baseline.

- **Change and save.** Run `$V flow mech_designs`. Frame 1900 is the lab with the changed Atlas, then the name `test` is typed and saved, 2800 is the main menu again; `designs/test.var` is in the user folder.
- **Swap by dragging.** Run `$V flow mech_swap`. Compare frames 1700 and 1900: ER laser and LRM rack have traded places; the log has `mech lab: swapped`.
- **Proof.** Both `sheet.png` files and `designs/test.var`.

## Gotchas

- The flows click 'Mech Designs at (402, 433). Modify 'Mech is at (605, 500).
- A drag needs several `move` lines between `down left` and `up left`.
