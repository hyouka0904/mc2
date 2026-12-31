# Solo Mission

The player replays a mission the campaign already finished, or one made with the mission editor. There is no lance to bring: the player buys 'Mechs with the mission's C-Bills, gives them pilots and launches.

## Sub-features

- `solo-list` lists finished campaign missions.
- `solo-prepare` goes through briefing, buying, 'Mech bay and pilots.
- `solo-launch` starts the mission with the bought lance.

## How to get to it (user POV)

- Main menu > Solo Mission > a map > Accept.

## Driving it with drive.py

Preconditions:

- A campaign save with a finished mission; the flow plays `campaign` first to get one.

- **Buy and launch.** Run `$V flow solo_mission`. Frame 700 is the map list with `SCOUTING PATROL`, 800 the briefing, 1300 the shop, 1800 the Atlas in the deployment team, 2100 its pilot Worm, 2900 the mission.
- **Buttons and dragging.** Run `$V flow trade_and_drag`: buy, sell, deploy, take back and pilots, each both ways; the `[logistics]` lines count stored and deployed 'Mechs after every change.
- **Proof.** `build/verify/solo_mission/sheet.png`: frame 2900 has one Atlas and one unit card, `WORM`. The flow counts the player's units in the `[track]` lines and fails unless there is exactly one.

## Gotchas

- Ids: Buy/Sell 'Mechs 54; Buy 52 and Accept 50 in the shop; Add 'Mech 52 in the bay; Add Pilot 62; Next and Launch 50.
- Three units (Flash, Hacksaw, Longshot) in frame 2900 mean the bought lance was dropped for the mission's own: a bug fixed on 2026-12-29.
- Launch stays disabled until the team has a 'Mech and every 'Mech in it a pilot.
- Quick Save and Quick Load are grey in the Esc menu. A win goes to the main menu without results; no flow plays that far.
