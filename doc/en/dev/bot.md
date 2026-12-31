# Bots, replays and machine learning

[中文版](../../zh-TW/dev/bot.md) ｜ [Development guide](../DEVELOPMENT.md)

An outside program can play: read the game state, give orders and step the game. The tests use it to clear co-op, roguelike and versus games by themselves, and machine learning can use it for bot self-play. Design and progress: [roadmap M8](../roadmap/m8.md); code locations: the "Bot interface", "Replay and state hash" and "Headless and the Python package" rows of the [code map](../code-map.md).

## Fixed step

Every game logic step is 1/60 s (`-fixedstep <ms>` fixes it and stops the main loop from waiting), and the mission time `scenarioTime` adds up per step; when drawing falls behind, one frame catches up at most 4 steps. So the frame rate does not change the simulation: the same seed (`-seed`) with the same orders at the same steps gives the same game. `-logic-steps <n>` runs n steps per frame (e2e `logic-steps` checks that 1, 2 and 3 give the same paths).

## Running without a screen

`-headless` opens no window and plays no sound: with no display it uses SDL's offscreen video driver (EGL), otherwise a hidden window. It still creates an OpenGL context (the game reads textures) and draws only the frames to capture. On Mesa software rendering one minute of mc2_01 takes about 2 seconds.

## Bot protocol

- `mc2 -bot-port <port>` serves TCP on 127.0.0.1, one client at a time. A message is a 4-byte little-endian length plus protobuf (`proto/mc2api.proto`, api 8 now; the game encodes and decodes it itself, no protobuf library needed).
- The game starts in **lockstep**: it runs only the steps a client asks for with `Step(count)` and answers `StepDone` (tick, mission time, state hash). After `Resume` or when the client disconnects, the game runs by itself.
- `GetInfo`: version, api, tick, current mission, whether a mission is running, the mission result (when a mission ends inside a Step, that step answers, with `mission_result`).
- `GetObservation`: for a team (the local player's by default, `all` for everything): units (id, team, type, position, heading, armour, internal structure, visibility), own and allied weapons (ready, ammo, range), buildings, objectives (with `targets`, the units their conditions name) and the map area, optionally a terrain height grid; generated maps add the explored share `explored` (thousandths), versus adds points and victory bars. Only what that team can see; reading never changes the game.
- `SendOrders`: move, attack a unit / building / spot, stop, jump, capture, optionally walking; each order gets an error string back (empty = accepted). Orders take the same path as player clicks, so on a LAN client they go to the host.
- Structured data only; no images.

## The mc2gym Python package

`python/mc2gym` (no dependencies; usage in its [README](../../../python/mc2gym/README.md)):

```bash
pip install -e python/mc2gym
python3 python/mc2gym/examples/scripted_bot.py game
python3 python/mc2gym/examples/selfplay.py game --runs 2
```

- `mc2gym.client`: the protocol client (`scripts/mc2bot.py` forwards to it for the test scripts).
- `Mc2Env`: Gymnasium-style `reset(seed)` / `step(action)` / `close()`. Each reset starts the game with `-headless -fixedstep 33 -seed` in a fresh user folder; `info` has the state hash, the result, and both sides' unit counts and armour.
- `rewards` (result, damage difference, points), `policies` (random, scripted), `selfplay.play_match` (two policies, one team each).
- No `gymnasium.Env` subclass; one game per environment, so open several environments to run in parallel.

## Replays and state hashes

```bash
./mc2 -mission mc2_01 -record mc2_01.rec        # record
./mc2 -replay mc2_01.rec                        # watch it again (no orders from the player)
./mc2 -replay mc2_01.rec -replay-check          # quit at the recorded end: 0 when it matched, 3 when not
```

- The record is text: every order of the player (mouse or bot), the way point queues, watch ids given to targets, the camera when the player moves it, pauses, and a state hash every 60 steps (unit positions, headings, armour, states, current orders, building damage, mission time, random state).
- The game's random numbers follow the Visual C++ rand sequence (what the original used on Windows), the same on every platform, and are reset to the recorded state before the mission loads.
- Limits: single-player missions started with `-mission` only; support fire (air strikes, support vehicles) is not recorded, is marked when used and blocked on replay; whether floating-point maths matches across platforms is not checked.
- The bug report (Options → Graphics → Make a bug report, or `mc2 -report`) includes `replays/`.

- What the camera sees changes the simulation, as in the original (where shots start and hit, when a withdrawing unit goes). The simulation asks `code/simview.*` for it and nothing else. A replay therefore follows the recorded camera; when the viewer moves the camera it is theirs from there on, a message names the step, and the game can differ. `-replay-check` always keeps the recorded camera. Replay at the same screen size: a different one prints a warning.
- Replays recorded before 2026-12-29 lack the watch ids and the camera and mostly diverge.

## Finding what breaks determinism

- When the same seed and orders give a different game, `replay` reports the step where it diverged, and self-play compares the hash after every step.
- The simulation must not read the wall clock or live audio: when a mission script asks whether music or a voice is playing, the answer comes from the WAV length and the mission time, and radio chatter uses its own random numbers. Nor may it advance or reset anything while drawing: a bot game draws once in many steps. The interface must not change it either: a value the first asker fixes (how high a unit sees from) is computed by the step (`Mover::updateSightHeights`), not by what the mouse points at. New code that makes the simulation depend on drawing, sound or system time is caught by `selfplay` and `replay`.

## End-to-end suites played by bots

| Suite | What it plays and checks |
|---|---|
| `gen-bot-escort`, `gen-bot-salvage`, `gen-bot-recon` | M5 missions on generated maps (escort as two players). The bot keeps ahead of the allied convoy and fights what comes near it, and works a flag-only primary through the nearest open optional marker (wrecks, survey points), then sweeps a 4x4 grid (recon). The host log must have the mission's flag (`[coop] flag convoy_done`, `salvage_done`, `scout_done`) besides the usual success line |
| `rogue-assault`, `rogue-defense` | M6 roguelike runs (`run_coop_bot_test.py --rogue assault|defense --levels N [--start-level L]`): one game per level with `MC2_GAME_MODE=rogue_*`, `MC2_RUN_SEED` and `MC2_RUN_PICK=0`, the host's user folder carried to the next level. The room takes its map from the run. The host must log each level won, every player's C-Bills brought into the next level (`[run] <name> brings <n> C-Bills`), and from a saved level 3 the curse picked and the multipliers given (`[run] curses on`); the host must log each player's synergy (`[run] synergy of commander 0:`) and, with `MC2_RUN_MOD=1` on every player, each player's mod unlock (first level), fit and the unit given it (`[run] mod <id> on <variant> of <player>`); two-player state compares count a difference only when it shows at two compares in a row; a client must log the host's run. `--seed <hex>` sets the run seed and `--summary <file>` appends one JSON line per level (seed, result, C-Bills, wall seconds, map). `scripts/rogue_sim.py <game> --mode assault|defense --runs N --out DIR` plays N seeds of 10 levels with it and writes `levels.jsonl`, `summary.txt` (win rate, time and C-Bills per level; levels won per run) and each run's bot output `<seed>.txt`: a balance guide (doc/en/roadmap/m6.md R9), not a CI test |
| `selfplay` | M8 A7 (`scripts/run_selfplay_test.py [--mission mc2_01] [--seconds 300]`): `mc2gym.Mc2Env` starts mc2_01 with `-headless` and no `DISPLAY`, and `mc2gym.selfplay.play_match` drives team 0 and team 1 with a `ScriptedPolicy` each (each sees only its own side). Fighting must happen, the logs must be clean, and a second game with the same seed must give the same state hash after every step and the same totals |
| `versus-bot` | M7 versus (`scripts/run_versus_bot_test.py [--mode capture|annihilate|both]`): a versus room (`MC2_GAME_MODE=versus`) on `gen1_v00000001_03` and `gen1_w00000001_03`, host with four Catapults, client with one that stays at its base. Capture: the host's bot takes the neutral points (read from `[versus] point ... at` lines) and its victory bar must fill (`[versus] result: winner 0`); annihilate: the host's bot plays its objective (destroy the other headquarters). Both machines must log the same map GUID, the same points taken by the same sides in order and the same bars when one fills; the state compare every game minute skips objectives and fog when the two players are on different teams |
| `versus-solo` | M7 versus alone (`run_versus_bot_test.py --solo`): the host starts both maps alone; the map's AI lance (`[PartN] l VersusRival`, brain `VersusRival`) must load for side 1 (`[versus] AI lance plays side 1`) and the host's bot must still win, at the latest in the tenth game (seeds 1 to 10; the sides are even and a seed always ends the same way); on the annihilation map the host must get resource points for killing neutral units (`[versus] bounty`) |
| `versus-hand` | M7 hand-made versus maps (`run_versus_bot_test.py --hand`): the same two-player games on `pvp01` (capture, built on the original CapBase Classic) and `pvp02` (annihilation, on Northpoint Station), both built by `scripts/build_coop_maps.py` |
| `gen-bot`, `gen-bot-defense` | `run_coop_bot_test.py --map gen1_...`: the scripted players clear a generated assault map (alone and as two players) and a defense map; the required primaries come from the observation (api 5 objectives carry `targets`, the watch ids of their units and buildings), assault maps must end with the extraction, and every machine must log the same `[gen] made ... guid`. Generated maps have fog of war (M4 G9): every machine must log `[fog] mission end: explored` above 0, host and client within 1.5%, and the 30 s explored lines must match (api 6 observations carry `explored` in thousandths). `--capture 9000,16000` saves those frames of each machine (frames skipped over by a multi-step lockstep batch are still taken) |
| `coop-bot` | `scripts/run_coop_bot_test.py`: scripted players (`scripts/coop_bot.py`, one per game, on `-bot-port`) clear coop01 alone and as two players (host and client, each game stepped by its own thread because joining and the loading handshake wait inside one frame for the other machine). Checks the primary objectives finish in order and the host logs `[coop] result: success, objectives 5/5`; with two players the host's and client's observations are compared every game minute (objective states, destroyed buildings and units, own units within 400 of each other) |

Two more: `bot` (`scripts/run_bot_test.py`: mc2_01 for 1500 steps sliced two ways, one run observing every 5 steps, and the unit paths must match; it checks the observations, the orders' effects and their errors) and `replay` (`scripts/run_replay_test.py`: records a bot game on mc2_01, battles on mc2_10, mc2_02 (up to the mission's end) and mc2_12, mc2_10 once more with `MC2_SIM_OFFSCREEN` and the camera held in a corner of the map, which must not matter, a clicked game with camera moves and a real-time game and replays them; a tampered file must report the step where it diverged).

Environment variables for the roguelike tests: `MC2_GAME_MODE`, `MC2_RUN_SEED`, `MC2_RUN_PICK`, `MC2_RUN_MOD`, `MC2_RUN_TEST_HIT` (described in `GameOS/include/gos_env.h`).
