# Co-op Missions

[繁體中文](../../zh-TW/manual/coop.md) ｜ [Back to README](../../../README.md)

1–4 players on the same local network (or a virtual LAN) fight a computer-controlled enemy together. Hosting, joining, the firewall and connection problems work as in a LAN skirmish: see the [LAN skirmish manual](lan-skirmish.md).

This manual covers the rules every co-op mode shares (room, budget, resupply, results) and the assault map "Carver V: Mining Base". The other co-op games have their own manuals:

- [Escort, salvage and recon](coop-missions.md): in the same Co-op Missions mode, on generated maps with fog of war.
- [Roguelike runs](roguelike.md): ten levels in a row, with money and mods carried to the next level.
- [Versus](versus.md): two players against each other (not co-op, but the room and resupply rules are the same).

## Starting a co-op mission

1. Main menu → **Multiplayer** → **Local Network** → **Host Game**, as for a skirmish.
2. In the room, open the mode box at the end of the map name row (top right) and pick **Co-op Missions**. The room loads the mode's first map, "Carver V: Mining Base", and **Load Map** then lists the co-op maps only (plus three generated maps: escort, salvage and recon). Picking another mode turns the room back into a skirmish. To find a co-op room, set the room list's **Show** button (left of Host Game) to **Co-op**.
3. The first time you enter a co-op room, the game asks whether you want the tutorial: Yes, No or Don't ask again. The **Tutorial** button at the bottom left of the room shows it again at any time.
   It walks through the room (players, team drops, mode and map, Prepare, Start Game) and the mission (objectives, the stats panel, ammo, results).
4. Once the others have joined, everyone presses **Prepare** to buy mechs and assign pilots, then **Ready** to return to the room. When everyone is ready, the host presses **Start Game**. The host may also start alone.

## Co-op room rules

- All players are on one team; the team setting does not matter.
- **Budget**: everyone gets the same budget, which shrinks as more players join (1 player 100%, 2 players 60%, 3 players 45%, 4 players 35% of 1.5 million C-Bills). When someone joins or leaves, players who already prepared prepare again.
- **Shop**: only the map's mechs (three light, three medium, three heavy) and weapons.
- **Drop weight**: 300 tons per player.
- **Limited ammo**: ammo runs out. See Resupply below.
- **Enemy force** grows with the room: about 19 units for 1 player, 30 for 2, 41 for 3, 46 for 4.
- The preparation panel on the right of the room lists every teammate's drop; click a 'Mech's name to see its loadout (read only).

## Carver V: Mining Base

After the Carver V campaign a pirate alliance took over the mining base. You are the mercenaries hired to clear them out, starting in the southwest corner.

| Phase | Primary objectives | Where |
|---|---|---|
| 1. Break the outer defenses | Destroy both turret generators (their turrets stop) | Southwest and south bases |
| 2. Take the base | Destroy both power plants; capture the supply depot | East base; the mine in the middle |
| 3. Command center | Destroy the pirate command center | Northeast base |
| 4. Extraction | Bring every surviving mech to the landing zone within 5 minutes | North of the map |

- Each phase's objectives appear once the previous phase is done (the objectives button lists them; markers show them on the map).
- The enemy sends reinforcements as each phase is completed.
- During the extraction the chat shows the time left.
- If you watched the tutorial, hint cards also show during the mission (the next one comes after a time or an event).

**Optional objectives** (they do not decide the outcome):

- Reach the trapped squad in the northwest base with any unit: a supply crate drops there.
- Destroy the three ammo dumps in the north base.

**Winning and losing**: the extraction wins. Losing all units, or running out of time during the extraction, fails the mission.

## Resupply

- **Supply depot**: once the depot in the mine is captured, select a damaged mech and right-click the depot to send it there for repairs and ammo.
- **Repair truck**: can be bought during preparation and follows the force.
- **Optional objective reward**: rescuing the trapped squad drops a supply crate in the northwest base.
- **Supply drop**: press K to drop a supply crate at the cursor. It costs 2000 resource points (kills earn them), and each player waits 90 seconds before the next one.
- **Supply crates** show on the map as an amber box with the units it can still refill ("AMMO x4"), and as a dot on the minimap. A unit with three quarters of an ammo type or less that comes next to a crate refills all its ammo; a called-in crate refills 4 units, the objective's crate 8.
- When a unit has a fifth of its ammo left, the ammo bar in its info window flashes red.

## Results screen

After the mission the screen shows:

- The outcome (accomplished or failed), the primary and optional objectives done, and a rating.
  - Rating: **S** with every primary and optional objective done, **A** with one optional objective, **B** with the primary objectives only, **D** when the mission failed.
- Every player's score, kills and damage taken.

**Next** returns to the room for another round.

## Current limits

- The assault has this one hand-made map only.
- The salvage craft and units leaving the battlefield are not synchronized yet; as in a skirmish, turn the salvage craft off.
