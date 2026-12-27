# Roguelike Runs

[繁體中文](../../zh-TW/manual/roguelike.md) ｜ [Back to README](../../../README.md)

1–4 players in co-op play ten generated levels in a row. Money, mods and curses carry over from level to level; losing a level ends the run. Hosting, resupply and the results screen are as in [co-op](coop.md).

## Two modes

| Mode | Each level |
|---|---|
| **Roguelike Assault** | Break the enemy outposts, destroy the enemy base, then bring every surviving 'Mech to the extraction zone before the time runs out. |
| **Roguelike Defense** | Enemy waves attack your base one after another (3–7 waves, more on later levels), with 30 seconds after each wave before the next. From level 5, waves 3 and later come from two directions at once. Beat every wave, keep the headquarters, and keep at least half of the base buildings and allied trucks. |

Levels 5 and 10 are harder than the rest in both modes. The maps always have fog of war (see the [escort, salvage and recon manual](coop-missions.md#fog-of-war)).

## Starting a run

1. Host a room as for co-op and pick **Roguelike Assault** or **Roguelike Defense**.
2. The room's map is always the run's next level; you cannot change it. The run panel on the right of the room shows the level, each player's money, the curses in play, your synergies and your shop.
3. The **host keeps the run**: the next time the host opens a room of the same mode, the run carries on from that level. Guests keep nothing; with another host it is a new run.
4. Losing a level or clearing level 10 ends the run. The room shows where the last run ended or that it was cleared, and a new run starts.

## Money

Each player keeps **their own** money from level to level; it is not shared with teammates:

- what you did not spend;
- your surviving 'Mechs sold back at their health ('Mechs do not carry over themselves; a damaged 'Mech brings back less, which is your repair bill);
- the level reward: 250,000 plus 50,000 per level, 60,000 per optional objective, 8,000 per kill, and 20% more of the base reward when you lost no 'Mech.

On level 1 everyone gets the room's budget; a player who joins later gets the budget of that moment.

## Shop

- Every level gives every player **their own** 'Mech shop (six 'Mechs). Rare and better 'Mechs show up more on later levels (no rare 'Mechs on level 1, legendary ones only after level 8). Weapons and pilots are as in co-op.
- **Reroll**: "Reroll your shop" in the run panel brings a new set of 'Mechs and mods. The first costs 20,000 C-Bills, each next one 1.5 times the one before, at most ten per level; the count starts over on the next level.
- About one enemy kill in four drops a supply crate (the other resupply ways are in the co-op manual).

## Synergy

When 2, 3 or 4 of your own deployed 'Mechs **share a tag**, your 'Mechs get its first, second or third step (your 'Mechs only, not your teammates'). The room shows your current synergies.

| Tag | Effect at 2 / 3 / 4 | Examples |
|---|---|---|
| Assault | damage +8 / 15 / 25% | Hunchback, Bushwacker, Thor |
| Sniper | range +10 / 18 / 25% | Catapult, Jaegermech, Hollander |
| Scout | hit chance +5 / 8 / 12% | Flea, Raven, Uller |
| Heavy | damage taken −8 / 15 / 22% | Atlas, Zeus, Highlander |
| Missile | ammo per shot −10 / 18 / 25% | Catapult, Madcat, Vulture |
| Energy | weapon heat −10 / 18 / 25% | Werewolf, Thor, Shootist |
| Command | hit chance +4 / 7 / 10% | Atlas, Cyclops |

The full list of 'Mechs and tags is in `data/coop/synergy.csv`.

## Mods

- The run panel's mod shop offers three mods each level (red ones from level 3).
- Click one to pay its **unlock fee**; it stays unlocked for the whole run. Click an unlocked mod to select it, then click a 'Mech in your drop to pay the **fitting fee**. One mod per 'Mech; right-click removes it, and fees are not refunded.
- 'Mechs are sold at the end of the level, and their mods go with them, but unlocks stay. Putting another 'Mech in that slot of your drop voids the fitting.
- Colours: green mods only gain; yellow and red ones are stronger but have a drawback.
- Some mods act on one weapon class only (the text says "lasers only" and so on), and some have an effect on hit:
  - **Splash**: other enemies near the target take part of the damage.
  - **Mark**: for a while, everyone's hits on it do more damage.
  - **Burn**: damage over time.
  - **Ion**: the target's hit chance drops sharply.
  - A mod with a drawback may make your own aim fail for a moment now and then.

There are 27 mods; their numbers are in `data/coop/mods.csv`.

## Curses

Before levels 3, 5, 7 and 9 the host picks one of three pairs (the level cannot start until they do): a curse on your side and a blessing for the enemy. They stay to the end of the run, and the room lists every pair in play.

- Curses: repairs cost 50% more, level rewards −15%, drop tonnage −10, extraction time −20%, your units take 10% more damage, hit chance −8%, weapon heat +15%.
- Blessings: enemy armour +15%, enemy hit chance +8%, enemy damage +10%, enemy range +15%, harder levels.

## Current limits

- The shop sells 'Mechs only: no weapon or armour upgrades and no supply items.
- Between defense waves you cannot pay to repair buildings.
- Destroyed 'Mechs cannot be salvaged into your inventory.
