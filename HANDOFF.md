# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)（各里程碑在 `doc/roadmap/`）。
> 最後更新：2026-12-18

## 任務目標

- MechCommander 2 原始碼移植：跨平台（Windows、Linux、macOS）、繁中、自動更新、Mod，接著照 ROADMAP 做新的區網聯機玩法（M2–M8）。

## 目前狀態

- 已完成：
  - 移植與基礎：SDL3、GPU／GL 雙後端、三平台、Mod、影片、打包、存檔相容。
  - M1 區網聯機（N1–N9）。
  - U1–U3、測試版頻道、遊戲內下載安裝、區塊更新。
  - 繁中補丁：2,108 條譯文、遊戲內語言切換。
  - 大廳修正：整備流程、聊天、System 選單、準備與暫離。
  - Mod Studio（F1–F4）、機甲設計（多人購買自訂配置）。
- 最新測試版：[v0.1.2-test.100](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.100)（dev `435cde5`：大視窗用兩倍字形畫語言包文字、遊戲邏輯固定 60Hz 步長（A0）、本機 bot 協定 `-bot-port`（A3）、日誌結束時崩潰修正；之前 test.99 的內容都在）。
- 停止點 1＋U-a 實機測試通過（2026-11-30：雙機搜房對戰、中止任務回房間、房主斷線、各自語言訊息、區塊更新）。
- 正式版 v0.1.1 已公開（master `9c04233`，2026-12-01）。
- **M2 完成**（框架＋自動測試）：S1、S5、S4、S2、S3、S6。
- **M3 完成，等實機測試**（已併 dev）：C0 敵軍、C1 地圖 coop01、C2 目標與階段、C3 商店、C4 結算畫面、從地圖清單選合作模式、教學 7 張卡、說明書。
- **M4 G0（PoC）通過**（使用者同意在等 M3 實測時先做 G0；G1 起等 M3 回報）：`scripts/genmap_poc.py` 寫出地圖 `gen_poc`，遊戲載入時建移動資料（`code/gen/genmap.*`），敵方機甲會繞過山脊走到目標。已併 dev（test.66）。
- **聯機單位上限 96 → 255**（使用者要求，已併 dev，test.74 起）：chunk 的單位編號改 8 位元（`MC2NET-10`）；駕駛員池 256、ABL 實例 400；合作敵軍最多 120（一個隊伍的上限）。另外：音樂改成播放時解碼（換曲卡頓 60／393 ms → 3／5 ms）、彈藥更新只送有變的單位。量測工具 `MC2_NET_TRAFFIC`、`MC2_PROFILE_SIM`，聯機 `stress` 情境。

- **F14 客端斷線重連**（已併 dev，test.99）：非房主玩家掉線或當機後可以回到進行中的任務，世界不暫停、期間 AI 控制他的單位。加入時發 token（存在使用者資料夾 `rejoin.cfg`），掉線跳「重新連線」（60 秒內重試），重開遊戲主選單問要不要回去；主機重送載入資料，載入完分幀送快照（位置、裝甲、內部、致命傷、增援、建築、目標）再交回控制。連線格式變了（`unit_netlayout` 0x63b2b412）。

- **F15 任務中踢人**（已併 dev，test.99）：房主按 Esc，快速儲存鈕在聯機時變成「踢出玩家」，逐一確認（移出／下一位）。被踢者回主選單看到被踢訊息、不能重連，部隊交給 AI，其他人聊天顯示被房主移出。

## 待使用者實機確認

全部在 [doc/VERIFY_ZH.md](doc/VERIFY_ZH.md)（A 組一台電腦約 20 分鐘、B 組兩台約 40 分鐘、C 組選測），回報寫編號即可。新功能要實機看的加進去，測過的刪掉。開發不等回報（ROADMAP「驗證策略與順序」）。

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- S3 的補給站建築、空投補給箱、呼叫補給的介面等 M3 有地圖時做（核心 `coop::ResupplyArea` 已有）；S2 的「點隊友機甲看配裝細節」等 M3 設計合作整備畫面時做；之後 M4–M8、U7，見 ROADMAP。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 使用者回報的新功能先寫成任務放進 `doc/BACKLOG_ZH.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- HANDOFF 在每個重要階段完成後更新，跟該階段的改動放在同一個 commit，不單獨發 commit（使用者指定）。

## 重要決策

- 名稱：主選單的多人入口叫「多人連線」（中文介面；裡面有原版對戰和合作模式，使用者指定，2026-12-17 從「原版連機對戰」改名）。
- 聯機：主機權威星狀拓撲，協定 stamp 目前是 `MC2NET-14`，搜房共用 UDP 27015。
- M2 起（使用者指定）：
  - 新規則只套用在新模式（房間 `gameMode` ≠ 0，`IsNewGameMode()`）；原版對戰的開始條件、勝負、彈藥一律不動。
  - 新模式房間上限先維持 8 人，實測不穩再調降。
  - M2 只做框架和自動測試，不在介面露出；測試用 `MC2_GAME_MODE=coop` 開房。模式設定在 `data/coop/`（`code/coop/coopconfig.*`）。
  - 增益／狀態效果（`code/coop/modifiers.*`）只在主機計算；沒有任何單位帶效果時掛點直接跳過，原版和單人結果不變。速度、裝甲的掛點等第一個用到的功能（M6）再接。
- 玩法（M5 之後）：
  - 「改裝」取代武器特性：每台機甲一個，收解鎖費＋安裝費，換掉不退。
  - 佔領用勝利條，指揮中心被毀判負。
  - M8 不提供影像，做之前先完成 A0。
  - 順序 M5 → M6 → M7 → M8。
- 更新：
  - 平台內建 HTTPS（WinHTTP；Linux、macOS 執行時才載入 libcurl）。開發版不查更新；`MC2_UPDATE_URL` 可以指向假伺服器。
  - 資料區塊分 textures、models、archives、sound、movies、misc（另有繁中區塊），內容相同時產出的位元組也相同。
- 機甲設計：共用配置庫存在使用者資料夾 `designs/`，多人模式使用，戰役不受影響（使用者選定）。
- 畫面一律 800×600 版面拉伸填滿視窗，不加黑邊；解析度選項只列 4:3（使用者指定）。
- macOS CI 偶爾被取消：GitHub 排不到 Mac，不是程式問題。

## 測試指令

```bash
cmake -S . -B build && cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
timeout 1500 python3 scripts/run_e2e.py game --srcdata ../mc2srcdata --out e2e   # 全部端對端測試，平行（本機 4 核約 8 分鐘）
timeout 1500 python3 scripts/run_e2e.py game --only 'net-*,flows-gl'             # 只跑部分
```

- 單項腳本仍可直接跑：`run_screenshot_tests.py`、`run_flow_tests.py`（平行，`--language zh-TW` 全部用繁中跑）、`run_net_test.py --scenario ...`（每次用自己的 UDP 埠，可同時跑多個）。
- 測試預設只畫要截圖的幀（`-draw-captures-only`，截圖逐位元組相同）；`--draw-every-frame` 恢復每幀都畫。翻譯版的測試需要遊戲目錄有語言包（`scripts/build_language_pack.py game --all`）。

- 測試前要把 `build/mc2` 和 `build/out/res/libmc2res_64.so` 複製到遊戲目錄（Linux 要改名成 `libmc2res.so`，遊戲載入的是這個名字），否則會跑到舊版本，或出現 missing string res。
- ASan＋UBSan：見 `doc/dev/testing.zh-TW.md`「記憶體與未定義行為檢查」（Debug、`-fno-sanitize-recover`，執行加 `ASAN_OPTIONS=detect_leaks=0`；同時跑太多聯機情境會記憶體不足，一次 3 個）。

## 最近一次結果（2026-12-18）

- T1 錯誤回報包：選項 → 畫面 → 產生錯誤回報，或 `mc2 -report`，桌面產生 zip（最新 3 個紀錄檔、`*.cfg`、`replays/` 最新 3 個、system.txt）；`-record` 只給檔名時存到 `replays/`。新 `unit_report_bundle`、流程 `bug_report`（按鈕＋命令列各一個，檢查內容）。實機要看的：桌面位置（Windows／macOS），已加進驗證清單。
- T3 腳本 bot 打通 coop01：`scripts/coop_bot.py`（讀目標、打建築、佔領、撤離）＋ `scripts/run_coop_bot_test.py`（e2e `coop-bot`，1 人和 2 人各一場，2 人每遊戲分鐘比對主機與客戶端的目標、建築、單位）。抓到並修掉兩個 bug：合作地圖每人只有一個出生點，第二台起的機甲出生在 (0,0)（`MPDropPosition` 在出生點周圍排開）；客戶端自己判定目標、比主機晚好幾分鐘才完成（新 `MCMSG_OBJECTIVES`：新模式只由主機判定，客戶端照主機結果顯示，`CObjective::hostDecides`）。
- T2 模擬劣化網路：`MC2_NET_SIM_LAG_MS`／`MC2_NET_SIM_LOSS`（`run_net_test.py --net-lag/--net-loss`），送出前延遲、收到時丟包。新 `unit_net` 測試（120 ms、20% 掉包下 200 則可靠訊息依序到達）；e2e 多三組 `net-battle/coop/reconnect-lossy`（100 ms、3%），33 組全過。
- M8 A4 觀察（bot 協定 api 2）：`GetObservation` 回傳一個隊伍看得到的單位（自己與友軍完整含武器，敵人視線內有型號與損傷、雷達上只有位置）、目標、地圖範圍與可選的高度格點；`mc2bot.py observe`。e2e `bot` 每 5 步觀察一次仍和不觀察的軌跡相同，並檢查內容。一次觀察約 5 ms。路線圖改成不等實機回報、新增驗證清單 `doc/VERIFY_ZH.md` 也在這次提交。
- M8 A2 重播（api 4）：`-record`／`-replay`／`-replay-check`，記錄玩家或 bot 的指令、航點佇列、暫停和每 60 步的狀態雜湊；遊戲亂數改成 Visual C++ rand 序列（各平台相同、可存取狀態），mc2_07_0900、mc2_05_0600 截圖基準因此更新（只有動畫相位不同），聯機 ammo／mission 情境的補給與目標時間放寬（戰鬥結果變了）；順便修掉結算卡統計可能比主機少最後一擊（END_MISSION 帶最終擊殺與傷害，之後不再更新）。bot StepDone 帶 state_hash。e2e `replay`：bot 局、滑鼠局、即時模式都一致，竄改會報分歧。支援火力不錄（標記並擋掉），只限 `-mission` 單人任務。
- M8 A5 指令（api 3）：`SendOrders` 移動、攻擊單位／建築／地點、停止、跳躍、佔領，每道回錯誤字串；和玩家點擊同一條路（聯機客戶端交主機）。觀察加上建築。`mc2bot.py move/attack/stop`。e2e `bot` 兩輪下相同指令，檢查效果與錯誤，軌跡相同。
- M8 A3 bot 協定第一版：`-bot-port` 開本機 TCP，`proto/mc2api.proto`（Ping、GetInfo、Step、Resume、Quit），手寫編解碼（不引入 protobuf 函式庫），Python 客戶端 `scripts/mc2bot.py`。遊戲一開始就鎖步，Step 才跑。新 `unit_bot_proto`、e2e `bot`（6 秒：每次 1 步與每次 100 步跑 1500 步軌跡相同、閒置時 tick 不動、Resume、Quit）。
- M8 A0 模擬與畫面脫鉤：主迴圈改成固定步長，遊戲邏輯每步 1/60 秒；慢的一幀先補跑積欠的步數（最多 4 步，再慢就整體變慢）再畫一次，步與步之間只結算輸入不收新事件。`-fixedstep` 每步推進虛擬時鐘，新選項 `-logic-steps N`（每畫一幀跑 N 步，模擬慢機器）；腳本、截圖、`-exit-after` 的幀號都算邏輯步。`scenarioTime` 改成累加 frameLength（原本用 timeGetTime 差值）。新測試 `run_logic_steps_test.py`（e2e 的 logic-steps）：mission_commands 用 1、2、3 步各跑一次，單位軌跡 348 行完全相同。真實時間下畫面上限 60fps（沒有插值），要實機看手感。截圖 20/20 相同，ctest 35/35，e2e 28 組全過。

- 高解析度文字：查證後文字本來就跟著版面放大，問題是字形只有 800×600 的解析度、放大後粗糙。語言包每個字型多產生兩倍大的 `.x2`（原字形放大＋中文用兩倍字級重新點陣化，8 位元灰階，12 個共 16MB），視窗 ≥1.5 倍時文字改用它畫，版面不變。另修 `Image::loadBMP` 8 位元圖讀錯調色盤（從像素區讀）。新流程 `big_window_text`（1600×1200：繁中要用到 `.x2`、英文不會），流程測試的 Xvfb 改 1600×1200。英文字只有原版點陣，大視窗時仍是放大的像素。教學截圖基準 tutorial_ask／card（含繁中）更新為 1500000 C-BILLS。

- 找 bug：`abort` 偶發主機結束時 double free（崩潰堆疊在 log_file.cpp 的靜態解構，pump 執行緒在那之前已 join，根因未重現：修改前後各跑 abort 8 次與 3 次都通過）。log_file 的狀態（路徑、兩個串流、等待清單）改成永不解構，結束時不再跑這段解構。ctest 35/35，abort×3、battle、kick 通過，e2e 27 組全過。若之後在別處再看到結束時崩潰，可能是其他地方的記憶體損毀。

## 之前的結果（2026-12-17）

- 使用者回報（test.98）：主色色卡與機甲顏色相反 → 已修（介面 ARGB 顏色交給上色前轉成 BGR，選項／機甲庫／百科／聯機偏好預覽與戰場上的玩家機甲都和色卡一致；玩家預設黃色，截圖基準 mc2_01／05／07、繁中 mc2_01_hud／paused／mech_bay 已更新）。百科全書繁中說明改用 AgencyFB14（字串表覆寫字型 ID）。手把開關改成「手把：ON／OFF」。未做：作業系統 DPI 放大造成的模糊（高解析度文字見 12-18）。主選單「原版連機對戰」改名「多人連線」（使用者決定；裡面也有合作模式），相關說明與繁中手冊一併改。e2e 27 組在顏色修改後只有 shots-gpu 的 mc2_07 不符（玩家機甲變色，已更新基準）。

- 聯機拿掉暫停（使用者要求）：網路暫停（P／Pause、MCMSG_PAUSE、每人 3 次）整個移除，暫停選單照開但戰鬥不停；訊息編號保留成 `MCMSG_UNUSED_PAUSE`。連線格式變了（`kCurrent` 0x22a9f656）。battle 改成檢查按 Pause 不會暫停。ctest 35/35，e2e 27 組全過。已併入 dev，test.98 已發布，README 連結已更新。

- Release run 94（dev 332d6ba）Windows 打包測試失敗：runner 的 Git Bash 拿掉了 `unzip`。release.yml 改用 Python `zipfile` 解壓後，test.96 已發布（Linux、Windows），README 連結已更新。

- 聯機拿掉快速儲存／讀取（使用者要求）：暫停選單隱藏兩鈕、其餘往上補位，房主的「踢出玩家」在第二格並有自己的說明文字；除錯鍵的快速存讀在聯機也不動作。客端、房主截圖確認。另修：主機暫停中有人重連，重連者不知道在暫停（快照結束時補送暫停狀態）。`abort` 偶發 double free 見 2026-12-18。

- 修 F14：客端斷線超過 10 秒（主機已判定掉線）才回來時，新連線沿用舊連線編號，主機把加入請求當重複而忽略（ASan 版較慢時抓到）。現在保留給任務的空位不擋加入，`findPlayer` 先找在線的位子，已離開的位子再斷線不再重跑掉線流程。`reconnect` 改成等主機判定掉線後才重開客端。

- F15 踢人：新聯機情境 `kick`（暫停選單→踢出玩家→移出；檢查主機 booted、客端被踢對話框、沒有重連、沒有 rejoin.cfg、主機繼續且名單不變）。看過英文確認框截圖。kick、abort、hostlost、reconnect、battle、rejoin 通過，ctest 35/35。

- F14 重連：新聯機情境 `reconnect`（coop01，房主衝鋒，開戰約 20 秒殺掉客端，用同一個使用者資料夾重開→主選單「回去」→ 兩邊印 back in command，之後名單、摧毀、位置、裝甲總和和主機一致）。`hostlost` 改成要求掉線後提供重連。客端主動中止任務會清掉重連票。ctest 35/35；全套 e2e 26 項中 25 項通過，hostlost 抓到房主掉線時重連票被清掉（中止任務路徑共用），已修正並單獨重跑 hostlost、reconnect 通過。

## 下一步

1. test.100 已發布（日誌修正、高解析度文字、A0、A3）；使用者有空時照驗證清單測。
2. 照 ROADMAP 新順序繼續，不等實機：T3 bot 打通 coop01 → M4 G1 起。
3. 使用者回報驗證清單的結果時優先修。
