# Support

In a mission the player spends resource points on the support palette: strikes from the air and vehicles flown in by a transport.

## Sub-features

- `support-airstrike` hits a spot the units see; an unseen spot gets a smaller, scattered strike.
- `support-probe` shows an area for a while.
- `support-vehicle` flies in fixed artillery, repair truck, scout 'copter or minelayer.
- `support-repair` repairs a damaged 'Mech with the truck.
- `support-save` keeps a transport in the air through Quick Save and Quick Load.
- `support-recovery` puts a disabled 'Mech back under a pilot.

## How to get to it (user POV)

- In a mission, the support tab at the lower left (78, 405), then a button, then a place on the map.
- Keypad `*` air strike, keypad `/` sensor probe.

## Driving it with drive.py

Preconditions:

- `mc2_01`: 22000 points, every button enabled.

- **Vehicles and a seen strike.** Run `$V flow support_units`. Frame 1000 has the artillery piece, 1600 the scout 'copter, 2200 the minelayer, 2600 the explosion that destroys the artillery; the points fall to 1000.
- **Unseen strike and probe.** Run `$V flow airstrike`: the log has `small strike called (out of sight)` and `sensor strike called`.
- **Repair and recovery.** Run `$V flow support_repair support_recovery`: the truck gets the repair order; the lost 'Mech has the new pilot `MEAT`.
- **Save during the flight.** Run `$V flow save_transport save_transport_leaving`. In the first, `vehicle 120 arrived` comes twice, at the same mission time; in the second it comes once, and `transport of commander 0 gone` once before and once after `Loaded game`.
- **Proof.** The `sheet.png` files and the `[support]` and `[artillery]` lines.

## Gotchas

- Buttons: Airstrike (24, 458), Fixed Artillery (64, 458), Sensor Probe (104, 458), Repair Truck (144, 458), Scout 'Copter (24, 510), Minelayer (64, 510), Salvage Craft (104, 510), Cancel (144, 510).
- One transport at a time: the palette is grey until the log says `[support] transport of commander 0 gone`, 300 to 400 frames after the call of a vehicle.
- Vehicles need a place the lance sees. A script that leaves the pointer at the window's edge scrolls away from it: start with `1 move 300 200`.
- Repair and recovery damage the 'Mech with a debug key first (Alt+6, Alt+0).
- The bomber is light grey in every run; another color means its paint was not set.
- Mines and the artillery piece: `$V flow minelayer fixed_artillery`. Both take their order with V and a click; the piece has a minimum range.
