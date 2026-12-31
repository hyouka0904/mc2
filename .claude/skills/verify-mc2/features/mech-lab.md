# 'Mech designs and 'Mech lab

The player changes the weapons, armor and equipment of a 'Mech and saves it as a variant. 'Mech Designs in the main menu does it without a campaign and writes `designs/NAME.var`; Modify 'Mech in the 'Mech bay does it for an owned 'Mech, and a campaign keeps the variant in its save.

## Sub-features

- `design-pick` chooses a 'Mech and variant.
- `design-edit` removes and adds parts within heat, space and armor limits.
- `design-swap` trades two parts of the same shape by dragging.
- `design-save` asks for a name and writes the design.
- `design-delete` removes a saved design from the save dialog.

## How to get to it (user POV)

- Main menu > 'Mech Designs > Customize 'Mech.
- 'Mech bay > a 'Mech > Modify 'Mech.

## Driving it with drive.py

Preconditions:

- None beyond the baseline.

- **Change and save.** Run `$V flow mech_designs`. Frame 1900 is the lab with the changed Atlas, then the name `test` is typed and saved, 2800 is the main menu again; `designs/test.var` is in the user folder.
- **Again, drag, Add, delete.** Run `$V flow mech_designs_again`. Frame 4200 shows the Gauss rifle dragged in, 5100 the empty design list after Delete; the log has `[designs] deleted test`.
- **Swap by dragging.** Run `$V flow mech_swap`. Compare frames 1700 and 1900: ER laser and LRM rack have traded places; the log has `mech lab: swapped`.
- **In a campaign.** Run `$V flow campaign_variant`: the changed 'Mech is in `savegame/Autosave.fit` as `Variant = "golf"`.
- **Proof.** The `sheet.png` files and `designs/test.var`.

## Gotchas

- The flows click 'Mech Designs at (402, 433). Customize 'Mech (Modify 'Mech in a campaign) is at (605, 500).
- A drag needs several `move` lines between `down left` and `up left`.
- Delete stays off for the design of the 'Mech being modified: open another 'Mech first.
- A part dragged from the list must be dropped with its top left on free spaces: (95, 270) after the Atlas' autocannon is out.
