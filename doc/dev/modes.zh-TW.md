# 新聯機模式（合作、闖關、對戰）

[English](modes.md) ｜ [開發說明](../DEVELOPMENT.zh-TW.md)

原版對戰以外的聯機模式怎麼設定、怎麼產生地圖、怎麼測試。玩法見各模式的說明書（README 的說明書表），設計與進度見[路線圖](../ROADMAP_MULTIPLAYER_ZH.md) M2–M7，程式位置見 [code-map](../code-map.md)。

## 共通規則

- 房間的模式是 `MissionSettings.gameMode`（0＝原版對戰）。新規則只在新模式生效（`IsNewGameMode()`，集中在 `code/coop/gamerules.*`）；原版對戰的開始條件、勝負、彈藥一律不動。
- **主機權威**：目標、據點、勝利條、迷霧的已探索格、闖關的金錢和改裝都只由主機判斷，再用 `MCMSG_*` 送給客端（`MCMSG_OBJECTIVES`、`MCMSG_VERSUS`、`MCMSG_FOG`、`MCMSG_RUN`、`MCMSG_RESUPPLY`）。客端只顯示，所以兩台機器不會各算各的。
- 增益和狀態效果（協同、改裝、詛咒）只在主機算（`code/coop/modifiers.*`）；沒有單位帶效果時掛鉤直接跳過，原版和單人結果不變。
- 地圖 `.fit` 的 `[MissionSettings] GameMode` 決定房間換成哪個模式；房間的地圖清單依模式分類（`code/mploadmap.cpp`）。

## 設定檔

改數字後重開遊戲即可，不用重新建置。

| 檔案 | 內容 |
|---|---|
| `data/coop/coop_modes.fit` | 各模式的人數、預算、噸位、彈藥、補給方式、商店、預設地圖 |
| `data/coop/budget.csv` | 依人數縮放的預算比例 |
| `data/coop/rogue.fit` | 闖關：關數、加強關、獎金、詛咒倍率、重抽費用 |
| `data/coop/synergy.csv` | 闖關：機甲的協同標籤和每段效果 |
| `data/coop/mods.csv` | 闖關：改裝（等級、費用、效果、武器類別、命中效果） |
| `data/coop/pvp.fit` | 對戰：佔領速度、勝利條、據點半徑；殲滅獎金 |
| `data/tutorial/*.fit` | 各模式的教學卡（文字是 `IDS_TUT_*` 字串，可以依時間或事件換下一張） |

## 地圖

### 生成地圖

地圖名稱就是規格：`gen1_<字母><種子 8 位 16 進位>_<關卡 2 位>`。字母：`a` 攻堅、`d` 防守、`e` 護送、`s` 回收、`r` 偵查、`v` 佔領、`w` 殲滅；闖關用 `x`（突擊）、`z`（波次防守）。每台機器第一次讀到這個名字的檔案時自己生成（`code/gen/mapgen.*`，只用整數運算，寫到使用者資料夾 `generated/`），GUID 是內容雜湊，客端產生的不同就不能在房間準備。生成時會檢查連通性，失敗就換種子。

```bash
./mc2 -genmap 0x2a 3 escort out/      # 寫出地圖和 512 像素俯視預覽 <名稱>.preview.tga
```

種子可寫十進位或 `0x` 開頭的十六進位。模式：`assault`、`defense`、`escort`、`salvage`、`recon`、`capture`、`annihilate`，關卡 1–99。生成地圖一律有戰爭迷霧（`[MissionSettings] FogOfWar`）。

### 合作地圖

合作地圖不放在 repo 裡：`scripts/build_coop_maps.py <mc2srcdata> <game>` 用原版多人地圖加上 `scripts/coop_maps/<名稱>.json` 的配置，產生 `data/missions/<名稱>.fit` 和 `.pak`。地形、水面、地表色圖和樹木沿用原圖，配置檔指定：

- `anchors`：具名座標點，其他項目用 `"at"` 加上 `dx`/`dy` 參照。
- `objects`：新增的建築和砲塔（物件編號取自 `object2.pak`，第 7 隊是敵軍；`parent` 把砲塔連到控制塔、控制塔連到發電機）；`swaps`：把原圖的物件換成別的類型（用索引指定；不刪除物件，因為地圖記錄了它們佔的格子）。
- `units`：敵軍（`tier`：玩家人數達到這個值才出現；`brain`：`CoopGuard`，或 `CoopWave` 加上觸發目標 `trigger` 和目的地 `target`）；`drop_zones`：玩家出生點。
- `objectives`：原版的目標系統（`DestroySpecificStructure`、`CaptureSpecificStructure`、`MoveAnyUnitToArea`、`MoveAllSurvivingMechsToArea`、`BooleanFlagIsSet`；動作 `SetBooleanFlag`、`DisplayResourceTextMessage`），用旗標串起各階段。
- `coop`：`[CoopMission]` 的設定（`ExtractionObjective`、`ExtractionTime`、`ResupplyObjective`）；`settings`：`[MissionSettings]` 的設定，例如 `GameMode = "coop"` 和 `PurchaseFile`。
- 對戰地圖（M7，`pvp01`、`pvp02`）：`versus` 寫 `[Versus]`（`mode` 是 capture 或 annihilate，`points` 的陣地據點用 `base` 標是哪一方的）；物件、`swaps` 和目標可以帶 `team` 0 或 1；`claims` 把某點 `radius` 內原圖的砲塔、閘門和它們的控制站歸給一方（沒有主人的砲塔會打所有人）；`rival: <方>` 的單位是那一方沒有玩家時上場的 AI 小隊（大腦 `VersusRival`，走向 `target`）；出生點第 k 格是第 k % 2 方。

### 測試地圖 gen_poc（M4 G0）

`scripts/genmap_poc.py <mc2srcdata> <game> [--seed N]` 從零寫出測試地圖 `gen_poc`：地形高度（從南邊伸出的山脊加隨機小丘）、地表色圖、合作模式 `.fit`（四個出生點、一台用 `GoTarget` 腳本的敵方機甲，`data/missions/warriors/gotarget.abl`）和空的移動資料。`.fit` 寫了 `[MissionSettings] b GeneratedMap = TRUE`，遊戲載入時才建移動資料（`code/gen/genmap.*`：地圖邊緣或坡度超過 33 度的格子不可通行，這個值和原版地圖吻合）。`prepare_game_dir.sh` 不會產生它，跑聯機 `genmap` 前要先執行。`MC2_TRACK_UNITS=<秒>` 會定時記下每個單位的位置（`[track]`）。`--stress N` 另外寫出 `gen_stress`：同一塊地形，N 台敵方機甲（最多 120，一個隊伍的上限）朝玩家出生點前進，聯機 `stress` 用它。


## 測試

- 不經房間介面測試新規則：`MC2_GAME_MODE=coop`（或其他模式）讓原版地圖的房間套用新模式規則。
- 聯機情境（`scripts/run_net_test.py --scenario coop|ammo|tutorial|mission|genmap|stress|...`）見[區網聯機](multiplayer.zh-TW.md#測試)。
- 由 bot 打完整局的測試（`coop-bot`、`gen-bot*`、`rogue-*`、`versus-*`）見 [Bot、重播與機器學習](bot.zh-TW.md#由-bot-玩的端對端測試)。
- 單元測試：`unit_coopconfig`、`unit_modifiers`、`unit_tutorial`、`unit_mapgen`、`unit_run`、`unit_synergy`、`unit_runmods`、`unit_versus`、`unit_foggrid`、`unit_resupply`。
- 闖關平衡：`scripts/rogue_sim.py <遊戲> --mode assault|defense --runs N --out 目錄` 讓 bot 打 N 個種子各 10 關，寫出每關勝率、耗時、C-Bills（結果和調參建議在[路線圖 M6 R9](../roadmap/m6.md)）。
