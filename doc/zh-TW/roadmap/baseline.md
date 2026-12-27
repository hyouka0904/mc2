# 現況盤點

[English](../../en/roadmap/baseline.md) ｜ [路線圖總覽](../roadmap.md) ｜ 暫定數值見[可調整設定](../roadmap.md#可調整設定暫定)

M2 之後會用到的既有機制。聯機現況見第 3 節，文字現況見 L 線。

## 經濟與整備

- 金錢和噸位：`LogisticsMissionInfo`、`LogisticsData`。相關函式有 `purchaseMech`、`canPurchaseMech`、`canAddMechToForceGroup`（最多 12 台）、`getMaxDropWeight`。
- 可購買清單：`<任務>purchase.fit` 的 `Components`、`Mechs`、`Pilots` 區塊。
- 價格：`compbas.csv` 加上各機甲的 variant csv。`LogisticsVariant::getCost` = 機體價 + 裝備價。

## 彈藥

- `code/mechcmd2.cpp:104` 的 `bool useUnlimitedAmmo = true;` 預設無限彈藥；啟用時 `Mover::calcAmmoTotals` 會把每種彈藥設成 `UNLIMITED_SHOTS`。
- 已有補給機制可以直接用：
  - `Mover::refit(points, used, ammoOnly)`（`code/mover.cpp:6621`）。
  - 維修車（帶 `RefitPoints` 的車輛）。
  - 維修站建築（`bldng.cpp`）。

## 可掛增益的位置

| 屬性 | 位置 |
|---|---|
| 傷害（發出） | `BattleMech::fireWeapon`、`GroundVehicle::fireWeapon` |
| 傷害（承受） | `BattleMech::handleWeaponHit`、`GroundVehicle::handleWeaponHit` |
| 命中率 | `Mover::calcAttackChance`、`BattleMech::calcAttackChance` |
| 射程 | `WeaponRanges[][]`、`calcFireRanges` |
| 速度 | `BattleMech::calcMaxSpeed`、`GroundVehicle::calcMaxSpeed` |
| 裝甲 | 機甲初始化時的 `maxArmor` / `curArmor` |
| 彈藥消耗 | `Mover::deductWeaponShot` |

## 地形與任務

- 一個任務由三部分組成：
  - `<任務>.fit`：INI 文字，含單位、隊伍、目標、腳本。
  - `<任務>.pak`：地形與地面物件。
  - `.abl` 腳本。
- 目標條件類別在 `code/objective.cpp`，例如 `CDestroyAllEnemyUnits`、`CCaptureStructure`、`CGuardSpecificUnit`。
- repo 裡**沒有地圖編輯器**，但引擎留有編輯器用的 API，可以在程式裡產生地形：
  - 建立與編輯：`Terrain::init(N, NULL)`、`MapData::newInit`、`setVertexHeight`、`MapData::setTerrain` / `setOverlay`。
  - 後處理：`calcWater`、`calcLight`、`calcTransitions`。
  - 存檔：`Terrain::save`、`tools/data_tools/pak.cpp`。
- 放單位用 `Mission::addMover`，放建築用 `GameObjectManager::addObject`。
