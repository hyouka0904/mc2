# Escort, Salvage and Recon

[繁體中文](../../zh-TW/manual/coop-missions.md) ｜ [Back to README](../../../README.md)

Three co-op missions in which 1–4 players fight a computer-controlled enemy together. Hosting, budget, shop, resupply and the results screen are as in the [co-op manual](coop.md); this page covers only each mission's own rules.

## Starting one

1. Host a room as for co-op and pick the **Co-op Missions** mode.
2. The room's **Load Map** lists:
   - Generated Escort
   - Generated Salvage
   - Generated Recon

   The game generates these maps from their names, and every computer generates exactly the same map.
3. The first time you play each mission, the game asks whether you want its tutorial (four hint cards each).

These three maps always have **fog of war** (see below).

## Escort

A convoy of four vehicles (transports, a fuel tanker and an APC) starts with you and must drive along the road to the depot at the blue marker.

- The convoy waits until one of your 'Mechs is close, and moves on to the next road point only when all vehicles have reached the last one.
- It stops when enemies come near. Under fire, with none of you nearby, it drives to your nearest 'Mech.
- Ambushes wait along the road, and reinforcements head for the convoy's route later. Keep a little ahead and clear the way.
- The chat reports lost vehicles and the distance left.
- **Win**: as many vehicles arrive as the objective says (2 of 4; 3 on higher levels).
- **Lose**: too many vehicles are lost to reach that number.
- **Optional goal**: every vehicle arrives.
- Watch the fuel tanker: its explosion is large, so keep the convoy out of heavy fire.

## Salvage

Five to seven disabled enemy 'Mechs lie around the map, each with its own marker.

- **To recover a wreck**, keep one of your 'Mechs next to it (within about 250) for 6 seconds in total. Enemies nearby do not stop it, but they will shoot.
- Recovering wrecks calls in enemy reinforcements.
- Each wreck is an optional goal; one of them is a heavy 'Mech (an Atlas on higher levels) worth more.
- **Win**: once enough wrecks are recovered (all but one), the extraction timer starts: bring every surviving 'Mech to the landing zone in time.
- **Lose**: your force is wiped out, or the extraction time runs out.

## Recon

The map starts dark. Map a set share of it (24%) within 20 minutes, then extract.

- The chat reports progress every 10% and warns at 5 minutes, 2 minutes, 1 minute and 30 seconds left.
- **Radar stations** watch the area. When your units enter their range you are spotted and enemy reinforcements come: destroy the radar or keep out of its range.
- **Survey points** are optional goals that lead you across the map. Split up to see more at once.
- 'Mechs with better sensors see farther (see below), so recon is where good sensors pay off.
- **Win**: after mapping enough, bring every surviving 'Mech to the landing zone.
- **Lose**: the time runs out, or your force is wiped out.

## Fog of war

- The map lights up only where your units have looked. Places seen before but with no unit nearby turn dim, and enemies show only while one of your units can see them. The minimap works the same way.
- The team shares what it has explored: you see what your teammates saw.
- Each unit's sight depends on its sensor: about 5 vertices without one, standard 5, extended 8, advanced 10, Cyclops 12.
- Skirmish rooms of the original multiplayer game can have fog too: the host ticks **Fog of War** at the bottom left of the room. The co-op assault "Carver V: Mining Base" has no fog.

## Current limits

- Each mission has one fixed map (fixed seed and difficulty); roguelike runs use the same generator for many more levels, see the [roguelike manual](roguelike.md).
- Salvage does not use the original salvage craft, and recovered 'Mechs do not join your inventory.
