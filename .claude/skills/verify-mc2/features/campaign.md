# Campaign

The player starts the Carver V campaign, plays a mission, sees the results, and prepares the next one: mission selection, briefing, 'Mech bay, pilots, launch. The game saves by itself after each mission and Load Game goes on from there.

## Sub-features

- `campaign-new` starts mission 1 from the main menu.
- `campaign-results` shows salvage, when the mission has any, and the pilot review.
- `campaign-prepare` goes through mission selection, briefing, 'Mech bay and pilot screen.
- `campaign-launch` starts the next mission with that lance.
- `campaign-autosave` writes `savegame/After_Mission_mc2_01.fit`.
- `campaign-load` lists that save and goes back to mission selection.

## How to get to it (user POV)

- Main menu > New Campaign > Carver V Campaign > Load.
- Main menu > Load Game > a save > Load.
- New Campaign also lists Training Simulations; no flow plays it.
- After a mission: Done, then Next on each screen; Back goes the other way.

## Driving it with drive.py

Preconditions:

- None beyond the baseline.

- **Win and go on.** Run `$V flow campaign`. Frame 1700 is the pilot review, 1900 mission selection, 2100 the briefing, 2300 the 'Mech bay, 2500 the pilots, 3000 mission 2 with the lance on the ground. The flow fails when the after-mission save is missing.
- **Load it.** Run `$V flow load_game` (plays `campaign` first). Frame 700 lists `AFTER_MISSION_MC2_01`, frame 900 is mission selection with `REACQUISITION: BASE GEMINI`, frame 1200 its briefing.
- **More.** `salvage` wins mission 2 and takes a 'Mech, `main_menu` leaves through System and writes `Autosave.fit`, `campaign_save` saves by name with System > Save Game.
- **What can go differently.** `mission_lost` loses mission 2 and drops again, `pilot_killed` lists a dead pilot in the review, `salvage_list` buys one of two 'Mechs, `campaign_variant` saves a changed 'Mech as a variant, `resolution_between` plays on at 1600x1200, `load_after_leaving` leaves and loads again.
- **Proof.** Both `sheet.png` files and `build/verify/campaign/User Data/MechCommander2/savegame/After_Mission_mc2_01.fit`.

## Gotchas

- The flow wins with the debug key Ctrl+Alt+Shift+W (`MC2_DEBUG_KEYS=1`). It proves the screens around a mission, not that the mission can be won.
- Next is button 50. On the salvage and pilot review screens it is Done and the id is shared: click (710, 536).
- On logistics screens System is button 57.
- No flow reaches the end of the campaign (final movie, `AfterGame.fit`) or deletes a save from the list.
- Old saves must keep loading: after a change to save code also run `$V flow old_campaign_save old_quick_save`.
