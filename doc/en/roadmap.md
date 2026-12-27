# LAN modes and the Traditional Chinese pack: work plan

[中文版](../zh-TW/roadmap.md) ｜ [Development guide](DEVELOPMENT.md)

This document plans the next large features of the MC2 port:

- LAN games for 1–8 players (a host alone can start the new modes; original LAN skirmish is unchanged).
- LAN modes: co-op missions (assault, escort, salvage, recon), Roguelike Assault, Roguelike Defense, two-player versus (capture, annihilation). Every mode has an optional tutorial.
- A machine learning interface for training AI.
- In-game check for new versions and automatic updates.
- The Traditional Chinese pack.

Every task has a number, size, dependencies and acceptance criteria, so they can be delivered one by one.

Values and names marked "**(provisional)**" were set so development could move on; they are all in [Adjustable settings](#adjustable-settings-provisional) and can change at any time.

> **Progress (2026-12-27)**: M1, M2 and M3 are done (M3's real-machine items are in the [checklist](verify.md); M2 gained the teammate loadout view, supply crates (airdrop, K-key call, wrecks) and in-mission tutorial cards); M4 has G0–G9 (including the fog option for original maps); M5 has K1–K4 (the three missions as generated map modes); M6 has R1–R9; M7 has V1–V5 (with annihilation bounty, an AI lance for an empty side, hand-made maps pvp01 / pvp02); M8 has A0–A7 (details such as A0's frame interpolation are not done; see m8.md). The U line has U4 (signing) left; the L line is done. **On 2026-12-18 the plan stopped waiting for real-machine reports**; the order is under [Verification strategy and order](#verification-strategy-and-order-revised-2026-12-18). Where finished work differs from the plan is noted under "Done" in each milestone file; how to play is in each mode's manual (`doc/en/manual/`), settings, maps and tests in [New LAN modes](dev/modes.md) and [Bots, replays and machine learning](dev/bot.md), code locations in the [feature map](code-map.md), the current state in `HANDOFF.md`. New requests outside the roadmap are in the [backlog](backlog.md).

> Sizes: **S** ≈ under half a day, **M** ≈ 1–2 days, **L** ≈ 3–5 days, **XL** ≈ a week or more, or high risk. These are relative estimates for AI-assisted development, not exact work hours.

---

## Contents

Each milestone's tasks, acceptance criteria and completion notes are in `doc/en/roadmap/`, one file per milestone; read only the one you need.

| File | Contents | Status |
|---|---|---|
| [baseline.md](roadmap/baseline.md) | Survey: the original's economy, ammo, places to hook modifiers, terrain and missions | Reference |
| [m1.md](roadmap/m1.md) | M1 LAN foundation | ✅ |
| [m2.md](roadmap/m2.md) | M2 shared LAN systems | ✅ |
| [m3.md](roadmap/m3.md) | M3 mode one: co-op assault mission | ✅ (real-machine items in the checklist) |
| [m4.md](roadmap/m4.md) | M4 procedural terrain and mission generator | ✅ |
| [m5.md](roadmap/m5.md) | M5 more co-op missions (escort, salvage, recon) | ✅ |
| [m6.md](roadmap/m6.md) | M6 Roguelike system (mode two assault, mode three defense) | ✅ |
| [m7.md](roadmap/m7.md) | M7 two-player versus (capture, annihilation) | ✅ |
| [m8.md](roadmap/m8.md) | M8 machine learning interface | A0–A7 done |
| [l.md](roadmap/l.md) | L line: Traditional Chinese pack (parallel to M1–M8) | Done |
| [u.md](roadmap/u.md) | U line: version check and automatic updates | U4 (signing) left |

Real-machine items are all in the [checklist](verify.md).

Other sections of this file: [Verification strategy and order](#verification-strategy-and-order-revised-2026-12-18), [Overview](#1-overview), [Adjustable settings (provisional)](#adjustable-settings-provisional), [Testing and delivery](#testing-and-delivery), [Risks](#risks).

---

## Verification strategy and order (revised 2026-12-18)

The user's time is limited, so the plan **does not wait for real-machine reports**:

- **A finished milestone does not stop work.** With every automated test green (ctest, screenshots, flows, LAN, e2e) and CI green it counts as done, and the next one starts.
- **Real-machine items pile up in one list**: the [checklist](verify.md), grouped as "one computer, about 20 minutes", "two computers, about 40 minutes" and "optional"; reports give only numbers and results. New features that need a real machine are added; tested items are removed.
- **Reported problems are fixed first**, shipped in the next test build, and their numbers stay on the list for a recheck next time.
- **Automate whatever can be automated**; the T line below turns "needs a person to look" items into tests:
  - Can it be finished, are the rules right, do both sides agree → scripted bots play it (needs M8 A4 / A5).
  - Layout and text overflow → screenshot tests; I look at new screens' screenshots first.
  - LAN latency and loss → same-machine LAN tests with simulated latency.
  - Reproducing a real-machine problem → report bundles and replay files.
- Only feel, fun, per-platform drivers and installers, and real two-machine networking stay on the real-machine list.
- What needs the user's decision: merging into dev and publishing test builds (agreed each time), the designs marked "provisional" (provisional values first, change them when wanted), and U4's signing key.

### T line: verification tools (new)

| No. | Task | Size | Depends on | Acceptance |
|---|---|---|---|---|
| T1 | **Done (2026-12-18)**: report bundle: a "Make a bug report" menu item and `mc2 -report` zip the newest logs, system and graphics card info, settings and recent replays (after A2) onto the desktop | S | — | A flow test makes the zip and checks its contents |
| T2 | **Done (2026-12-18)**: simulated LAN latency and loss (`gos_net` delays / drops before sending, controlled by environment variables); the LAN scenarios `battle`, `coop`, `reconnect` each run once at 100 ms / 3% loss | S | — | LAN tests pass on the degraded network |
| T3 | **Done (2026-12-19)**: a scripted bot clears coop01 with A4 observation and A5 orders, one game with 1 player and one with 2 (two instances on one machine), checking that objectives complete in order and the results | M | A4, A5 | New e2e job; replaces most of checklist item B3 |
| T4 | Every new mode's acceptance comes with a scripted bot game (M5–M7 missions, R7 / R8, V2 / V3) | — | T3 | Written into each milestone's acceptance criteria |

### The new order

1. **M8's interface parts first** (automated test tools for the modes after it): A4 observation → A5 orders → A2 determinism and replay → T1, T2, T3. A1 (headless speed-up), A6 (Python package) and A7 come last.
2. **M4 G1–G9 terrain generator** (no longer waiting for M3 reports): G3 passability checks and a bot walking the whole map are the acceptance.
3. **M5 more co-op missions**: every mission with a bot clear test.
4. **M6 Roguelike**, **M7 two-player versus**: the same; R9 balance uses many simulated bot games.
5. **U4 signing**: waits for the user to create the key (U7 is done except the signing tests).

After each milestone I ask you to agree to merging into dev and a test build, and add the new real-machine items to the checklist; when you have time, take the latest test build through the list once.

---

## 1. Overview

### Milestones and dependencies

```
M1 LAN foundation ──► M2 shared LAN systems ──► M3 co-op mission coop01 ──► M5 more co-op missions
                                     │                                         │
          M4 terrain generator + fog ┴──────────────► M6 Roguelike ────────────┴─► M7 two-player versus ──► M8 machine learning interface

L line Chinese pack ── independent of all of the above, fits in any time
U line updates ── U1–U3 before M2, U4–U6 after M2
```

| Milestone | Contents | Playable result |
|---|---|---|
| M1 | Network transport, LAN lobby, in-game sync | Two computers play the existing multiplayer maps over LAN |
| M2 | Mode settings, new-mode rooms (1–8 players), LAN preparation, ammo limits and resupply, modifier framework, tutorial framework | Framework and automated tests (new modes not yet shown in the UI) |
| M3 | New map + co-op mission | 1–4 players clear a mission together |
| M4 | Random terrain and mission generation, fog of war, radar reveal | A different playable map every time |
| M5 | Escort, salvage and recon co-op missions | Three new co-op missions |
| M6 | Roguelike flow, shop, mods, synergies, curses | Two chained-level modes, assault and defense |
| M7 | Two-player base versus | Capture and annihilation, against a person or the AI |
| M8 | Headless, deterministic replay, external bot protocol, Python package | Programmatic bot self-play training |
| L | UTF-8 text, Chinese fonts, full translation | Fully Chinese interface |
| U | Version check, signature verification, automatic update | New version notice at start, one-click update |

### Terms

| Term | Meaning |
|---|---|
| Host | The player who opens the room; also the authoritative server that decides the simulation |
| Client | A joining player who sends orders and receives state |
| **Synergy** (provisional) | A bonus when one player's deployed 'Mechs share a tag |
| **Mod** | An upgrade fitted to one 'Mech, in three tiers: green "Tuned", yellow "Modified", red "Experimental" (names provisional); one per 'Mech |
| Curse / blessing | Late-run debuffs on the players and buffs on the enemies in Roguelike |
| Run | One whole Roguelike game, from level 1 until defeat or the end |

---

## Adjustable settings (provisional)

All of these are provisional; say when you want one changed, or edit the files in `data/coop/` yourself.

| Item | Provisional value |
|---|---|
| Name of the synergy system | **Synergy** (other candidates: tactical pact, unit insignia, attunement) |
| Synergy tags | Assault, sniper, scout, heavy, missile specialist, energy specialist, melee, command |
| Synergy thresholds | 2 / 3 / 4 'Mechs |
| Mod tier names | Green "Tuned", yellow "Modified", red "Experimental" |
| Mod prices | Unlock fee + fitting fee; green ×1, yellow ×2.5, red ×5; replacing refunds no fitting fee |
| Room size | Co-op / Roguelike 1–8 players (the original limit; lowered if unstable); versus 2 players (AI may fill an empty side) |
| Fog of war | Always on for generated maps; on original maps a lobby option, off by default |
| Capture bar | Holding only your own base adds nothing; +1 / s per neutral point, +4 / s for the enemy base; 300 wins |
| Budget share (by players) | 1 player 100%, 2 players 60%, 3 players 45%, 4 players 35% |
| Co-op enemy scaling | 1 player ×0.7, 2 ×1.0, 3 ×1.35, 4 ×1.7 |
| Tonnage upgrades | +5 tons each, price = base × 1.25^count, at most 3 per shop phase |
| Roguelike length | 10 levels; levels 5 and 10 are harder |
| Difficulty curve | Enemy budget ×1.18^(n−1), elite share 5% + 4% per level (at most 45%) |
| Curses and blessings | From level 3, every 2 levels, pick 1 of 3 pairs |
| Supply call cooldown | 90 seconds |
| Disconnect timeout | 10 seconds without a reply |
| Pauses | 3 per player per game |
| Network port | Game and discovery share UDP 27015 |
| Name translation | 'Mechs keep English names; weapons use common Chinese names |
| Co-op mission setting | After the Carver V campaign, a mercenary lance clears a pirate alliance out of a mining base |
| Update check | Background query at start, at most once per 24 hours, on by default; automatic download off by default; stable releases only |
| Internet play | No matchmaking server; "Enter IP directly" plus a virtual LAN such as Tailscale or ZeroTier (with a guide, no extra development) |

---

## Testing and delivery

- Every new LAN mode ships a **player manual in both languages** (`doc/en/manual/<mode>.md` and `doc/zh-TW/manual/<mode>.md`) and is added to the README's LAN modes table.
- At the end of each milestone:
  - All automated tests pass: ctest, screenshot, flow and LAN tests; new modes also have scripted bot games (T4).
  - CI green on three platforms.
  - Items that need a real machine are added to the [checklist](verify.md) (steps, what to look at, which logs to send back when something breaks), without stopping to wait.
- LAN tests need two computers. What I can do is automated multi-instance tests on one machine (with simulated latency, T2); real LAN tests go into group B of the checklist.
- Each finished task is committed and pushed to the work branch; merging into master and publishing releases is your decision.

---

## Risks

| Risk | Impact | Mitigation |
|---|---|---|
| Much of the original sync code is missing; `handle*` must be written from scratch | M1 takes longer | Sync only the essential unit state and damage first, add other events step by step |
| Pathfinding grids or texture transitions of generated terrain go wrong | M4 unusable | G0 proof of concept first; on failure, stitch together pieces of existing maps |
| Noticeable client latency under host authority | Poor feel | LAN latency is low; if needed, clients show their own orders predicted |
| Chinese fonts hard to read at small sizes | Poor readability | Larger font sizes, text boxes that scale, layout changes where needed |
| Mods and synergies blow up the numbers | Broken balance | All values in csv; R9 automated simulation helps tuning |
| Update files replaced by malware (account stolen) | Players' computers compromised | U4 signs with minisign, the private key only in an Actions secret; no install when verification fails |
| A failed automatic update leaves the game unable to start | Players cannot play | Back up saves before updating; the portable build keeps `.old` to roll back; any failed step falls back to manual download |
| Mismatched game data versions desync LAN games | Mysterious desyncs | Compare data hashes in the handshake; refuse to join on mismatch |
