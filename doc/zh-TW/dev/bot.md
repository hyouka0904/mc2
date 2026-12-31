# Bot、重播與機器學習

[English](../../en/dev/bot.md) ｜ [開發說明](../DEVELOPMENT.md)

外部程式可以當玩家：讀遊戲狀態、下指令、一步一步推進遊戲。測試用它自動打完合作、闖關和對戰，機器學習可以用它讓 bot 自我對打。設計和進度見[路線圖 M8](../roadmap/m8.md)，程式位置見 [code-map](../code-map.md) 的「Bot 接口」「重播與狀態雜湊」「Headless 與 Python 套件」。

## 固定步長

遊戲邏輯每一步固定 1/60 秒（`-fixedstep <ms>` 改成固定值、主迴圈不等待），任務時間 `scenarioTime` 隨步數累加；畫面落後時一幀最多補 4 步。所以模擬不受幀率影響：同一個種子（`-seed`）在同樣的步數下得到同樣的指令，結果就相同；`-logic-steps <n>` 每幀跑 n 步（e2e `logic-steps` 檢查 1／2／3 步軌跡相同）。

## 沒有畫面執行

`-headless` 不開視窗、不播音：沒有顯示器時用 SDL 的 offscreen 影像驅動（EGL），否則開隱藏視窗；仍建一個 OpenGL 環境（遊戲要讀貼圖），只畫要截圖的幀。Mesa 軟體繪圖上 mc2_01 一分鐘遊戲時間約 2 秒。

## Bot 協定

- `mc2 -bot-port <埠>` 在 127.0.0.1 開 TCP 伺服器，一次一個客戶端。訊息是 4 位元組小端長度加 protobuf（`proto/mc2api.proto`，目前 api 8；遊戲自己編解碼，不需要 protobuf 函式庫）。
- 遊戲一啟動就在**鎖步**：客戶端送 `Step(count)` 才跑那幾步，回 `StepDone`（tick、任務時間、狀態雜湊）。`Resume` 或客戶端斷線後遊戲自己跑。
- `GetInfo`：版本、api、tick、目前任務、是否在任務中、任務結果（任務在某個 Step 中途結束時，當步回答，`mission_result` 說勝負）。
- `GetObservation`：指定隊伍（預設本機玩家的隊伍，`all` 看全部）的單位（編號、隊伍、型號、位置、朝向、裝甲、內部結構、能見度）、自己和友軍的武器（就緒、彈藥、射程）、建築、目標（含條件指到的單位 `targets`）、地圖範圍，可附地形高度格點；生成地圖有探索比例 `explored`（千分比），對戰有據點和勝利條。只給那一隊看得到的資訊，讀取不會改變遊戲。
- `SendOrders`：移動、攻擊單位／建築／地點、停止、跳躍、佔領，可選走路；每道指令回錯誤字串（空字串＝接受）。指令和玩家點擊走同一條路，聯機客戶端也會交給主機。
- 只給結構化資料，不提供畫面影像。

## Python 套件 mc2gym

`python/mc2gym`（沒有相依套件，用法見它的 [README](../../../python/mc2gym/README.md)）：

```bash
pip install -e python/mc2gym
python3 python/mc2gym/examples/scripted_bot.py game
python3 python/mc2gym/examples/selfplay.py game --runs 2
```

- `mc2gym.client`：協定客戶端（`scripts/mc2bot.py` 是給測試腳本的轉接）。
- `Mc2Env`：Gymnasium 風格的 `reset(seed)`／`step(action)`／`close()`。每次 reset 用 `-headless -fixedstep 33 -seed` 在新的使用者資料夾開遊戲；`info` 有狀態雜湊、勝負、雙方單位數和裝甲。
- `rewards`（勝負、傷害差、據點）、`policies`（隨機、腳本）、`selfplay.play_match`（兩個 policy 各控一隊）。
- 沒有提供 `gymnasium.Env` 子類別；一個環境一場遊戲，要平行就開多個環境。

## 重播與狀態雜湊

```bash
./mc2 -mission mc2_01 -record mc2_01.rec        # 記錄
./mc2 -replay mc2_01.rec                        # 開畫面重播（玩家能看、不能下指令）
./mc2 -replay mc2_01.rec -replay-check          # 在錄製結尾離開：一致回 0，分歧回 3
```

- 記錄檔是文字：玩家（滑鼠或 bot）的每道指令、航點佇列、下令時給目標的編號（watch id）、玩家移動後的鏡頭、暫停，以及每 60 步一次的狀態雜湊（單位位置、朝向、裝甲、狀態、目前指令，建築損傷、任務時間、亂數狀態）。
- 遊戲亂數是 Visual C++ 的 rand 序列（原版在 Windows 用的那個），每個平台相同；任務載入前設回錄製時的狀態。
- 限制：只支援 `-mission` 啟動的單人任務；支援火力（空襲、支援車輛）不錄，用了會標記，重播時擋掉；不同平台之間的浮點數學是否一致未驗證。
- 錯誤回報包（選項 → 畫面 → 產生錯誤回報，或 `mc2 -report`）會附上 `replays/`。

- 鏡頭看得到什麼會影響模擬，原版就是如此（砲彈從哪裡發射、打中哪裡，撤退的單位何時消失）。模擬只透過 `code/simview.*` 詢問。所以重播會跟著錄下的鏡頭走；觀看者自己移動鏡頭後就交還給他，訊息會寫出是哪一步，之後的過程可能不同。`-replay-check` 一律用錄下的鏡頭。重播時畫面大小要和錄製時相同，不同會印出警告。
- 2026-12-29 以前錄的檔案沒有目標編號和鏡頭，大多會分歧。

## 找出不一致

- 決定性被打破時（同種子同指令結果不同），`replay` 會報出從哪一步開始分歧；自我對打每步比對雜湊。
- 模擬不能讀牆鐘或即時音訊：任務腳本問音樂、語音是否在播時，回答依 WAV 長度和任務時間計算；無線電台詞用自己的亂數。也不能在繪圖時推進或歸零任何模擬狀態：bot 局很多步才畫一次。介面也不能改到模擬：由第一個詢問者定下來的值（單位從多高看出去）要由模擬每步算好（`Mover::updateSightHeights`），不能看滑鼠指到哪裡。新程式碼若讓模擬依賴畫面、音效或系統時間，`selfplay`、`replay` 會抓到。

## 由 bot 玩的端對端測試

| 測試 | 玩什麼、檢查什麼 |
|---|---|
| `gen-bot-escort`、`gen-bot-salvage`、`gen-bot-recon` | 生成地圖上的 M5 任務（護送用雙人）。bot 走在友軍車隊前面、打靠近車隊的敵人；只有旗標的主目標就去最近的未完成可選目標標記（殘骸、調查點），沒有了就掃 4×4 格（偵查）。主機 log 除了成功那行，還要有該任務的旗標（`[coop] flag convoy_done`、`salvage_done`、`scout_done`） |
| `rogue-assault`、`rogue-defense` | M6 闖關（`run_coop_bot_test.py --rogue assault|defense --levels N [--start-level L]`）：每關一局，`MC2_GAME_MODE=rogue_*`、`MC2_RUN_SEED`、`MC2_RUN_PICK=0`，主機的使用者資料夾帶到下一關，房間地圖由 run 決定。主機 log 要有每關過關、每位玩家帶進下一關的錢（`[run] <名稱> brings <n> C-Bills`）；從存好的第 3 關開始時要有選到的詛咒和套用倍率（`[run] curses on`）；每關要算出每位玩家的協同（`[run] synergy of commander 0:`），每位玩家都設 `MC2_RUN_MOD=1`，要有解鎖（第一關）、安裝和主機把改裝給單位（`[run] mod <id> on <型號> of <玩家>`）；雙人狀態比對要連續兩次都不同才算錯；客端要收到主機的 run。`--seed <hex>` 指定 run 種子，`--summary <檔案>` 每關加一行 JSON（種子、結果、C-Bills、牆鐘秒數、地圖）。`scripts/rogue_sim.py <遊戲> --mode assault|defense --runs N --out 目錄` 用它跑 N 個種子各 10 關，寫出 `levels.jsonl`、`summary.txt`（每關勝率、耗時、C-Bills；每輪過了幾關）和每輪 bot 輸出 `<種子>.txt`：平衡參考（doc/zh-TW/roadmap/m6.md R9），不是 CI 測試 |
| `selfplay` | M8 A7（`scripts/run_selfplay_test.py [--mission mc2_01] [--seconds 300]`）：`mc2gym.Mc2Env` 用 `-headless`、不設 `DISPLAY` 開 mc2_01，`mc2gym.selfplay.play_match` 讓隊伍 0 和隊伍 1 各由一個 `ScriptedPolicy` 控制（各自只看得到自己那邊）。必須有交戰、log 乾淨，同一個種子再打一場，每一步的狀態雜湊和最後的數字都要相同 |
| `versus-bot` | M7 雙人對戰（`scripts/run_versus_bot_test.py [--mode capture|annihilate|both]`）：對戰房間（`MC2_GAME_MODE=versus`）打 `gen1_v00000001_03` 和 `gen1_w00000001_03`，主機四台 Catapult，客端一台停在陣地不動。佔領：主機 bot 依 `[versus] point ... at` 的據點逐一佔領，勝利條要讀滿（`[versus] result: winner 0`）；殲滅：主機 bot 打自己的目標（摧毀對方指揮中心）。兩台機器的地圖 GUID、據點被哪一方佔領的順序、勝利條讀滿時的數字都要一致；每分鐘的狀態比對在兩人不同隊時不比目標和迷霧 |
| `versus-solo` | M7 一人對戰（`run_versus_bot_test.py --solo`）：主機一個人開兩張地圖，第 1 方要載入地圖的 AI 小隊（`[PartN] l VersusRival`，大腦 `VersusRival`，log `[versus] AI lance plays side 1`），主機 bot 仍要獲勝，最多打十局（種子 1 到 10，雙方實力相當，同一個種子的結果固定）；殲滅地圖上主機擊殺中立單位要拿到資源點數（`[versus] bounty`） |
| `versus-hand` | M7 手工對戰地圖（`run_versus_bot_test.py --hand`）：同樣的雙人對局，打 `pvp01`（佔領，用原版 CapBase Classic）和 `pvp02`（殲滅，用 Northpoint Station），兩張都由 `scripts/build_coop_maps.py` 產生 |
| `gen-bot`、`gen-bot-defense` | `run_coop_bot_test.py --map gen1_...`：腳本玩家打完生成的攻堅地圖（單人和雙人）和防守地圖；必要目標從觀察資料取（api 5 的目標帶 `targets`，即條件指到的單位和建築的監看編號），攻堅地圖最後一個必須是撤離，每台機器記錄的 `[gen] made ... guid` 必須相同。生成地圖有戰爭迷霧（M4 G9）：每台機器的 `[fog] mission end: explored` 要大於 0、主客端相差不超過 1.5%，每 30 秒的探索比例也要一致（api 6 的觀察資料有 `explored`，千分比）。`--capture 9000,16000` 存下每台機器那幾幀（lockstep 一次跑多步時跨過的幀也會拍） |
| `coop-bot` | `scripts/run_coop_bot_test.py`：腳本玩家（`scripts/coop_bot.py`，每局一個，經 `-bot-port`）單人和兩人（主機加客端，各局由自己的執行緒推進，因為加入和載入握手會在一幀裡等另一台）各打通一次 coop01。檢查主要目標依序完成、主機 log `[coop] result: success, objectives 5/5`；兩人時每遊戲分鐘比對主客端的觀察（目標狀態、被摧毀的建築和單位、自己的單位位置差在 400 以內） |

另外兩項：`bot`（`scripts/run_bot_test.py`：mc2_01 用兩種切法各跑 1500 步、其中一輪每 5 步觀察一次，單位軌跡必須相同；檢查觀察內容、指令效果和錯誤）、`replay`（`scripts/run_replay_test.py`：錄 mc2_01 的 bot 局、mc2_10、mc2_02（打到任務結束）和 mc2_12 的戰鬥、開 `MC2_SIM_OFFSCREEN` 並把鏡頭固定在地圖角落的 mc2_10（結果不可受影響）、點滑鼠並移動鏡頭的局、即時模式的局，再重播，竄改過的檔案必須報出分歧的步數）。

闖關測試用的環境變數：`MC2_GAME_MODE`、`MC2_RUN_SEED`、`MC2_RUN_PICK`、`MC2_RUN_MOD`、`MC2_RUN_TEST_HIT`（說明在 `GameOS/include/gos_env.h`）。
