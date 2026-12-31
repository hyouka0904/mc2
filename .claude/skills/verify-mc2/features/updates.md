# Updates

When a newer release exists, the main menu shows a notice. The player can read it, download and install the new version, or put it off.

## Sub-features

- `update-notice` appears on the main menu.
- `update-later` closes the question and changes nothing.
- `update-install` downloads, checks and installs, then restarts.
- `update-channel` receives test versions or not; Back to stable leaves a test version. No flow clicks either.
- `update-refused` rejects a package with a wrong checksum.

## How to get to it (user POV)

- Main menu, the notice at the lower left.
- Options > Gameplay, the button under `LANGUAGE`; it is there when a release is available or `RECEIVE TEST VERSIONS` is ticked.

## Driving it with drive.py

Preconditions:

- None: the flows start a release server on this machine that offers version 9.9.9.

- **Notice and Later.** Run `$V flow update_notice`. Frame 1400 is the question `MechCommander 2 9.9.9 is available`; this release has no package, so it offers the download page.
- **Install.** Run `$V flow update_install`. Frame 1900 asks to install the checked package; the flow then checks the replaced files.
- **From the options.** Run `$V flow update_options`: the button (500, 294) on the Gameplay tab downloads, the main menu asks to install.
- **Bad package.** Run `$V flow update_bad_package`: the failure dialog, no file changed.
- **Proof.** The `sheet.png` files and the `[update]` lines.

## Gotchas

- `$V run` switches the update check off: use the flows.
- The install flow works on a copy laid out like the Linux tar.gz. Windows installer, AppImage, the real server and the real restart need a real machine.
