# Mission control

In a mission the player selects units, gives orders with the mouse, the button panel or keys, looks around with the camera and the tactical map, and pauses, saves, loads or leaves through the Esc menu.

## Sub-features

- `mission-select` selects by box; a click on a unit selects one.
- `mission-move` sends the selection to a spot; Run makes the next move order a run.
- `mission-stop` ends the current order.
- `mission-panel` switches support palette, unit info and tactical map.
- `mission-camera` moves by minimap click and arrow keys.
- `mission-pause` opens the Esc menu and stops the clock.
- `mission-quicksave` and `mission-quickload` keep and restore the state.
- `mission-exit` asks, then ends the game.

## How to get to it (user POV)

- Launch from the campaign, Solo Mission or a LAN room.
- For development: `mc2 -mission mc2_01`.
- Every key is in `doc/en/keys.md`; the panel buttons do the same.

## Driving it with drive.py

Preconditions:

- `mc2_01`; its opening camera flight ends about frame 450.

- **Orders.** Run `$V run mission-orders`. Frame 800 has the lance on its way, 1200 the support palette, 1300 the unit info tab, 1600 another part of the map. Run `grep '^\[track\] [0-9]* 1 0' build/verify/mission-orders/game.log`: unit 1 of team 0 moves away from (2368, -1941) and stands still after the Stop click at frame 876 (29 s).
- **Save and load.** Run `$V run mission-save`. Frame 700 is the Esc menu, 1100 the lance at the runway, 1200 the lance back where it was saved; the log has `Saved game` and `Loaded game`, and `savegame/testgame.ims` exists. The run ends through Exit Game > Yes.
- **Panel buttons.** Run (720, 492), Jump (768, 492), Guard (718, 535), Stop (770, 535), Fire from position (712, 577), Hold position (740, 577), menu (770, 456). Tabs: map (18, 405), support (78, 405), unit info (138, 405). Resting the pointer on one shows its name and key.
- **Esc menu.** Quick Save (728, 156), Quick Load (728, 182), Options (728, 208), Abort Mission (728, 234), Exit Game (728, 262).
- **Proof.** Both `sheet.png` files plus the `[track]` lines.

## Gotchas

- `[track] <seconds> <unit> <team> <x> <y> order <n> ...` comes with `MC2_TRACK_UNITS=<seconds>`; without it a move is only visible in pictures.
- The Esc menu stays open after Quick Save and the game stays paused: orders are taken but nothing moves until Esc.
- What a click does depends on what is under it: at the runway fence it is an attack. The line over the unit bar says which.
- After a while in the mission the camera or units may differ from another build when game logic changed; give orders early.
