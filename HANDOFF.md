# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/zh-TW/code-map.md)，計畫看 [ROADMAP](doc/zh-TW/roadmap.md)（各里程碑在 `doc/zh-TW/roadmap/`），新需求看 [BACKLOG](doc/zh-TW/backlog.md)。
> 最後更新：2027-01-01

## 任務目標

- MechCommander 2 原始碼移植：跨平台（Windows、Linux、macOS）、繁中、自動更新、Mod，加上新的區網聯機玩法（ROADMAP M2–M8）。

## 目前狀態

- 正式版 v0.1.1（master `9c04233`，2026-12-01）。最新測試版 [v0.1.2-test.115](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.115)（dev `c8ba98b`，F18 介面圖片、第二輪架構整理、讀檔與設定的修正；沒有 macOS 安裝檔）。
- 完成：
  - 移植與基礎：SDL3、GPU／GL 雙後端、三平台、影片、打包、存檔相容、自動更新（測試版頻道、區塊更新）、手把、繁中語言包、Mod 與 Mod Studio、機甲設計。
  - 聯機：M1 區網對戰；F14 斷線重連（不暫停世界、AI 代管）；F15 房主任務中踢人；聯機沒有暫停和快速存讀檔。
  - 新模式：M2 共通系統（補給箱、教學卡、隊友配裝查看）、M3 合作攻堅 coop01、M4 地圖生成器與戰爭迷霧（視野 640＋感測器範圍×1.2）、M5 護送／回收／偵查、M6 闖關（突擊、波次防守、每人商店與重抽、協同、27 個改裝、詛咒）、M7 雙人對戰（佔領、殲滅、空位 AI 小隊、手工地圖 pvp01／pvp02）。
  - M8：固定步長、`-headless`、bot 協定 api 8、`mc2gym`、重播與狀態雜湊、自我對打測試。
- 停止點 1＋U-a 實機測試通過（2026-11-30）。

## 待使用者實機確認

全部在 [doc/zh-TW/verify.md](doc/zh-TW/verify.md)（A 組一台電腦約 20 分鐘、B 組兩台約 40 分鐘、C 組選測），回報寫編號即可。開發不等回報。

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- M8 A0 細項（畫面內插等）見 `doc/zh-TW/roadmap/m8.md`。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/amazing-lamport-715hxd`。推 `dev` 要先問（使用者說「要」才合併並發測試版，README 連結更新也一樣）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 新功能先寫進 `doc/zh-TW/backlog.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- 每次加或改功能，同一個 commit 更新相關文件；併入 dev 前再檢查一次（2026-12-27）。
- HANDOFF 跟該階段的改動放在同一個 commit，不單獨發 commit。
- 文件分語言資料夾：`doc/en/` 和 `doc/zh-TW/` 檔案一樣只是語言不同（2026-12-27），中英兩版一起改；只有 `doc/RELEASE_NOTES.md` 留在 doc 根目錄（中英合一，release workflow 讀它）。每個資料夾裡：玩家說明書 `manual/`（每個模式一份），開發說明一個主題一頁（索引 `DEVELOPMENT.md`、`dev/`），Mod 說明分 `modding.md`（格式、使用）和 `modding-tools.md`（工具、外部軟體流程），路線圖 `roadmap.md`＋`roadmap/`。

## 重要決策

- 名稱：主選單的多人入口叫「多人連線」（使用者指定）。
- 聯機：主機權威星狀拓撲，協定 stamp `MC2NET-15.<layout hash>`，UDP 27015。新規則只套用在新模式（`IsNewGameMode()`），原版對戰不動；新模式房間上限 8 人。
- 增益／狀態效果只在主機算；沒有單位帶效果時掛鉤直接跳過。
- 玩法：「改裝」取代武器特性（每台一個，解鎖費＋安裝費，不退）；佔領用勝利條，司令部被毀判負；M8 不提供影像。
- 更新：平台內建 HTTPS（WinHTTP；Linux、macOS 執行時載入 libcurl）；開發版不查更新；資料區塊內容相同時位元組相同。
- 機甲設計存在使用者資料夾 `designs/`，多人模式使用，戰役不受影響。
- 畫面一律 800×600 版面拉伸填滿視窗，解析度選項只列 4:3。
- 外部工具（2026-12-27）：Maya／3ds Max 原生檔不支援，請作者匯出 FBX；特效先做序列幀匯入，Effekseer 之後再議。
- macOS CI 偶爾被取消：GitHub 排不到 Mac，不是程式問題。

## 測試指令

```bash
cmake -S . -B build && cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure -j 4
timeout 1500 python3 scripts/run_e2e.py game --srcdata ../mc2srcdata --out e2e   # 全部端對端測試，平行（本機 4 核約 8 分鐘）
timeout 1500 python3 scripts/run_e2e.py game --only 'net-*,flows-gl'             # 只跑部分
```

- 測試前把 `build/mc2` 和 `build/out/res/libmc2res_64.so` 複製到遊戲目錄（Linux 改名 `libmc2res.so`）。
- 容器重開後要重裝 glslang-tools、spirv-tools、spirv-cross、mesa-vulkan-drivers、libegl1、fonts-noto-cjk，否則 gpu 組和 zh-TW 組會失敗。
- 看單一功能的實際畫面：`.claude/skills/verify-mc2/drive.py`（`setup`、`doctor`、`flow <流程>` 播放既有流程測試、`run <腳本>`、`clean`；功能地圖在該 skill 的 `features/`）。
- ASan＋UBSan 見 `doc/zh-TW/dev/testing.md`「記憶體與未定義行為檢查」（一次最多 3 個聯機情境）。
- Blender 無介面測試：scratchpad 的 venv 裝 `pip install bpy` 即可（流程見 `doc/zh-TW/modding-tools.md`「用外部軟體修改」）。

## 最近一次結果（2027-01-01）

- F18 介面圖片（完成，已併入 dev）：新增的面板、按鈕、進度條、圖示都能用 `data/art/ui/<元件>.tga`、`.fit` 換掉，遊戲資料夾和 mod 走同一條路；共 53 個元件，清單在 `gui/uiskin_elements.h` 和 `modding.md`「介面圖片」。範例 mod `examples/mods/ui_skin`。
  - 沒放圖時，新舊程式比對約一千張截圖，只有本來就會變的畫面（戰況、動畫、隨機數字）不同。每個元件放測試圖後都實際畫到過。
  - ctest 51/51、完整 e2e 54/54。之後只改了戰績圖示圖片的染色，重跑 ctest 和流程 `match_stats` 通過。

- 第二輪架構整理（完成，已併入 dev；使用者 2026-12-31 指定）：先重現並修四個 bug，再依序做：支援呼叫、世界建立共用、玩家設定一張表、LAN 訊息目錄、模擬與畫面分開、測試啟動器。遊戲行為不變，每項各自提交。
  - 已修：讀檔後運輸機從頭飛（流程 `save_transport`）、天空 21 讀檔後變色（`load_sky`）、連線位址滿 10 個就不再記新的（聯機情境 `chat`）、options.cfg 過長的位址寫壞記憶體（ASan 重現）。
  1. 支援呼叫（完成）：`code/supportcalls.*`＋`code/supportflight.h`（`unit_supportflight`），missiongui.cpp 少約 900 行。7 條支援流程改前改後記錄逐行相同，411 張畫面只有駕駛說話的外框閃爍不同（舊程式自己跑也會）；LAN `support`、`rejoin` 通過。
  2. 世界建立共用（完成）：`code/missionworld.*`，`Mission::init`／`load` 共少約 600 行。過程中多修兩個 bug：借用別張圖貼圖的地圖快速讀檔後地面變洋紅；地圖邊緣外的地面明暗隨機（未初始化）。運輸機離開途中存檔也會保留了。
  3. 玩家設定（完成）：`code/prefsfile.*` 一張表（`unit_prefs`），啟動時重複讀 `options.cfg` 的那份已刪。5 條設定流程的記錄、畫面、設定檔與改前相同。
  4. 聯機訊息表（完成）：`code/netmessages.*`（`unit_netmessages`）。主機不再接受客戶端送來的「開始任務」（沒有任何版本會送）。協定戳記不變。LAN 情境 rejoin、support、kick、coop、chat、logistics、away、reconnect、version、ammo、hostlost 通過。
  - 又修一個重播分歧：滑鼠停在哪裡會決定單位的視線高度（第一次詢問就定下來），進而改變敵軍停下來開火的位置；重播檔沒有滑鼠位置，所以對不上。現在由模擬自己算。修正後 24 個任務各錄 2700 步，重播全部相符（改前 mc2_12 每次都分歧）。
  5. 模擬與畫面分開（完成）：模擬只透過 `code/simview.*` 詢問「在不在畫面上」；行為照原版。`MC2_SIM_OFFSCREEN` 讓一切都算在畫面外，24 個任務各換兩個鏡頭位置，戰局都不變；關掉時 5 個任務會變。
     - 使用者決定維持原版：撤退單位離開畫面才消失，畫面外的單位命中時機略有不同。
  6. 測試啟動器（完成）：`scripts/game_run.py` 啟動遊戲，`scripts/log_checks.py` 的 `log_problems` 是唯一的錯誤清單；bot、重播、截圖測試現在也會抓 STOP 和當機。
     - 完整 e2e 54 組過 53 組；`versus-solo` 的佔領模式 bot 用種子 1–4 連輸四局。視線高度修正前後各打 91 局，贏 47 局與 43 局，差距在雜訊內；同種子結果固定，所以上限改成十局，單獨重跑通過。ctest 49/49。

- 重播分歧與閃退（完成，已併入 dev）：mc2_01–24 的 bot 局各錄 5400 步（mc2_02、09、14 較早結束），重播全部相符、不閃退；改前只有 mc2_01 相符，mc2_10、15、23 閃退。
  - 原因都是模擬受畫面影響或沒錄到：下令時給目標的編號、鏡頭位置（決定單位是否在畫面內）、砲塔在畫面內每步更新兩次、機甲「這一格受到的傷害」和任務結算的計時放在繪圖裡、第一次繪圖前沒有視窗大小。
  - 玩家感覺得到的改變：畫面上的砲塔轉速減半，回到資料的速度（驗證清單 A19）。
  - 閃退（敵機的攻擊目標是空的）正常遊玩應該也走得到（讀程式碼推論，沒有實際重現）：任務腳本移除單位後，敵機恢復原先的攻擊令。已在記下目標的地方修好。
  - e2e `replay` 加了 mc2_10、mc2_02 戰鬥和鏡頭移動；改前的程式會失敗。
  - 測試：ctest 46/46；完整 e2e 54 組，51 組過，`flows-gl-1`、`flows-gpu-1`、`versus-solo` 因戰局改變而失敗，改測試後單獨重跑全過。對戰 bot 勝率改前改後都是 28/48，所以輸了會換種子再打（最多四局）。
- 架構整理（完成，已併入 dev；使用者 2026-12-29 指定；遊戲行為不變，六項各自提交）：
  1. 下令（完成）：`code/unitorders.*` 是唯一決定「本機執行還是送給主機」的地方。改前改後 24 場 bot 戰鬥的狀態雜湊、21 條操作流程的命令都相同；ctest 45/45、e2e 54/54。
  2. LAN 測試情境（完成）：一個情境一個類別（`scripts/run_net_test.py`），啟動和讀記錄集中在 `scripts/lan_games.py`。23 個情境送進遊戲的腳本、參數、環境變數與改前相同；拿錄下的記錄做 2416 種比對（含故意弄壞的），判定只有 7 種不同，都是新版多抓到的錯誤。
  3. 武器結算（完成）：擲命中之後的部分集中在 `code/weaponfire.*`，機甲與載具共用的在 `code/mover.cpp`，約少 2000 行。24 場 bot 戰鬥的狀態雜湊相同；四場單人主機的 LAN 戰鬥，2236 發的射擊紀錄與彈道逐筆相同。砲擊擊毀時轉錯型別不會發生（砲擊一定有指揮官），共用後也不再轉型。
  4. 新模式任務生命週期（完成）：`code/mission.cpp` 只經由 `code/coop/missionhooks.*` 碰新模式（地圖自帶的敵軍、任務開始／每步／結束），原本散在 15 處。九種模式的單人主機場次，任務中的記錄逐行相同；24 場 bot 戰鬥雜湊相同。
  5. 房間規則（完成）：主機設定的上下限、整備算不算數、能不能開始都在 `code/roomrules.*`（`unit_roomrules`）；按鈕對設定改成兩張表。300 萬個隨機房間，新舊判斷沒有差別。
  6. 詢問玩家的對話框（完成）：`code/questionbox.*` 的 `QuestionBox`，各畫面不再自己記「哪個框開著」；共用的兩張框圖只有它會碰。24 條操作流程每 10 格一張畫面與改前相同（只差版本字樣、存檔時間、連線逾時的時點）。ctest 46/46、e2e 54/54。
  - 順便修正（獨立提交）：開房或加入失敗後，下一個提示框會沿用小字型；「沒有這張地圖」的框會留著上一個問題的按鈕字。
- 測試補齊、加速與清理舊碼（完成，已併入 dev）：
  - 清理：約 650 個檔案、8 萬行（沒人 include 的檔案、沒有建置會編的程式、原版除錯視窗／按鍵／紀錄檔、MSN Zone 大廳、鍵盤駕駛單位）。除錯鍵只剩 `keys.md` 列的幾組。
  - 新測試：流程 `script_functions`（每個任務腳本函式，含命令類）、`objective_types`、`mission_lost`、`campaign_variant`、`resolution_between`、`rejoin_failed`、`rejoin_declined`；聯機情境 `boot`；輸入腳本 `wheel`。
  - 測試抓到並修好：被房主踢出房間的玩家會當機；腳本函式收到錯誤數值會寫壞記憶體或當機。
  - 加速：flows 各拆三份、CI 分片依實際秒數平衡、`unit_mapgen` 平行、只在失敗時上傳全部畫面。
  - 結果：ctest 45/45、e2e 54/54、Debug 版 GL 流程全綠。
  - 系統選單在戰役中加回「儲存遊戲」（自己命名存檔；流程 `campaign_save`）。
  - 還沒有測試跑到的：`code/`、`gui/` 約一成函式，多為錯誤處理、存讀檔的少見狀態和引擎的虛擬函式。
- 測試覆蓋補齊（完成）：原本約四成函式沒有測試跑過，包含預設的滑鼠配置（左選右令）。已補任務內 7 條、後勤 3 條流程；途中修掉「預設滑鼠下瞄準頭部變成一般攻擊」、戰利品重量顯示 30.000000，和第二次進機甲設計會當機。情報視窗列出「UNDEFINED」和長名稱疊字也修好。選項、情報視窗、單位欄的流程已補。聯機補了房間聊天與支援單位（情境 `chat`、`support`，含用位址加入），修掉「回收隊在其他電腦上沒有作用」「支援運輸機離開時越界讀取」和「設定頁選底色預覽不變」；`STOP` 訊息的格式修好後，測試才抓得到這類錯誤。存讀檔：24 關掃過，讀回後單位狀態都一致；修掉讀檔後布雷車只剩一顆地雷（`save_in_action`）。下一批：聯機。
- 看畫面抓到並修正：空襲轟炸機的塗裝色未初始化（每次顏色不同，現為淺灰）；選項→畫面的說明文字印兩次而糊掉。修正前 e2e 全部 48 組綠；修正後 ctest、截圖 20 張、相關流程綠。
- 單人任務修正：出擊的是玩家買的機甲（原本旗標未初始化，會變成任務預設隊伍）；流程 `solo_mission` 加長到出擊，新增 `support_units`。e2e 的 flows、shots、replay、net-solo、coop-bot 全綠。
- 文件分語言資料夾 `doc/en/`、`doc/zh-TW/` 已完成（4fd271e）。
- Mod Studio 介面語言：預設跟隨系統（中文→繁中，其他→英文），選單「Language / 語言」可固定；沒有中文字型時用英文但不改設定。
- 找 bug（到找不到為止）：壞特效檔 fuzz（ASan 實跑 30 多組）修掉無限遞迴、貼圖遮罩、空貼圖名、缺貼圖；工具讀檔 fuzz 1.4 萬次無記憶體錯誤；Windows 編譯修好（Assimp `/utf-8`、`mk_fx.cpp`）。e2e 47/47、CI（Linux、Windows）全綠（b1e1a3a）。
- F17 完成（特效）：`mc2.fx` 拆解重包與原檔相同；Mod 可只放單一特效 `data/effects/<名稱>.fx`、單一武器外觀 `weapon_<列>.fit`；連續圖片匯入、曲線 CSV、Mod Studio「特效」分頁預覽。順便修掉散裝貼圖大於 256×256 會寫爆記憶體的舊 bug（`txmmgr`）。ctest 44/44、e2e `fx`（gl、gpu）綠，ASan 乾淨。
- F16 完成（外部工具改模型、貼圖、動畫）：FBX／OBJ／DAE／glTF／GLB 匯出，另可匯入 3DS／X／PLY／STL；部位對應、`--fit`、`--turn`、補部位；`.agl` 動畫匯出匯入；遠景與陰影模型一併替換；Mod Studio 有匯入面板與動畫播放。2030 個模型各格式、697 個動畫來回都和原檔相同；Blender glTF／FBX 來回相同。ctest 44/44、e2e `modkit`（gl、gpu）綠。
- 之前：Blender 改模型、特效貼圖與雷射光束都能換進遊戲；e2e 45/45 綠（cc397e9）。

## 下一步

1. 等使用者的實機驗證結果或從 backlog 指定新功能。
2. 使用者回報驗證清單的結果時優先修。
