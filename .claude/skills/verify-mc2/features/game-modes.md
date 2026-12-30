# Co-op, roguelike and versus

New LAN modes, also playable alone as host: co-op missions with objectives, a roguelike run of levels (assault or defense) with a shop and curses between them, and versus on points or to the last 'Mech.

## Sub-features

- `coop-mission` completes a mission's objectives together.
- `rogue-run` keeps money, shop and curses from level to level.
- `versus-capture` holds points to fill a victory bar.
- `versus-annihilate` destroys the other side or its headquarters.

## How to get to it (user POV)

- Main menu > Multiplayer > Local Network > Host Game, then the mode box at the top right of the room.

## Driving it with drive.py

Preconditions:

- None beyond the baseline. Scripts play the room by mouse; a bot plays the mission.

- **Co-op.** Run `timeout 300 python3 scripts/run_coop_bot_test.py game --players 1 --map coop01 --out build/verify/coop --capture 1400,5000,9000,15000`. It ends with `1 player(s): ok` when every objective is done. `--players 2` plays host and client and compares them.
- **Roguelike.** The same with `--rogue defense --levels 1 --start-level 3 --out build/verify/rogue` in place of `--map`. Frame 1400 is the room with `RUN: LEVEL 3 OF 10`, shop and curses; 9000 announces the next wave.
- **Versus.** Run `timeout 300 python3 scripts/run_versus_bot_test.py game --solo --out build/verify/versus --capture 1400,5000,9000`. Both modes end with `ok`; in `capture`, frame 9000 has the two bars and the five points (two `BASE`, C, D, E). `seed 1: the AI side won` before the `ok` is no failure: the bot gets up to four games. Without `--solo` two machines play.
- **Proof.** The final `ok` lines, `game.log` with `[coop] result:` or `[versus] result:`, and the captures under `build/verify/<out>/`.

## Gotchas

- The bot orders units over a port, not with the mouse, and the camera stays at the start: this proves rules, objectives and the room, not mission controls. For those see [mission-control.md](mission-control.md).
- The mission is on screen from about frame 6000.
- Runs side by side need different `--port` values, 100 apart.
- The tutorial question of each mode: `python3 scripts/run_net_test.py game --scenario tutorial`.
