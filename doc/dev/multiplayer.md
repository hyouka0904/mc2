# LAN multiplayer

[中文版](multiplayer.zh-TW.md) ｜ [Development guide](../DEVELOPMENT.md)

## How LAN multiplayer works

For playing, see the [LAN skirmish manual](../manual/lan-skirmish.md).

### Design

- **Host-authoritative**: the host runs the full simulation (AI, hit rolls, damage, mission outcome); clients only send orders and display the state the host sends. When a client drops, the host's AI takes over its units; when the host drops, the clients' mission ends.
- The transport is [ENet](../../thirdparty/enet/) (reliable / unreliable UDP) behind `GameOS/gameos/net/gos_net.h`; game code never touches ENet directly.
- Star topology: clients connect only to the host, which relays. Messages are the `MCMSG_*` structs in `code/multplyr.h`, made only of fixed-size types, so the byte layout is identical on all three platforms.
- `code/multplyr.cpp`: rooms, roster, colors and teams, chat, load handshake. `code/multplyr_sync.cpp`: in-mission sync — unit movement / status chunks (sent on change, 10 Hz), weapon fire, critical hits, radio, hits, world events (mines, fire, artillery, building captures), orders, support units, pause, mission outcome.
- Room discovery shares UDP 27015 with the game: a scanner sends a query to 255.255.255.255, to every interface's subnet broadcast and to 127.0.0.1, and every host answers with its room info.

### Debug environment variables

| Variable | Effect |
|---|---|
| `MC2_NET_LOG=2` | Print every network message to stdout (default `1` prints only connection, join and load events; `0` turns it off) |
| `MC2_NET_STATEFILE=<file>` | Every second in a mission, write every unit's position and state plus kills / losses (clients use the host's mission clock), to compare two machines |
| `MC2_NET_TEST_CHARGE=1` | Test only: at 10 seconds the host orders its units to attack the nearest enemy |
| `MC2_NET_TEST_VERSION=<v>`, `MC2_NET_TEST_PROTOCOL=<stamp>` | Test only: pretend to be another release (game version in the room beacon, network protocol stamp) |
| `MC2_NET_TEST_ROSTER_START=<n>` | Test only, the same value on every machine: hand out net roster indices from n, so a small game uses the high ones |
| `MC2_NET_TRAFFIC=<seconds>` | In a mission, log what this machine sends every <seconds>: `[traffic] time span peers live-units wire-B/s payload-B/s type:B/s:messages/s ...` (payload counts each recipient; wire is ENet's total with headers and resends) |
| `MC2_PROFILE_SIM=<seconds>` | In a mission, log the mean and worst milliseconds per frame of pathfinding, unit updates, sensors, collisions and the mission script (`[sim]`) |

### Tests

- `unit_net` (CTest): host and client in one process; 1000 reliable packets each way (order and contents), 64 KB fragmentation, broadcast, room discovery (broadcast and direct IP), local interface enumeration (every address answers a direct IP query), timeout when nobody is listening.
- `scripts/run_net_test.py game`: two game instances on one machine, driven by script through main menu → host / join → prepare loadouts → Start game, into WetWork for a battle. The client orders its units to move (`MCMSG_PlayerOrder`); the host must log `[net] order ... from commander 1` and a client unit must move. The client then calls an air strike (`sendPlayerArtillery`; the host raised the room's resource points, the host logs `[net] artillery 1 from commander 1`) and pauses and resumes the battle with the Pause key (`requestPause`; both logs show `[net] paused/resumed by commander 1`), then holds Tab: the match stats panel (F12) lists both players with the host's numbers (`[stats] player ...`). The room list must have learned the room's game mode from the host's answer (F13: `[net] room "..." mode 0`; the `coop` scenario expects mode 1, and its client first switches the room list filter to Versus, where the co-op room disappears, then to Co-op, where it is back). Compares destroyed and disabled units, kill counts and positions on both sides.
- `scripts/run_net_test.py game --scenario version`: the host pretends to be release 9.9.9 with another protocol; the client must show the room as "VERSION 9.9.9", show the version dialog on Join and never connect.
- `scripts/run_net_test.py game --scenario gamemods`: the host turns on the Mod Starter Kit, whose weapon table is a mod's game part (F9); the client has none. The client joins and is told the game mods differ, the host is told who differs, and the host's Start clicks must not start the mission. (`--scenario away` covers the other side: the host's texture mod is client part only and the game starts without any notice.)
- `scripts/run_net_test.py game --scenario groupspeed`: in a co-op room the client buys an Atlas and a faster-running Bushwacker, selects both and orders a run (F11). On both machines (`[track]` lines with `cap` and `cmd`) the Bushwacker must be capped at the Atlas's speed (the client gets the cap from the host) and both mechs must cover the same ground.
- `scripts/run_net_test.py game --scenario rejoin`: the client opens preparation, leaves the room from the briefing's System menu, joins again and prepares; both games must load the two prepared mechs (an old preparation must not be reused).
- `scripts/run_net_test.py game --scenario abort`: after the battle starts, the host ends the mission from the pause menu (Abort → Yes); both players see the stats screen and return to the room, and the client must not load the mission again.
- `scripts/run_net_test.py game --scenario hostlost`: the host's game is killed during the battle; the client must leave the mission by itself and show "The connection to the host was lost" on the main menu.
- `scripts/run_net_test.py game --scenario solo`: the host opens a co-op room (`MC2_GAME_MODE=coop`, a new mode with no menu entry yet), starts alone and plays until it ends the mission from the pause menu; the mission must not end by itself. An original-game room with one player must not start. New-mode settings live in `data/coop/` (`code/coop/coopconfig.h`); the original game reads nothing from there.
- `scripts/run_net_test.py game --scenario effects`: as solo, with `MC2_COOP_TEST_BURN=1` setting the host's units on fire 20 seconds in (a damage-over-time status effect, `code/coop/modifiers.h`). They must burn down and the mission must end by itself with nobody winning.
- `scripts/run_net_test.py game --scenario coop`: as logistics in a co-op room. Both players get the two-player budget (`data/coop/budget.csv`) and receive each other's drop (`NetLoadout`, shown under the player list), again after the client prepares a second time.
- `scripts/run_net_test.py game --scenario ammo`: as battle in a co-op room. Ammo is limited, the fight uses it, `MC2_COOP_TEST_SUPPLY=80` refills every unit, and the client's ammo follows the host's (`MCMSG_AMMO_UPDATE` once a second; clients do not count shots themselves in the new modes).
- `scripts/run_net_test.py game --scenario classic_ammo`: an original-game room with Unlimited Ammo unticked by the host; ammo must run down on both machines although both players' Options say unlimited ammo (that option is for the campaign and single missions only).
- `scripts/run_net_test.py game --scenario tutorial`: the co-op room's tutorial (`code/mptutorial.h`, `data/tutorial/coop.fit`), alone in three runs: the question on entering the room, Yes, cards moved on by Enter and a click, Esc skips, the room's Tutorial button starts it again; then "Don't ask again", which must be in `options.cfg` (`ModeTutorialsOff`) and keep the question away after a restart. The other scenarios start with the question off (`ModeTutorialsOff = 30`), since it would cover the room.
- `scripts/run_net_test.py game --scenario mission`: the co-op map `coop01` (built by `scripts/build_coop_maps.py`, see "Co-op maps") with two players. The map's enemy force loads on both machines (scaled for two players), the host's units charge it (`MC2_NET_TEST_CHARGE`), and both must agree on the live enemy units. `MC2_COOP_TEST_OBJECTIVES=12` makes the host complete the next primary objective every 12 seconds: the phases must follow in order (0, 1, 2, then 4 and 5 after the hidden phase 3 trigger), the first reinforcements must leave their staging point, and both machines must see the players win. The whole enemy force must be there at the start (the players' mechs once took the slots of the first enemy mechs). The M2 scenarios above run on WetWork (`MC2_NET_TEST_MAP=mc2_m01`) so their checks do not meet an enemy force.
- `scripts/run_net_test.py game --scenario genmap`: the generated map `gen_poc` (run `scripts/genmap_poc.py` first, see "Generated maps"), alone in a co-op room. The movement data must be built at load, and the enemy mech must walk from west of the ridge round its north end to its target on the east side, never crossing it.
- `scripts/run_net_test.py game --scenario stress`: the map `gen_stress` (`scripts/genmap_poc.py --stress 120`) with two players: 120 enemy mechs, a team's limit, against the players' two. The roster starts at index 130 on both machines, so units use net indices above 127 (8 bits in the chunks); both must agree on the roster, every enemy must move on the client, and the usual position and destroyed-unit checks apply. It prints each machine's traffic and the simulation's cost per frame.

### Versions in the lobby

- The room beacon ends with the host's game version (hosts before 0.2 send the shorter beacon; it is still accepted and shown as "< 0.2"). The client marks a room compatible when the protocol stamp and the game data hash match its own.
- Incompatible rooms show `VERSION x.y.z` (or `DIFFERENT GAME DATA`) in the map column. Join does not connect; it shows both versions. If the host is newer the room list dialog offers **Download** (opens the release page); the direct IP panel says where to download it. If the host is older it says the host needs to update.
- The wire stamp decides whether two games can play together; the version string is only shown. The stamp is `NetWireStamp()` (`code/netlayout.h`): `MC2_NET_PROTOCOL_STAMP` (`MC2NET-14` in `code/multplyr_wire.h`), a dot and 16 bits of a hash of the sizes of every message and wire structure, so a size change makes a new stamp by itself. `unit_netlayout` records that hash once for every platform (a size that differs between systems would break cross-platform games): after a size change, set `kCurrent` in `tests/unit/test_netlayout.cpp`. Changes that keep sizes, such as a new bit layout inside a chunk, still need `MC2_NET_PROTOCOL_STAMP` bumped by hand.
