# New LAN modes (co-op, roguelike, versus)

[中文版](modes.zh-TW.md) ｜ [Development guide](../DEVELOPMENT.md)

How the LAN modes beyond the original skirmish are configured, how their maps are made and how they are tested. Gameplay is in each mode's manual (the manual table in the README); design and progress in the [roadmap](../ROADMAP_MULTIPLAYER_ZH.md) M2–M7 (Chinese); code locations in the [code map](../code-map.md).

## Shared rules

- A room's mode is `MissionSettings.gameMode` (0 = the original skirmish). New rules apply only in new modes (`IsNewGameMode()`, gathered in `code/coop/gamerules.*`); the original skirmish's start conditions, results and ammo never change.
- **Host-authoritative**: objectives, capture points, victory bars, explored fog cells, and roguelike money and mods are decided by the host alone and sent to clients with `MCMSG_*` (`MCMSG_OBJECTIVES`, `MCMSG_VERSUS`, `MCMSG_FOG`, `MCMSG_RUN`, `MCMSG_RESUPPLY`). Clients only show them, so two machines never work things out separately.
- Bonuses and status effects (synergies, mods, curses) are computed on the host only (`code/coop/modifiers.*`); with no unit carrying an effect the hooks return at once, so the original game and single player are unchanged.
- A map `.fit`'s `[MissionSettings] GameMode` switches the room to that mode; the room's map list is grouped by mode (`code/mploadmap.cpp`).

## Settings files

Change a number and restart the game; no rebuild.

| File | Contents |
|---|---|
| `data/coop/coop_modes.fit` | Per mode: players, budget, tonnage, ammo, resupply ways, shop, default map |
| `data/coop/budget.csv` | Budget share by player count |
| `data/coop/rogue.fit` | Roguelike: levels, boss levels, rewards, curse multipliers, reroll prices |
| `data/coop/synergy.csv` | Roguelike: each 'Mech's synergy tags and each step's effect |
| `data/coop/mods.csv` | Roguelike: mods (tier, fees, effects, weapon class, on-hit effects) |
| `data/coop/pvp.fit` | Versus: capture speed, victory bar, point radius; annihilation bounties |
| `data/tutorial/*.fit` | Each mode's tutorial cards (text from `IDS_TUT_*` strings; the next card can follow a time or an event) |

## Maps

### Generated maps

The map name is the spec: `gen1_<letter><seed, 8 hex digits>_<level, 2 digits>`. Letters: `a` assault, `d` defense, `e` escort, `s` salvage, `r` recon, `v` capture, `w` annihilation; roguelike runs use `x` (assault) and `z` (wave defense). Each machine generates the map the first time it reads a file of that name (`code/gen/mapgen.*`, integer maths only, written to the user folder's `generated/`); the GUID is a hash of the content, so a client that made a different map cannot ready up in the room. Generation checks that the map is connected and moves to another seed when not.

```bash
./mc2 -genmap 0x2a 3 escort out/      # writes the map and a 512-pixel top view <name>.preview.tga
```

The seed is decimal or hex with `0x`. Modes: `assault`, `defense`, `escort`, `salvage`, `recon`, `capture`, `annihilate`; levels 1–99. Generated maps always have fog of war (`[MissionSettings] FogOfWar`).

### Co-op maps

The co-op maps are not stored in the repository: `scripts/build_coop_maps.py <mc2srcdata> <game>` builds them from an
original multiplayer map and a layout in `scripts/coop_maps/<name>.json` and writes `data/missions/<name>.fit` and
`.pak`. The layout keeps the base map's terrain, water, colour map and scenery and gives:

- `anchors`: named points; other entries use `"at"` with `dx`/`dy`.
- `objects`: buildings and turrets added to the map (object type numbers from `object2.pak`, team 7 = the enemy;
  `parent` links a turret to its control building and a control to its generator), `swaps`: the map's own objects
  given another type (by index; removing objects is avoided because the map stores their footprints).
- `units`: the enemy force (`tier`: the unit is there with that many players or more; `brain`: `CoopGuard` or
  `CoopWave` with `trigger` objective and `target`), `drop_zones`: the players' start points.
- `objectives`: the original objective system (`DestroySpecificStructure`, `CaptureSpecificStructure`,
  `MoveAnyUnitToArea`, `MoveAllSurvivingMechsToArea`, `BooleanFlagIsSet`; actions `SetBooleanFlag`,
  `DisplayResourceTextMessage`), with flags to chain the phases.
- `coop`: `[CoopMission]` keys (`ExtractionObjective`, `ExtractionTime`, `ResupplyObjective`), `settings`:
  `[MissionSettings]` keys such as `GameMode = "coop"` and `PurchaseFile`.
- Versus maps (M7, `pvp01`, `pvp02`): `versus` writes `[Versus]` (`mode` capture or annihilate, `points` with the
  `base` side of each base point); objects, swaps and objectives take `team` 0 or 1; `claims` gives a side the map's
  turrets and gates within `radius` of a point together with their control buildings (unowned ones fire at
  everybody); a unit with `rival: <side>` belongs to the AI lance that plays a side without a player (brain
  `VersusRival`, walks to `target`); drop zone slot k is side k % 2.

### The test map gen_poc (M4 G0)

`scripts/genmap_poc.py <mc2srcdata> <game> [--seed N]` writes the test map `gen_poc` from scratch: terrain heights
(a ridge from the south edge plus random hills), a colour map, a co-op `.fit` with four drop zones and one enemy mech
on the `GoTarget` brain (`data/missions/warriors/gotarget.abl`), and an empty movement packet. Its `.fit` says
`[MissionSettings] b GeneratedMap = TRUE`, so the game builds the movement data when the map loads
(`code/gen/genmap.*`: a cell is blocked at the map edge or where the slope is over 33 degrees, the value the original
maps fit). Not part of `prepare_game_dir.sh`; run it before the `genmap` net test. `MC2_TRACK_UNITS=<seconds>` logs
every unit's position (`[track]`). `--stress N` also writes `gen_stress`, the same ground with N enemy mechs (at most
120, a team's limit) that head for the players' drop zones; the `stress` net test uses it.


## Tests

- To test the new rules without the room screens, `MC2_GAME_MODE=coop` (or another mode) makes a room on an original map use that mode's rules.
- LAN scenarios (`scripts/run_net_test.py --scenario coop|ammo|tutorial|mission|genmap|stress|...`): see [LAN multiplayer](multiplayer.md#tests).
- Whole games played by bots (`coop-bot`, `gen-bot*`, `rogue-*`, `versus-*`): see [Bots, replays and machine learning](bot.md#end-to-end-suites-played-by-bots).
- Unit tests: `unit_coopconfig`, `unit_modifiers`, `unit_tutorial`, `unit_mapgen`, `unit_run`, `unit_synergy`, `unit_runmods`, `unit_versus`, `unit_foggrid`, `unit_resupply`.
- Roguelike balance: `scripts/rogue_sim.py <game> --mode assault|defense --runs N --out <dir>` has bots play N seeds of ten levels each and writes per-level win rates, times and C-Bills (results and tuning notes in [roadmap M6 R9](../roadmap/m6.md), Chinese).
