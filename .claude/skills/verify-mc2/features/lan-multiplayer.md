# LAN multiplayer

One player hosts a room, picks mode, map and rules; others on the network find and join it, prepare 'Mechs, and play one battle together. The modes beyond the original ones are co-op missions, roguelike assault and defense, and versus.

## Sub-features

- `lan-host` opens a room with a name.
- `lan-mode` changes the mode; the map and rules follow.
- `lan-maps` lists only maps that fit the mode.
- `lan-join` finds and joins a room from another game.
- `lan-battle` plays the same battle on both machines.
- `lan-chat` talks to everyone or whispers to one player in the room.
- `lan-away` marks a player as away; `lan-kick` lets the host lock the room and remove a player.
- `lan-reconnect` brings a player back into a running game.
- `lan-support` calls support units and recovers a fallen 'Mech in a LAN game.

## How to get to it (user POV)

- Main menu > Multiplayer > Local Network > Host Game.
- Main menu > Multiplayer > Local Network > Go to LAN Browser > a room > Join.
- Main menu > Multiplayer > Internet (Direct TCP/IP) > address > Join Game.

## Driving it with drive.py

Preconditions:

- None beyond the baseline; `drive.py` and `run_net_test.py` give each room its own UDP port.

- **Host alone.** Run `$V flow mp_mode`. Frame 1400 is the open mode list, 1500 the tutorial question, 1600 the room in Co-op with 1500K C-Bills, 1900 the map list with only co-op maps.
- **Two players.** Run `timeout 300 python3 scripts/run_net_test.py game --scenario battle --out build/verify/net-battle`. Exit code 0 and `PASS`; it plays host and client through the menus, compares both machines' units every second and prints the greatest distance (`max distance N`). `host/` and `client/` each have `game.log`, `state.txt` and `input.txt`.
- **Chat, support units.** `--scenario chat` (room: base color, message to all, whisper, recipient list at (520, 591)) and `--scenario support` (minelayer and recovery team on `coop01`, chat in the mission); captures in `client/`.
- **Other situations.** `--scenario away` (Away button), `boot` (remove from the room), `kick` (from the battle), `reconnect` (back after a drop), `rejoin` (leave the room and join again), `logistics|abort|hostlost|coop|gamemods|...`; `scripts/run_net_test.py --help` describes each. Whole games of the new modes: [game-modes.md](game-modes.md).
- **When nobody answers.** Run `$V flow mp_direct_ip_nobody rejoin_failed rejoin_declined`: the address search gives up with a dialog; the main menu offers to go back into a game whose host is gone (Yes tries for a minute, No forgets it).
- **Proof.** `build/verify/mp_mode/sheet.png`; for two players both logs and state files, and the printed comparison.

## Gotchas

- Room ids: Local Network 1000012, Host Game 1000201, Load Map 101, Map Info 121, Player Prefs 120, Prepare 221, Back 51, System 57. The mode box has no id of its own: (755, 72).
- `mp_connection_back` and `mp_player_prefs` are flows for the connection screen and the player settings; `mp_player_prefs_ime` types a Chinese name.
- A room hosted alone proves no networking. Any change to messages or state needs a two-player run.
- Two frame-scripted games drift apart on a busy machine: do not run `run_net_test.py` beside a build, or raise `--frame-pace`.
- A scenario takes 10 to 80 seconds; always keep the `timeout`.
