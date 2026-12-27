# Survey of the original

[中文版](../../zh-TW/roadmap/baseline.md) ｜ [Roadmap overview](../roadmap.md) ｜ Provisional values: [adjustable settings](../roadmap.md#adjustable-settings-provisional)

Existing mechanisms that M2 and later use. The state of LAN play is in section 3, the state of text in the L line.

## Economy and preparation

- Money and tonnage: `LogisticsMissionInfo`, `LogisticsData`. Related functions: `purchaseMech`, `canPurchaseMech`, `canAddMechToForceGroup` (at most 12), `getMaxDropWeight`.
- Purchase lists: the `Components`, `Mechs` and `Pilots` blocks of `<mission>purchase.fit`.
- Prices: `compbas.csv` plus each 'Mech's variant csv. `LogisticsVariant::getCost` = chassis price + equipment price.

## Ammo

- `bool useUnlimitedAmmo = true;` at `code/mechcmd2.cpp:104` makes ammo unlimited by default; when on, `Mover::calcAmmoTotals` sets every ammo type to `UNLIMITED_SHOTS`.
- Existing resupply that can be reused:
  - `Mover::refit(points, used, ammoOnly)` (`code/mover.cpp:6621`).
  - Repair trucks (vehicles with `RefitPoints`).
  - Repair bay buildings (`bldng.cpp`).

## Where modifiers can hook in

| Attribute | Location |
|---|---|
| Damage (dealt) | `BattleMech::fireWeapon`, `GroundVehicle::fireWeapon` |
| Damage (taken) | `BattleMech::handleWeaponHit`, `GroundVehicle::handleWeaponHit` |
| To-hit | `Mover::calcAttackChance`, `BattleMech::calcAttackChance` |
| Range | `WeaponRanges[][]`, `calcFireRanges` |
| Speed | `BattleMech::calcMaxSpeed`, `GroundVehicle::calcMaxSpeed` |
| Armour | `maxArmor` / `curArmor` when a 'Mech is set up |
| Ammo use | `Mover::deductWeaponShot` |

## Terrain and missions

- A mission has three parts:
  - `<mission>.fit`: INI text with units, teams, objectives, scripts.
  - `<mission>.pak`: terrain and ground objects.
  - `.abl` scripts.
- Objective condition classes are in `code/objective.cpp`, such as `CDestroyAllEnemyUnits`, `CCaptureStructure`, `CGuardSpecificUnit`.
- The repository has **no map editor**, but the engine keeps the editor's API, so terrain can be made in code:
  - Create and edit: `Terrain::init(N, NULL)`, `MapData::newInit`, `setVertexHeight`, `MapData::setTerrain` / `setOverlay`.
  - Post-processing: `calcWater`, `calcLight`, `calcTransitions`.
  - Saving: `Terrain::save`, `tools/data_tools/pak.cpp`.
- Units are placed with `Mission::addMover`, buildings with `GameObjectManager::addObject`.
