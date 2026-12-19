# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)（各里程碑在 `doc/roadmap/`）。
> 最後更新：2026-12-19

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

- **M4 G1–G8 完成**（未併 dev）：`code/gen/mapgen.*` 純整數生成器，地圖名稱 `gen1_<a|d><種子>_<關卡>` 就是規格，每台機器第一次讀到時自己生成（檔案提供者掛在 `gos_ModResolvePath`），GUID 是內容雜湊，不一致會在房間就被擋；`mc2 -genmap` 預覽。bot 打完攻堅（單人、雙人）和防守地圖。
- **M5 護送、回收、偵查完成**（未併 dev）：做成生成器模式 `gen1_e|s|r`，主機在 `code/coop/coopgoals.cpp` 判斷並設旗標，目標照原版同步；合作地圖清單固定列三張，各有 4 張教學卡。bot 在關卡 2–6、1–2 人都打通。
- **M6 闖關第一版**（未併 dev）：R1 run 流程（主機存 `<模式>.run`、房間地圖 `gen1_x|z` 跟著關卡、`MCMSG_RUN` 給客端看）、R2 每人金錢帶到下一關、R6 詛咒與祝福（房主三選一、主機套倍率）、R7／R8 用 M4 的攻堅、防守地圖、R3 每關生成自己的商店（全隊共用）、R4 協同（每人自己的機甲同標籤 2/3/4 台，主機套倍率，房間顯示）、R5 改裝（數值類 11 個，房間買、主機驗證扣錢）、R9 教學（兩個模式各 7 張卡）、平衡總表與 `scripts/rogue_sim.py` 模擬（結果和調參建議在 m6.md R9）。還沒做：R3 每人商店與重抽、R5 的武器類別與特殊效果、R8 波次防守。細節見 `doc/roadmap/m6.md`。
- **M7 雙人對戰第一版**（未併 dev）：生成器的點對稱模式 `gen1_v`（佔領：雙方陣地＋3 個中立據點、勝利條）和 `gen1_w`（殲滅），房間清單「雙人對戰」下列兩張。據點與勝利條只在主機推進（`code/coop/versus*.cpp`），`MCMSG_VERSUS` 送客端；每一隊的目標都由主機送（`MCMSG_OBJECTIVES` 每隊一份）；對戰房間第 k 位玩家是第 k 方、出生在自己陣地；頂端 HUD、教學卡。還沒做：手工地圖、殲滅的獎金／增援點數、空位放 AI。連線格式變了（`unit_netlayout` 0xd06bcc51）。
- **M8 完成 A1、A6、A7**（未併 dev）：`-headless`（無顯示器用 offscreen 驅動、不播音）；Python 套件 `python/mc2gym`（`Mc2Env` 的 reset／step、內建 reward、隨機／腳本 policy、自我對打 `play_match`，協定 api 7 加對戰據點與勝利條）；e2e／CI `selfplay` 無顯示器跑兩次自我對打比對每步雜湊。順便修掉兩個不一致：無線電台詞選擇用了模擬亂數（播不播取決於音效執行緒，同指令不同結果，重播也受影響），改用自己的亂數；主機在任務結束後仍累計擊殺，結算卡比客端多（改成結束後不再累計，和傷害統計一樣）。
- **M4 G9 戰爭迷霧完成**（未併 dev）：生成地圖一律開迷霧，主機每 0.5 秒標記各隊已探索格、`MCMSG_FOG` 送給客端；地形變暗／全黑、小地圖暗色格。原版地圖的大廳選項沒做。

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

## 最近一次結果（2026-12-19）

- M8 A1／A6／A7：自我對打在 6 個佔滿 CPU 的程序下並行跑 3 次，每步雜湊都相同（修無線電亂數前第 33–50 步就分歧）；mc2gym 可 `pip install`；net-mission／ammo 的擊殺數主客一致；net-ammo 補給檢查窗口改成實際的 60 秒（A2 時漏改，之前碰巧通過）。ctest 43/43，e2e 43/43 綠（427 s）
- M7：`unit_versus`、`unit_mapgen`（對戰地圖完全對稱、單位數成雙）；e2e `versus-bot` 兩種模式主機 bot 都獲勝（佔領 290 秒勝利條讀滿），兩台的據點歸屬順序、勝利條數字、地圖 GUID 一致；客端 HUD 截圖確認。測試的教學關閉位元 254 → 1022（多了兩張對戰地圖）；雙人比對在不同隊時不比目標和迷霧。e2e 42/42 綠（465 s）
- M6 R9：`scripts/rogue_sim.py` 突擊、防守各 3 輪（結果和調參建議在 m6.md R9：前期太簡單、加強關太難、錢用不完）。模擬抓到並修掉：祝福「難度 +1」選完房間地圖沒換（房主開不了局）、客端加入時主機沒馬上送 run；bot 全滅後改成跑到任務結束才離開。教學卡兩組、`button?` 選擇性按鈕。ctest 43/43，rogue 雙人（突擊 2 關、防守從第 3 關打 2 關）通過。
- M6：`unit_run`；bot 連打兩關（突擊單人、雙人；防守單人）、從第 3 關選詛咒再打兩關（雙人）都過關，錢正確帶到下一關，客端收到 run。修掉：地圖名稱原本用大寫 A／D 區分闖關，但遊戲的檔名會轉小寫，生成出來變成合作地圖（改用 x／z）；兩位「Unnamed Player」共用一份錢（同名自動編號）；房主先進房拿到單人預算（第 1 關一律用目前預算）。闖關噸位 250 → 300（250 噸只能買 3 台 Catapult，第 2 關打不過）。ctest 40/40，e2e 41 組全過。
- M5：三種任務的 bot 在關卡 2–6、1–2 人十多場全部打通（護送 4/4 抵達、回收 3/5 後撤離、偵查 24% 約 400–670 秒）。偵查失敗會結束任務（結束判定用牆鐘 0.5 秒，lockstep 加速時換成數百遊戲秒的尾巴，實機不受影響）。ctest 39/39，e2e 39 組全過（另修 stdout／stderr 同寫一個檔時行被切開）。
- M4 G9：`unit_foggrid`；bot api 6（`explored`）；gen-bot 檢查主客端探索比例一致（gen1_a00000099_02 兩邊 16.7%）。截圖確認地形與小地圖迷霧；順便修 lockstep 一次跑多步時 `-capture-frames` 跨過的幀拍不到（`capture_in`）。小地圖改用三角形畫（`gos_DrawQuads` 在這個引擎不畫任何東西）。ctest 39/39，e2e 36 組全過。
- M4 G1–G8：五種地貌＋山脈、色圖、A* 道路、整數坡度的可通行檔 `.pass`、4 向連通檢查（失敗換種子）、建築模板、依預算抽敵軍、攻堅／防守目標、難度曲線。bot 協定 api 5（目標帶 `targets`）。`unit_mapgen`（200 個種子 0 次重試、固定種子內容雜湊）；e2e `gen-bot`（gen1_a00000099_02 單人＋雙人，兩邊 GUID 相同）、`gen-bot-defense`。
- 雙人 bot 測試抓到三個聯機崩潰並修掉：客端砲塔打偏時 `RandomNumber(0)` 除以零（原版 bug）；任務結束後遲到的目標訊息碰到已釋放的介面；客端下令攻擊的目標在主機已經消失（主機丟掉這種指令）。

## 之前的結果（2026-12-18）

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

## 下一步

1. test.100 已發布（日誌修正、高解析度文字、A0、A3）；使用者有空時照驗證清單測。
2. M1–M8 的不需實機部分都做完了；剩下等實機驗證（`doc/VERIFY_ZH.md`）和各里程碑檔案裡列的「還沒做」項目，等使用者挑。
3. 使用者回報驗證清單的結果時優先修。
