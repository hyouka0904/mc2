# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)（各里程碑在 `doc/roadmap/`）。
> 最後更新：2026-12-25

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
- 最新測試版：[v0.1.2-test.103](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.103)（dev `b18a455`：路線圖收尾（原版地圖迷霧勾選、看隊友配裝、補給箱、任務教學卡）、找 bug 修正（護送車隊連環爆炸、零件 form 未初始化、補給箱滿時移位、教學卡誤出現、配裝視窗沒關、clang／MSVC 縮窄轉換）；test.102 建置失敗未發布）。
- 停止點 1＋U-a 實機測試通過（2026-11-30：雙機搜房對戰、中止任務回房間、房主斷線、各自語言訊息、區塊更新）。
- 正式版 v0.1.1 已公開（master `9c04233`，2026-12-01）。
- **M2 完成**（框架＋自動測試）：S1、S5、S4、S2、S3、S6。房間全隊配置點機甲名稱看唯讀配裝。補給箱：空投（合作地圖目標）、K 鍵呼叫（花資源點數、冷卻 90 秒）、闖關殘骸掉落（`code/coop/resupply*`，`MCMSG_RESUPPLY`，`unit_netlayout` 0xfbf233c1）。教學卡可以放在任務中（時間或事件換下一張）。
- **M3 完成，等實機測試**（已併 dev）：C0 敵軍、C1 地圖 coop01、C2 目標與階段、C3 商店、C4 結算畫面、從地圖清單選合作模式、教學 7 張卡、說明書。
- **M4 G0（PoC）通過**（使用者同意在等 M3 實測時先做 G0；G1 起等 M3 回報）：`scripts/genmap_poc.py` 寫出地圖 `gen_poc`，遊戲載入時建移動資料（`code/gen/genmap.*`），敵方機甲會繞過山脊走到目標。已併 dev（test.66）。
- **聯機單位上限 96 → 255**（使用者要求，已併 dev，test.74 起）：chunk 的單位編號改 8 位元（`MC2NET-10`）；駕駛員池 256、ABL 實例 400；合作敵軍最多 120（一個隊伍的上限）。另外：音樂改成播放時解碼（換曲卡頓 60／393 ms → 3／5 ms）、彈藥更新只送有變的單位。量測工具 `MC2_NET_TRAFFIC`、`MC2_PROFILE_SIM`，聯機 `stress` 情境。

- **M4 G1–G8 完成**：`code/gen/mapgen.*` 純整數生成器，地圖名稱 `gen1_<a|d><種子>_<關卡>` 就是規格，每台機器第一次讀到時自己生成（檔案提供者掛在 `gos_ModResolvePath`），GUID 是內容雜湊，不一致會在房間就被擋；`mc2 -genmap` 預覽。bot 打完攻堅（單人、雙人）和防守地圖。
- **M5 護送、回收、偵查完成**：做成生成器模式 `gen1_e|s|r`，主機在 `code/coop/coopgoals.cpp` 判斷並設旗標，目標照原版同步；合作地圖清單固定列三張，各有 4 張教學卡。bot 在關卡 2–6、1–2 人都打通。
- **M6 闖關第一版**：R1 run 流程（主機存 `<模式>.run`、房間地圖 `gen1_x|z` 跟著關卡、`MCMSG_RUN` 給客端看）、R2 每人金錢帶到下一關、R6 詛咒與祝福（房主三選一、主機套倍率）、R7 用 M4 的攻堅地圖、R8 波次防守（一波全滅後 30 秒下一波，保護基地建築和友軍卡車）、R3 每人各自的商店（每關生成、可花錢重抽）、R4 協同（每人自己的機甲同標籤 2/3/4 台，主機套倍率，房間顯示）、R5 改裝（27 個：數值類，加上只作用一種武器類別、有濺射／標記／點燃／離子等命中效果的武器改裝；房間買、主機驗證扣錢）、R9 教學（兩個模式各 7 張卡）、平衡總表與 `scripts/rogue_sim.py` 模擬（結果和調參建議在 m6.md R9）。M6 全部完成。細節見 `doc/roadmap/m6.md`。
- **M7 雙人對戰第一版**：生成器的點對稱模式 `gen1_v`（佔領：雙方陣地＋3 個中立據點、勝利條）和 `gen1_w`（殲滅），房間清單「雙人對戰」下列兩張。據點與勝利條只在主機推進（`code/coop/versus*.cpp`），`MCMSG_VERSUS` 送客端；每一隊的目標都由主機送（`MCMSG_OBJECTIVES` 每隊一份）；對戰房間第 k 位玩家是第 k 方、出生在自己陣地；頂端 HUD、教學卡；殲滅擊殺中立單位給資源點數；沒有玩家的一方由地圖的 AI 小隊上（房主可以一個人開）；手工地圖 `pvp01`（佔領）、`pvp02`（殲滅）。M7 全部完成。連線格式變了（M7 時 `unit_netlayout` 0x5b6187c5）。
- **M8 完成 A1、A6、A7**：`-headless`（無顯示器用 offscreen 驅動、不播音）；Python 套件 `python/mc2gym`（`Mc2Env` 的 reset／step、內建 reward、隨機／腳本 policy、自我對打 `play_match`，協定 api 7 加對戰據點與勝利條）；e2e／CI `selfplay` 無顯示器跑兩次自我對打比對每步雜湊。順便修掉兩個不一致：無線電台詞選擇用了模擬亂數（播不播取決於音效執行緒，同指令不同結果，重播也受影響），改用自己的亂數；主機在任務結束後仍累計擊殺，結算卡比客端多（改成結束後不再累計，和傷害統計一樣）。
- **M4 G9 戰爭迷霧完成**：生成地圖一律開迷霧，主機每 0.5 秒標記各隊已探索格、`MCMSG_FOG` 送給客端；地形變暗／全黑、小地圖暗色格。原版房間左下有「戰爭迷霧」勾選框（房主，`MC2NET-15`）。

- **F14 客端斷線重連**（已併 dev，test.99）：非房主玩家掉線或當機後可以回到進行中的任務，世界不暫停、期間 AI 控制他的單位。加入時發 token（存在使用者資料夾 `rejoin.cfg`），掉線跳「重新連線」（60 秒內重試），重開遊戲主選單問要不要回去；主機重送載入資料，載入完分幀送快照（位置、裝甲、內部、致命傷、增援、建築、目標）再交回控制。連線格式變了（`unit_netlayout` 0x63b2b412）。

- **F15 任務中踢人**（已併 dev，test.99）：房主按 Esc，快速儲存鈕在聯機時變成「踢出玩家」，逐一確認（移出／下一位）。被踢者回主選單看到被踢訊息、不能重連，部隊交給 AI，其他人聊天顯示被房主移出。

## 待使用者實機確認

全部在 [doc/VERIFY_ZH.md](doc/VERIFY_ZH.md)（A 組一台電腦約 20 分鐘、B 組兩台約 40 分鐘、C 組選測），回報寫編號即可。新功能要實機看的加進去，測過的刪掉。開發不等回報（ROADMAP「驗證策略與順序」）。

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- 路線圖上除了 U4 都做完了（2026-12-25：迷霧勾選框、隊友配裝查看、補給箱、任務中的教學卡）；M8 A0 的畫面內插等細項見 m8.md。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 使用者回報的新功能先寫成任務放進 `doc/BACKLOG_ZH.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- HANDOFF 在每個重要階段完成後更新，跟該階段的改動放在同一個 commit，不單獨發 commit（使用者指定）。

## 重要決策

- 名稱：主選單的多人入口叫「多人連線」（中文介面；裡面有原版對戰和合作模式，使用者指定，2026-12-17 從「原版連機對戰」改名）。
- 聯機：主機權威星狀拓撲，協定 stamp 目前是 `MC2NET-15`（房間的戰爭迷霧選項），搜房共用 UDP 27015。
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

## 最近一次結果（2026-12-25，找 bug）

- 修掉：零件表未知形式的列 form 未初始化（UBSan，闖關武器分類讀到）；補給箱滿時整排移位（所有箱子重新公告）；任務教學卡在別的模式／跳過教學後仍出現；房間重開時隊友配裝視窗沒關；護送車隊擠在一起，油罐車爆炸（半徑 200）一秒內連帶炸光整隊（gen-bot-escort 偶發失敗的原因，間距改 300 兩列）；測試 bot 也會打讓車隊停下的敵人（800 內）。
- ASan＋UBSan 全部 e2e（修正後重跑失敗組全過；shots-gpu 的 mc2_05 差 0.5% 是 Debug 版畫面差異）；護送雙人連跑 30 次全過；ctest 44/44；e2e 45/45 綠。

## 之前的結果（2026-12-25，路線圖收尾）

- ctest 44/44；全部 e2e 45 組綠（容器重開後要重裝 glslang-tools、spirv-tools、spirv-cross、mesa-vulkan-drivers、libegl1、fonts-noto-cjk，否則 gpu 組和 zh-TW 組會失敗）；gen-bot-escort 第一次偶發沒護送到（負載下），之後連跑 4 次都過；rogue 對局有殘骸補給箱。

## 之前的結果（2026-12-20，找 bug）

- ASan／UBSan 跑全部 e2e、ASan 自我對打（mc2_04／07／11 各 300 秒兩次）、clang 全庫警告、clang-tidy 掃新程式碼，修掉：
  - log 寫檔執行緒（和更新下載執行緒）用全域 `new` 時配到主執行緒當下 push 的 heap，任務 heap 銷毀後還在用（use-after-free）；current heap 改成只對主執行緒有效。之前 `abort` 偶發的結束時 double free 很可能就是這個。
  - 炮塔打機甲背面時用裝甲位置當 body 陣列索引（越界）；任務腳本音樂／語音判斷看即時混音器（音樂播完的時間點取決於牆鐘、關音樂的人看到不同狀態），腳本因此多抽或少抽模擬亂數，重播與 bot 對局分歧；改成依 WAV 長度和 scenarioTime 的「腳本看到的狀態」。
  - `-mission` 名稱不存在時 release 版崩潰（改成印訊息、exit 2）；notationfile 巨集展開緩衝區超出作用域；mc2gym reset 失敗留下遊戲程序；`MissionInterfaceManager::update` 的 mouseY 自我指定；ABL 鏡頭目標消失時解參考 NULL；碎片雲邊界框漏看一半碎片；`getFileMTime` 未初始化；mapgen 參數求值順序（clang 與 gcc／MSVC 不同）；foggrid `kMaxSide` 缺定義。
- ASan 自我對打跑完全部 24 個戰役任務（各 300 秒兩次，雜湊一致）；mc2_20 抓到 ABL 陣列指定用 `strlen` 決定複製長度（整數／實數陣列、塞滿的字元陣列都會讀過頭，整數陣列也只複製到第一個 0 位元組）：改成字元陣列看兩邊大小、其他陣列整份複製；傳值陣列參數也不再讀過字串常值的結尾。
- bot 協定 api 8：`-mission` 任務在一個 Step 中途結束時，遊戲同一步就退出、連線被重設，客戶端拿不到回答（自我對打 900 秒 mc2_17／mc2_24 抓到）；改成任務結束當步回 StepDone、Info 帶 `mission_result`，遊戲要退出時繼續回答到客戶端離開。
- coop-bot 雙人偶發「建築主客不一致」是測試問題：建築 id 是延遲分配的 watch ID，兩台可能編號不同；改成用名稱＋位置比對（連跑 5 次通過）。
- ctest 43/43；ASan e2e 37 組（修正後重跑失敗的 5 組全過）；自我對打 ASan 三任務一致。

## 之前的結果（2026-12-19）

- M8 A1／A6／A7：自我對打在 6 個佔滿 CPU 的程序下並行跑 3 次，每步雜湊都相同（修無線電亂數前第 33–50 步就分歧）；mc2gym 可 `pip install`；net-mission／ammo 的擊殺數主客一致；net-ammo 補給檢查窗口改成實際的 60 秒（A2 時漏改，之前碰巧通過）。ctest 43/43，e2e 43/43 綠（427 s）
- M7：`unit_versus`、`unit_mapgen`（對戰地圖完全對稱、單位數成雙）；e2e `versus-bot` 兩種模式主機 bot 都獲勝（佔領 290 秒勝利條讀滿），兩台的據點歸屬順序、勝利條數字、地圖 GUID 一致；客端 HUD 截圖確認。測試的教學關閉位元 254 → 1022（多了兩張對戰地圖）；雙人比對在不同隊時不比目標和迷霧。`versus-solo`（一人對 AI 小隊，兩種都贏；殲滅有獎金紀錄）、`versus-hand`（pvp01 佔領 342 秒勝利條讀滿、pvp02 殲滅勝）綠。e2e 42/42 綠（465 s）
- M6 R9：`scripts/rogue_sim.py` 突擊、防守各 3 輪（結果和調參建議在 m6.md R9：前期太簡單、加強關太難、錢用不完）。模擬抓到並修掉：祝福「難度 +1」選完房間地圖沒換（房主開不了局）、客端加入時主機沒馬上送 run；bot 全滅後改成跑到任務結束才離開。教學卡兩組、`button?` 選擇性按鈕。ctest 43/43，rogue 雙人（突擊 2 關、防守從第 3 關打 2 關）通過。
- M6：`unit_run`；bot 連打兩關（突擊單人、雙人；防守單人）、從第 3 關選詛咒再打兩關（雙人）都過關，錢正確帶到下一關，客端收到 run。修掉：地圖名稱原本用大寫 A／D 區分闖關，但遊戲的檔名會轉小寫，生成出來變成合作地圖（改用 x／z）；兩位「Unnamed Player」共用一份錢（同名自動編號）；房主先進房拿到單人預算（第 1 關一律用目前預算）。闖關噸位 250 → 300（250 噸只能買 3 台 Catapult，第 2 關打不過）。ctest 40/40，e2e 41 組全過。
- M5：三種任務的 bot 在關卡 2–6、1–2 人十多場全部打通（護送 4/4 抵達、回收 3/5 後撤離、偵查 24% 約 400–670 秒）。偵查失敗會結束任務（結束判定用牆鐘 0.5 秒，lockstep 加速時換成數百遊戲秒的尾巴，實機不受影響）。ctest 39/39，e2e 39 組全過（另修 stdout／stderr 同寫一個檔時行被切開）。
- M4 G9：`unit_foggrid`；bot api 6（`explored`）；gen-bot 檢查主客端探索比例一致（gen1_a00000099_02 兩邊 16.7%）。截圖確認地形與小地圖迷霧；順便修 lockstep 一次跑多步時 `-capture-frames` 跨過的幀拍不到（`capture_in`）。小地圖改用三角形畫（`gos_DrawQuads` 在這個引擎不畫任何東西）。ctest 39/39，e2e 36 組全過。
- M4 G1–G8：五種地貌＋山脈、色圖、A* 道路、整數坡度的可通行檔 `.pass`、4 向連通檢查（失敗換種子）、建築模板、依預算抽敵軍、攻堅／防守目標、難度曲線。bot 協定 api 5（目標帶 `targets`）。`unit_mapgen`（200 個種子 0 次重試、固定種子內容雜湊）；e2e `gen-bot`（gen1_a00000099_02 單人＋雙人，兩邊 GUID 相同）、`gen-bot-defense`。
- 雙人 bot 測試抓到三個聯機崩潰並修掉：客端砲塔打偏時 `RandomNumber(0)` 除以零（原版 bug）；任務結束後遲到的目標訊息碰到已釋放的介面；客端下令攻擊的目標在主機已經消失（主機丟掉這種指令）。

## 下一步

1. test.100 已發布（日誌修正、高解析度文字、A0、A3）；使用者有空時照驗證清單測。
2. M1–M8 的不需實機部分都做完了，只剩 U4（簽章，要使用者建 secret）；剩下等實機驗證（`doc/VERIFY_ZH.md`），等使用者挑新工作或合併 dev。
3. 使用者回報驗證清單的結果時優先修。
