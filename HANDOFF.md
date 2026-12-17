# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)（各里程碑在 `doc/roadmap/`）。
> 最後更新：2026-12-13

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
- 最新測試版：[v0.1.2-test.99](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.99)（dev `93b9d63`：機甲顏色和色卡一致、百科繁中字型放大、手把 ON／OFF、主選單「多人連線」；聯機沒有暫停與快速存讀、F14 重連、F15 任務中踢人）。
- 停止點 1＋U-a 實機測試通過（2026-11-30：雙機搜房對戰、中止任務回房間、房主斷線、各自語言訊息、區塊更新）。
- 正式版 v0.1.1 已公開（master `9c04233`，2026-12-01）。
- **M2 完成**（框架＋自動測試）：S1、S5、S4、S2、S3、S6。
- **M3 完成，等實機測試**（已併 dev）：C0 敵軍、C1 地圖 coop01、C2 目標與階段、C3 商店、C4 結算畫面、從地圖清單選合作模式、教學 7 張卡、說明書。
- **M4 G0（PoC）通過**（使用者同意在等 M3 實測時先做 G0；G1 起等 M3 回報）：`scripts/genmap_poc.py` 寫出地圖 `gen_poc`，遊戲載入時建移動資料（`code/gen/genmap.*`），敵方機甲會繞過山脊走到目標。已併 dev（test.66）。
- **聯機單位上限 96 → 255**（使用者要求，已併 dev，test.74 起）：chunk 的單位編號改 8 位元（`MC2NET-10`）；駕駛員池 256、ABL 實例 400；合作敵軍最多 120（一個隊伍的上限）。另外：音樂改成播放時解碼（換曲卡頓 60／393 ms → 3／5 ms）、彈藥更新只送有變的單位。量測工具 `MC2_NET_TRAFFIC`、`MC2_PROFILE_SIM`，聯機 `stress` 情境。

- **F14 客端斷線重連**（未併 dev）：非房主玩家掉線或當機後可以回到進行中的任務，世界不暫停、期間 AI 控制他的單位。加入時發 token（存在使用者資料夾 `rejoin.cfg`），掉線跳「重新連線」（60 秒內重試），重開遊戲主選單問要不要回去；主機重送載入資料，載入完分幀送快照（位置、裝甲、內部、致命傷、增援、建築、目標）再交回控制。連線格式變了（`unit_netlayout` 0x63b2b412）。

- **F15 任務中踢人**（未併 dev）：房主按 Esc，快速儲存鈕在聯機時變成「踢出玩家」，逐一確認（移出／下一位）。被踢者回主選單看到被踢訊息、不能重連，部隊交給 AI，其他人聊天顯示被房主移出。

## 待使用者實機確認

0. F15 踢人：房主在任務中 Esc →「踢出玩家」→「移出」，客端回主選單並顯示被踢、不跳重連，房主那邊他的部隊仍由 AI 控制；三人以上時「下一位」會換人。
0. F14 重連：兩台電腦合作任務中拔客端網路線或關掉客端遊戲 → 主機聊天顯示掉線、AI 接手 → 客端按「重新連線」或重開後選「回去」→ 載入後單位位置、血量和主機一致，可以下指令；選「不要／離開」後主機照常繼續。

1. 大廳：
   - 房主從 System 選單離開後，客端的畫面。
   - 「暫離／我回來了」的中文寬度，長房名和 AWAY 按鈕會不會重疊。
   - 房主暫離時，客端看得到、房主不能開始。
   - 同隊時聊天出現 TEAM。
   - Windows 網卡名稱（中文 Windows）。
   - 打開 Map Info 時，後面的玩家列仍在。
   - TEAM 下拉清單展開時數字完整（`7efe2f9`）。
   - 重新進 Prepare 再按 Back 仍保持 ready；離開房間再加入不會閃退。
2. 機甲設計：主選單「機甲設計」與 System 選單按鈕 → 「自訂機甲」並命名存檔 → 回來時模型預覽仍在 → 原版連機對戰的購買清單一定列出所有自訂配置；陣營沒有該機甲／裝備或房主「禁用自訂型號」時呈灰色，點下去跳出原因；從戰役 System 選單進出後，戰役小隊和資金不變。
3. 畫面：
   - 所有畫面固定用 800×600 版面、拉伸填滿視窗（無黑邊）；解析度只決定視窗大小，選項只列 4:3。進任務不跳動，HUD、暫停選單、確認框位置與原版一致。
   - 遊戲解析度大於桌面時，視窗縮小置中，HUD 完整。
   - 主選單右側中文說明字變大；機甲庫存變體名、駕駛員專長、部署圖示上的駕駛員名不再超框或過小；專長名稱有中文。
4. 戰役 System → 回到主選單 → 儲存，`Autosave.fit` 能否讀回。
5. 機甲顏色預覽（選項畫面和戰場）、繁中語言切換、小字清晰度。
6. 擱置：選項畫面預覽機甲「穿模」，使用者說先不處理。
7. 上一輪（test.61）：
    - 機甲實驗室：把武器拖到同形狀的武器上會互換位置。
    - 出生點：隨機分配，先避開中立砲塔射程；中立砲塔在被佔領前攻擊所有玩家。
    - 更新：關掉遊戲後再下載會接著下載；斷線重試時顯示「重新連線中」。
    - 暫離時按開始的錯誤音效重播兩次：測試重現不了（只播一次），只修了一般按鈕按下＋放開各響一次的問題，要再確認。
8. Mod Studio（F1–F4，test.61）：
    - Windows：安裝程式勾選「Mod Studio」後開始選單有捷徑；沒勾選的安裝更新後不會多出工具。介面中文（微軟正黑體）、檔案對話框、拖放匯入。
    - macOS：dmg 裡的「MechCommander 2 Mod Studio」能開啟遊戲內的工具；Metal 著色器在工具內編譯後遊戲能用。
    - Linux：AppImage 加 `--modstudio` 開啟工具。
    - 不碰命令列做一個改雷射數值的 Mod（`compbas.csv`），從工具啟動遊戲後數值有變。
    - 在 Blender 匯入匯出的機甲 glTF、改形狀後匯入，遊戲裡外觀改變，能走、射擊、被打壞。
9. 這一輪（test.62）：
    - 維修車：對移動中的機甲下維修指令 → 機甲停下原本的動作朝維修車走、維修車追著機甲現在的位置走，兩邊靠近後都停下才開始維修動畫（沒有自動測試，要實機看）。
    - 繁中：維修車等車輛駕駛員說話時有頭像／影片，不再跳「找不到 data/movies/維修.tga」然後閃退。
    - Windows：遊戲的訊息視窗中文不再是亂碼（例如把 `misc.fst` 改名後啟動：要跳「MechCommander 2 檔案遺失」並說明重新安裝或再更新一次，按確定後結束）。

10. M3 合作突擊（test.65 起；test.66 是 dev 版）：
    - 房間地圖清單的「合作任務」分類有 coop01，選了房間就是合作模式；2–4 人同隊開始。
    - 敵軍人數隨玩家數增加；客端看到的敵軍位置、被擊毀和主機一致。
    - 目標依序開啟：砲塔 → 電廠 → 補給站（完成後彈藥補滿）→ 總部 → 撤離（倒數 5 分鐘，聊天有剩餘秒數，超時判負）；中途有增援出動。
    - 結算畫面顯示勝敗、主要／次要目標數、評等（S/A/B/D）、每位玩家承受的傷害。
    - 第一次進合作房間跳出教學（7 張卡）。
    - 已知（G0 時發現，test.66 已修好，test.65 還有）：開場敵方機甲會少掉和玩家機甲一樣多台（玩家機甲佔掉了它們的位置），兩人各一台時 30 台只剩 28 台。

11. L4 中文輸入法（test.76 起）：
    - Windows 用注音或倉頡在聯機房間的聊天、玩家設定的玩家名稱和部隊名稱打中文：組字／選字視窗出現在輸入框旁邊，選好的字進到框裡；玩家名稱最多 8 個中文字，超過時嗶一聲、整個字不收。
    - Windows 帳號名稱是中文的電腦能正常存檔、讀檔（存檔目錄在帳號資料夾裡）。
    - 進任務後，開著中文輸入法按快捷鍵（例如數字鍵選隊）照常有效，不會跳出組字視窗。
    - macOS、Linux（IBus／Fcitx）的輸入法視窗位置。

12. F10 手把、F11 一起下令配合最慢速度、數字鍵盤打字（下一個測試版起）：
    - Xbox 手把和一支其他品牌手把：只用手把從主選單進第一關、選取（A、RB）、移動、攻擊（按住 X 再按 A）、暫停（Back）、選單（Start）並離開；拔掉再插上可以繼續；游標速度選項有感。
    - 不接手把時一切照舊；選項 > 快捷鍵關掉手把後手把沒反應。
    - 全隊跑步時 Werewolf 跟著 Bushwacker 的速度；聯機客端兩台不同速的機甲一起下令也一樣。
    - 聊天、玩家名稱用數字鍵盤打數字（Num Lock 開）。
- 新模式結算畫面（2–8 人的卡片排版、稱號分配）和 Tab 機甲擊殺數字在兩台機器上一致。

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- S3 的補給站建築、空投補給箱、呼叫補給的介面等 M3 有地圖時做（核心 `coop::ResupplyArea` 已有）；S2 的「點隊友機甲看配裝細節」等 M3 設計合作整備畫面時做；之後 M4–M8、U7，見 ROADMAP。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 使用者回報的新功能先寫成任務放進 `doc/BACKLOG_ZH.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- HANDOFF 在每個重要階段完成後更新，跟該階段的改動放在同一個 commit，不單獨發 commit（使用者指定）。

## 重要決策

- 名稱：原版的多人模式叫「原版連機對戰」（中文介面），和之後的新聯機模式區分（使用者指定）。
- 聯機：主機權威星狀拓撲，協定 stamp 目前是 `MC2NET-14`，搜房共用 UDP 27015。
- M2 起（使用者指定）：
  - 新規則只套用在新模式（房間 `gameMode` ≠ 0，`IsNewGameMode()`）；原版連機對戰的開始條件、勝負、彈藥一律不動。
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

## 最近一次結果（2026-12-17）

- 使用者回報（test.98）：主色色卡與機甲顏色相反 → 已修（介面 ARGB 顏色交給上色前轉成 BGR，選項／機甲庫／百科／聯機偏好預覽與戰場上的玩家機甲都和色卡一致；玩家預設黃色，截圖基準 mc2_01／05／07、繁中 mc2_01_hud／paused／mech_bay 已更新）。百科全書繁中說明改用 AgencyFB14（字串表覆寫字型 ID）。手把開關改成「手把：ON／OFF」。未做：高解析度時介面放大但文字不放大（文字仍偏小）、作業系統 DPI 放大造成的模糊。主選單「原版連機對戰」改名「多人連線」（使用者決定；裡面也有合作模式），相關說明與繁中手冊一併改。e2e 27 組在顏色修改後只有 shots-gpu 的 mc2_07 不符（玩家機甲變色，已更新基準）。

- 聯機拿掉暫停（使用者要求）：網路暫停（P／Pause、MCMSG_PAUSE、每人 3 次）整個移除，暫停選單照開但戰鬥不停；訊息編號保留成 `MCMSG_UNUSED_PAUSE`。連線格式變了（`kCurrent` 0x22a9f656）。battle 改成檢查按 Pause 不會暫停。ctest 35/35，e2e 27 組全過。已併入 dev，test.98 已發布，README 連結已更新。

- Release run 94（dev 332d6ba）Windows 打包測試失敗：runner 的 Git Bash 拿掉了 `unzip`。release.yml 改用 Python `zipfile` 解壓後，test.96 已發布（Linux、Windows），README 連結已更新。

- 聯機拿掉快速儲存／讀取（使用者要求）：暫停選單隱藏兩鈕、其餘往上補位，房主的「踢出玩家」在第二格並有自己的說明文字；除錯鍵的快速存讀在聯機也不動作。客端、房主截圖確認。另修：主機暫停中有人重連，重連者不知道在暫停（快照結束時補送暫停狀態）。未解：`abort` 偶發主機結束時 double free（log_file 靜態解構，約 1/10，ASan 無報告）。

- 修 F14：客端斷線超過 10 秒（主機已判定掉線）才回來時，新連線沿用舊連線編號，主機把加入請求當重複而忽略（ASan 版較慢時抓到）。現在保留給任務的空位不擋加入，`findPlayer` 先找在線的位子，已離開的位子再斷線不再重跑掉線流程。`reconnect` 改成等主機判定掉線後才重開客端。

- F15 踢人：新聯機情境 `kick`（暫停選單→踢出玩家→移出；檢查主機 booted、客端被踢對話框、沒有重連、沒有 rejoin.cfg、主機繼續且名單不變）。看過英文確認框截圖。kick、abort、hostlost、reconnect、battle、rejoin 通過，ctest 35/35。

- F14 重連：新聯機情境 `reconnect`（coop01，房主衝鋒，開戰約 20 秒殺掉客端，用同一個使用者資料夾重開→主選單「回去」→ 兩邊印 back in command，之後名單、摧毀、位置、裝甲總和和主機一致）。`hostlost` 改成要求掉線後提供重連。客端主動中止任務會清掉重連票。ctest 35/35；全套 e2e 26 項中 25 項通過，hostlost 抓到房主掉線時重連票被清掉（中止任務路徑共用），已修正並單獨重跑 hostlost、reconnect 通過。

## 之前的結果（2026-12-11）

- 結算畫面多人測試：`mission` 情境檢查兩台都顯示 2 張卡、數字和稱號一致、稱號不重複；`effects` 用 `MC2_RESULTS_TEST_PLAYERS=8` 把卡片複製到 8 張，檢查兩列排版和 6 種稱號各給一次。看 3、5、6、8 人截圖時發現英文窄卡片的稱號說明換行壓到框線和數據，改成放不下一行就省略（繁中原本就放得下）。另修流程 `update_notice`、`update_install`、`update_bad_package` 在全套並行時偶發失敗：更新檢查的結果比第 1200 幀的點擊晚到，改成先等 log 再點。全套 e2e 通過（update_notice 修正前偶發失敗 1 次），ctest 35/35。

## 之前的結果（2026-12-09）

- 修（ASan＋UBSan 版跑聯機時 Debug 的 SPEW 抓到）：`data/sound/noise.pak`（無線電訊息前後的雜訊）是上游從原版直接複製、沒轉成 zlib 的原版 LZ 格式，這個移植一直解不開（Release 版靜悄悄回傳 0，雜訊從來沒播過）。全部 6241 個壓縮封包只有這 4 個。把原版組合語言的 LZW 解碼改寫成 C（`LZDecompOriginal`，限制在來源和目的緩衝區內），zlib 解不出預期長度時改用它。單元測試 `unit_lz`。全套 e2e 25 項、ctest 35/35；ASan 版 effects、battle、coop 無 sanitizer 報告。

- 新模式結算畫面＋Tab 數據分擊殺／機甲擊殺（使用者看過截圖、選定候選 C 的 Mad Cat 圖示）：`code/coopresults.cpp` 在新模式取代原版聯機結算表（成敗橫幅、每人一張卡、稱號，不評等）；Tab 面板六欄（擊殺、機甲擊殺、損失、造成、受到、ping），圖示改小（1080p 以上 2 倍、其下 1 倍），受到傷害的盾牌裂到底。`NetMoverUpdate` 加 `mechKills`（wire stamp 自動變，`unit_netlayout` 0xaa7da69d）。ctest 34/34；聯機 battle、coop、effects（英文、zh-TW）、流程 match_stats、截圖 20/20 通過。

- 座標點擊改按鈕 id（完成）：腳本點擊的 log 會附上點到的按鈕（`[input] click 0 at x,y on button N`，同 id 有多個時加 `(id shared)`），用來對出每個座標是哪個按鈕。房間「開始遊戲」（id 50，自己畫）、任務控制面板（ControlButton）、合作教學的詢問框和 Tutorial 鈕（測試專用 id 1000300–1000303）也登記給 `button` 用。聯機測試和流程測試的按鈕點擊都改用 id（`run_net_test.py` 的 `*_ID`、`run_flow_tests.py` 的 `NEXT_ID` 等）；只剩清單列、地形、房間名稱輸入框和 id 重複的按鈕（暫停選單、確認框 Yes、OK 框、戰利品／駕駛員檢閱畫面的 Next）還用座標。
- 縮短測試時間：`-draw-captures-only` 不畫的幀也不 present（GPU 不取 swapchain、GL 不 swap）；軟體 Vulkan 上 present 佔了大半幀時間，主選單 3000 幀 GPU 6.7→2.0 秒、GL 3.9→1.5 秒。CI 的 apt 套件下載偶爾只有 270 kB/s（e2e 155 MB 要 10 分鐘），改用 `scripts/ci_apt_install.sh` 把 .deb 存進 actions/cache（每週換一次 key）。
- 縮短聯機測試：遊戲結束時先關閉連線（對方不必等 ENet 逾時約 10 秒，真人玩家也受惠）；輸入腳本加 `quit`；`button` 等到按鈕可按才點；主機收到客端準備狀態改變時印 `[net] commander 1 ready／not ready`；`wait` 改成依序比對 log（之前印的行也算，`[input]` 自己的行不算）。所有兩人情境：主機等客端準備好就開局（logistics、coop 等整串狀態），客端任務開始後跑 `MISSION_PLAY_FRAMES` 或等到最後的事件就離開，主機收到道別就結束。故意去按按不下去的按鈕改用座標點擊。單人情境（solo、effects、genmap）等任務開始或結束的 log 再往下走、做完就離開；solo 的原版房間和 tutorial 的 a、b 兩局各用自己的埠同時跑；gamemods 兩次開局被擋就結束；co-op 類主機在客端加入前就整備（原本固定等到 4800 幀）。
- 縮短流程測試：CSV 讀格子不再每格從檔頭讀起（啟動快約 0.2 秒，玩家也受惠）；記憶體裡的貼圖快取和截圖 PNG 改用 zlib 等級 1（`.fst` 仍用預設等級）；流程每 300 幀截一張圖（原本 100，`--capture-every` 可調），輸出每個流程的秒數。flows-gl 80→50 秒、flows-gpu 100→54 秒。煙霧測試改成等任務真的開始後跑 10 秒（原本固定 30 秒，含載入），每項約 12 秒。截圖測試每一局用自己的全新使用者目錄、同時跑兩局（gl 25→10 秒、gpu 32→13 秒）；zh-TW 的 solo_mission 基準圖原本沿用前一局留下的戰役進度（腳本註解說應是空清單），已重做。
- 聯機測試可在 ASan 版跑：`--frame-pace`（`run_net_test.py`、`run_e2e.py`，預設 3，ASan 用 15）；原本 ASan 版 client 落後 host 幾百幀，操作落在戰鬥結束後。battle 的 client 腳本從幀 6000 起等 `[net] mission setup 4 from commander 0`，任務一開始就下指令、暫停、呼叫空襲、按 Tab（戰鬥最早幾百幀就會結束，原本固定在 7300–7800 做，CI 偶爾在操作前就打完）。log 裡出現 sanitizer 報告一律判失敗。ASan＋UBSan 版用 `--frame-pace 15` 跑全部 18 個聯機情境：都通過，沒有 sanitizer 報告（abort、battle、rejoin 在 8 個工作擠 4 顆 CPU 時因太慢失敗，用預設並行數重跑通過）。
- 原作讀設定檔時傳入未初始化區域變數的 93 處宣告一律補成 0／false（檔案缺欄位時不再讀到垃圾值；有定義的行為不變）。聯機「上次送出」的玩家資料、房間設定、出戰配置、彈藥改用 memcpy 保存，逐位元組比對不再受結構填充影響。README 加註區網對戰要所有電腦同一版本。
- macOS 拆成獨立工作流程（GitHub 的 macOS arm64 runner 常排不到，整個 run 就變紅）：CI 的 macOS 建置移到 `ci-macos.yml`；Release 的 macOS 移到 `release-macos.yml`，標籤由 `release.yml` 呼叫並等待，測試版發佈後才啟動它、排到 runner 再把 dmg 和校驗碼補進同一個 release。dispatch 路徑要下次發測試版才會實際跑到。
- 修 bug（第三輪）：`loadHotKeys` 讀 `WayPointKey` 時，熱鍵檔沒有這一項就用未初始化的值當按鍵（現在保留目前的按鍵）。啟動時已插上的手把會被開兩次（開啟手把選項時一次、SDL 的「已連接」事件又一次），拔掉只關一次，清單留下失效項目；現在已在清單的手把不再重開（無實體手把，只跑了 `gamepad` 流程）。聯機「載入地圖」列戰役存檔的關卡時，存檔缺 `Group`／`CompletedMissions` 會用未初始化的值當關卡數（現在當 0）。任務目標缺 `DisplayMarker` 時用未初始化的值決定要不要顯示地圖標記（現在不顯示）。任務後把機甲放回庫存時，塗裝三色的順序被轉了一圈（`getPaintScheme` 回傳 亮色1、亮色2、底色）；庫存的顏色目前沒用來繪製，畫面不變。
- 架構整理（使用者要求照報告全部改，之後繼續修 bug）：A6 換行統一，C/C++ 原始碼與 CMake 全部改 LF（`.gitattributes`），遊戲資料、著色器、測試存檔、`res/strings/original/`、`thirdparty/` 保持原樣。`.git-blame-ignore-revs` 記錄這個提交。A7 截圖測試加逐點顏色檢查（`PIXEL_CHECKS`：教學框黃、卡片框橘），紅藍對調會失敗。A5 連線 stamp 改成 `NetWireStamp()` = `MC2NET-14.<結構大小雜湊 16 位元>`（目前 `MC2NET-14.98f5`），大小一變自動不同，不必再手動改 stamp；`unit_netlayout` 只留一個 `kCurrent`。舊測試版（送 `MC2NET-14`）不能和新版一起玩。A4 所有 `MC2_*` 環境變數集中在 `GameOS/include/gos_env.h`（32 個，附用途），程式用 `gos_Env(GosEnv::X)` 讀；ctest `env_vars` 檢查（直接 getenv 或清單外的變數會失敗）。A3 本專案加的程式移出原作大檔：房間模式選擇器和隊友整備清單到 `code/mproommode.cpp`，除錯鍵開關和 Tab 統計指令到 `code/missionguikeys.cpp`，行為不變。A2 原作檔案（mover、mech、gvehicl、gameobj、mission、infowindow）和房間不再自己查 `IsNewGameMode`／`coop::Active`，一律呼叫 `code/coop/gamerules.h`（經典模式回傳原值）。A1 輸入腳本加 `wait <文字>`（等遊戲印出該行）、`button <id>`（等按鈕出現再點中央）、`buttons`（列出按鈕 id）；停住幾幀，後面事件和 `-exit-after` 就順延幾幀（最多再加一倍，仍停住就印 `input script: still held`，測試判失敗）。主選單、LAN 開房／加入改用按鈕 id，客端等 `[browser] listing 1 of 1 rooms` 才點房間。
- 修：LAN 房間清單用列表項目記住選取，但項目 i 固定顯示第 i 個房間；前面的房間消失（4 秒沒回應）時後面的往前移，選取會悄悄跳到另一個房間，按加入會進錯房。現在用房間的 session id 記住選取和高亮。
- 修 bug（第二輪）：合作撤離倒數若撤離時間短於 300 秒，會連發好幾則相同的「剩 N 秒」（現在取最小的門檻，只宣告一次；coop01 是 300 秒剛好不受影響）；房間廣播的名稱／地圖沒保證結尾 `\0` 就被 log 用 `%s` 印出；房間清單、模式框、統計面板對主機送來的未知 `missionType`（>9）查不存在的字串（現在當成模式未知）。ASan 版再跑 10 個聯機情境，無 sanitizer 錯誤（groupspeed 仍因太慢失敗）。
- 修 bug（架構整理後）：F12 統計和合作結算把打在已摧毀單位上的傷害也算進去（現在在 `isDestroyed()` 之後才記）；含 `%` 的顯示文字（更新下載進度「(45%)」、按鈕文字、任務目標）被當成 `gos_TextDraw` 的格式字串（ASan 抓到，改成 `"%s"`）；彈藥更新封包的 `numTypes` 沒限制在 `NET_AMMO_TYPES` 內；`listModes` 不認大寫 `.FIT`。ASan 版跑全部流程無錯；聯機 battle、coop、logistics 在 ASan 版因太慢對不上時間而失敗（一般版通過）。
- 測試版 v0.1.2-test.90（dev 3391faa）已發布（Linux、Windows），README 連結已更新。macOS 沒打包：`release-macos.yml` 不在預設分支 master，GitHub 不讓 `gh workflow run` 啟動它；Release 的這一步改成只發警告，等 master 有這個檔案後才會自動補 dmg。
- 修：客端房間的地圖名稱沒讓出模式框的位置（只有房主有），長地圖名稱跑到框底下。
- 修（UBSan，`support_repair` 流程）：`TacticalOrder::pack` 把單人遊戲的名冊編號 -1 OR 進打包資料再左移（未定義，且把前面的欄位全設成 1）；名冊外的目標改打包成 0。單人不送打包資料，行為不變。
- ASan＋UBSan 跑完全部流程（gl）和 12 個聯機情境：除上面一項外沒有報錯；`groupspeed`、`away` 在 ASan 版因太慢對不上腳本時間而失敗，一般版通過。全套 e2e 25 項通過，ctest 33/33。
- 修：房間清單刷新時用「列號」恢復選取（原版就這樣），篩選、排序或房間出現消失後選取會跳到別的房間，按加入會進錯房。改成記住選的是哪個房間；房間被篩掉就取消選取。聯機 `coop` 情境檢查 `[browser] selected` 的順序。
- 修：合作房間「全隊出戰配置」在還沒整備（或預算、地圖、陣營變了）時，剩餘 C-Bills 顯示整備資料裡的舊值（例如 350000），現在顯示房間給的預算，且不列舊的機甲。房間每幀把「整備資料是否對應目前地圖、預算、陣營」告訴 `MultiPlayer::localPreparationCurrent`。
- 改：新模式有人加入、預算變小時，已整備且新預算仍付得起的配置保留、仍為準備好，剩餘 C-Bills 照差額調整（`MPParameterScreen::followBudget`）；付不起才要重新整備。coop 情境檢查主機配置跟著預算走。
- 修：房間讀任務名稱時用 `strcpy` 寫進 32 位元組欄位，翻譯後的中文名稱過長會溢位（Debug 版 zh-TW 截圖測試斷言）；改用 `gos_CopyText` 依 UTF-8 字元邊界截斷，房間廣播的地圖名稱也是。
- 合作教學補到 9 張：第 3 張框住房間右上「地圖名稱＋模式框」那一列（F13），第 7 張說明任務中按住 Tab 看數據、Q 切控制面板分頁、兩個鍵都能在選項改（F12）。手冊 `doc/manual/coop*.md` 改成用模式框選合作、房間清單用「顯示」找合作房間。聯機 `tutorial`、截圖 `tutorial_card`（兩種語言）已更新。
- F13 補上房間清單的模式篩選：建立房間鈕左邊「顯示：全部模式／對戰／合作」，點一下換下一個；舊版主機（不知道模式）的房間只在全部模式顯示。聯機 `coop` 情境的客端加入前先切到對戰（合作房間消失）再切到合作（房間回來）。
- 無貼圖色塊紅藍對調修好（使用者同意）：`shaders/gos_vertex.frag` 少了 `.bgra`（有貼圖的 `gos_tex_vertex` 一直有）。原版畫面的框線、控制面板編隊名牌、個別單位等顏色恢復成資料設計的樣子（例如讀檔清單框是暗褐橘、按鈕外框藍、第 1 編隊名牌藍）；房間色塊和機甲塗裝顏色一致了。專案自己畫的介面原本寫成 BGR 來抵銷，全部改回 ARGB，外觀不變。基準截圖全部更新。
- F13 房間遊戲模式：房間右上地圖名稱那一列加模式下拉選單（房主選，其他人只能看）。選別的模式就載入該模式的第一張地圖（不清空，地圖和模式不會不一致）；LOAD MAP 只列出目前模式的地圖。房間清單在房間名稱欄右側顯示模式，搜房回應加了模式欄位（仍是 `MC2NET-14`，尚未發布）。模式名稱沿用載入清單的分組標題（合作是「合作任務」）。沒做：房間清單依模式篩選。新流程 `mp_mode`；聯機 `battle`、`coop` 檢查客端看到的模式。
- F12 按住 Tab 局內數據：半透明面板、11×11 橘色點陣圖示（擊毀、損失、造成傷害、受到傷害、ping）。聯機依隊伍列出所有玩家（自己金底、全滅變灰、ping 綠／黃／紅），單人只顯示自己。傷害由主機統計、隨單位更新送出（`MC2NET-14`）。控制面板分頁改成 Q／Shift＋Q，三個鍵都能在選項改；舊設定裡的 Tab 自動改成 Q。順便修了：設定檔沒有的按鍵被讀成 0；目標和資訊鍵的索引常數指錯（原版就錯，暫停選單和資訊按鈕顯示錯的鍵）。發現但沒改：無貼圖色塊的著色器 `gos_vertex.frag` 紅藍對調（等使用者決定）。
- 新增按鍵表 `doc/KEYS_ZH.md`（任務命令、選取編隊、鏡頭、介面、滑鼠兩種模式、手把、選單、除錯鍵），CLAUDE.md 規定改按鍵時同一個提交更新它。
- 除錯鍵照原版正式版關掉（使用者決定）：原版用 `FINAL` 編譯掉的除錯和作弊鍵（直接勝負、作弊、任務中存讀檔、資源點、瞬移、繪圖開關、除錯視窗、修復或傷害物件等）只在 `MC2_DEBUG_KEYS=1` 時有效；流程和截圖測試會設。新流程 `debug_keys_off`。ctest 33/33，全套 e2e 25 項通過。
- 聯機延遲：客端下命令到收到主機的新移動資料，測試環境（每幀 33 ms）由 66–231 ms（平均約 130）降到 66–99 ms（平均約 77）。改法：客端送命令後立刻送出（不等下一幀）；主機收到命令後 1 秒內每幀送單位更新（只送有變的單位）；主機在每幀遊戲邏輯跑完後就送出這幀的變化（新路徑、開火、命中），而不是下一幀開頭。量測：`MC2_NET_LATENCY_LOG=1` 時客端印 `[net] order latency N ms`。
- 對戰不同步修好：零件資料的停用門檻（`MasterComponent::disableLevel`）原版從來沒設定，讀到的是記憶體殘留值（-120、0、127…每台每次不同），所以同一發引擎致命傷有的機器讓機甲停機、有的不會（約 1/10 場）。改成 1（零件生命值都是 1，被打中一次就停用）。`MC2_NET_DEBUG_COMBAT=1` 印每次命中、零件受損、部位摧毀、癱瘓原因（`[combat]`）。修正後對戰 9 場全過、門檻全為 1；全套 e2e 25 項通過，ctest 33/33。
- F10 手把：在 GameOS 層把手把轉成滑鼠和鍵盤（遊戲邏輯不變），SDL3 gamepad、熱插拔，多支手把一起算。配置照使用者同意的那套（README「手把」）。游標用左搖桿，死區 0.2、平方曲線，速度 100% 是滿推一秒走完畫面高度。選項 > 快捷鍵清單下方兩個按鈕：手把開關、游標速度 50／75／100／150／200%（`options.cfg` 的 `UseGamepad`、`GamepadCursorSpeed`）。輸入腳本加 `pad`、`paddown`、`padup`、`padaxis`。流程 `gamepad`（只用手把從主選單進第一關、選取、移動、護衛、強制開火、捲動縮放、暫停、選單中止）、`gamepad_options`。限制：玩家改過快捷鍵時手把仍按預設鍵；左右鍵操作模式（選項「LEFT-CLICK/RIGHT-CLICK」）下 B 是下命令，A 選取。
- 測試加速（`m<N>` 腳本幀數、自動開局、groupspeed 改小地圖）使用者決定全部退掉（d0bd805）；分支已併 dev（d0bd805）。
- F11 一起下令的機甲配合最慢速度（只有機甲，載具不參與也不受限）：同一位指揮官同一幀下的命令算一組，所有玩家命令都套用（移動、攻擊、護衛等；跳躍不受影響）；組內較快的單位速度上限設成最慢那台（機甲上限不超過走路速度就改走路），抵達或換命令就離開組。聯機由主機計算並隨移動 chunk 送給客端（協定 `MC2NET-13`）。所有機甲走路都是 12 m/s，差別在跑步（第一關 Werewolf 27、Bushwacker 23）。流程 `group_speed`（全隊跑步，Werewolf 被限制在 23）、`group_speed_alone`（只選 Werewolf，跑 27）。聯機情境 `groupspeed`：合作房間客端買 Atlas＋Bushwacker、全選跑步，主機和客端都要看到 Bushwacker 被限制在 15 m/s、兩台一樣快（`[track]` 加了 `cmd` 指揮官欄位）。多人模式只能選自己的機甲（框選、點選、全選、編隊都檢查指揮官，主機也拒絕別人單位的命令），分組也以指揮官區分。
- 打字時數字鍵盤沒反應：`gos_GetKey` 只看主鍵盤的字元，數字鍵盤的鍵沒有字元。改成 Num Lock 開時數字鍵盤打數字和小數點，加減乘除不論 Num Lock 都會打（和 Windows 一樣）；輸入腳本按 `Numlock` 會切換狀態。流程 `mp_player_prefs` 加上 Num Lock 關時按數字鍵盤不出字、打開後打出數字。手把操控、多台機甲配合最慢速度寫進 `doc/BACKLOG_ZH.md`（F10、F11）。
- 補支援載具測試：流程 `support_repair`（維修車進場、對受傷機甲下修理命令）、`support_recovery`（回收小隊把失能機甲吊回、新駕駛員接手）；遊戲加 `[support] vehicle N called/arrived`、`[support] mech recovered` 三行 stderr。巡邏路線（`makePatrolPath`）原版開發者已註解停用（「Causes movement wubbies」），照註解維持停用、不測。`doSalvage` 要選取有回收能力的地面載具（`recoverPoints > 0`），支援面板叫不到，沒測。沒有測出新錯誤。
- 繼續補測試：對戰情境再加客端叫空襲（主機調高資源點）和客端暫停／繼續；新流程 `hotkeys`（mc2_01 按一輪玩家快捷鍵，要看到守衛、關機、開機、攻擊地點命令）；流程遇到 `input script: unknown key` 會失敗。覆蓋率 missiongui 30→39%、tacordr 26→35%。沒有測出新錯誤。
- 再量覆蓋率後補測試：對戰情境加上客端下移動命令（主機收到命令、客端單位移動）。這個測試抓到聯機不同步：主機送來的致命傷在客端沒有把那一格標成已命中，客端之後自己摧毀部位時同一個零件會再扣一次，引擎提早壞掉，客端比主機早停機或主機根本沒停機（大約每 4–6 場一次）。修正：客端收到致命傷時照主機標記已命中；如果客端已經先摧毀那個部位，這次致命傷就當作已經算過。對戰情境連跑 8 場都通過，ctest 33/33，全套 e2e 24 項通過。
- 完善測試（e6c06a8、f8ba733）：記憶體流程 `memory_missions`、`memory_rooms`（只跑 GL；GPU 的增加來自 SDL Vulkan 描述子池）；`unit_stuff` 跑原版 Stuff 自我測試和 GameOS 檔案函式（25 項）。修掉 `FileStream`／`DynamicMemoryStream::WriteBytes` 沒覆寫基底、`FileStream::Close` 重複釋放、`"rwb"` 開檔模式、檔案路徑不轉 `\`、`NotationFile` 的除錯 PAUSE；照原版註解讓 ABL 指定速度時機甲依步行／跑步速度選動作。聯機位置比對跳過機器卡住後的第一秒。ctest 33/33，全套 23 項通過。之前的遊玩記憶體洩漏、ASan＋UBSan 修正見 `git log`。
- CI 縮短（c0f0bbb、3f62973、859c980）：e2e 分 3 片、mc2srcdata 依上游 commit 快取、建置產物先上傳再跑單元測試、地圖在背景產生；Windows 改 Ninja＋sccache、vcpkg 快取。整體 11.6 → 9.2 分鐘（Linux 建置 3:08＋e2e 4:51；macOS 8:09；Windows 9:08 最長，其中建置 422 秒，sccache 第一次是冷的）。`net-effects` 在 CI 偶發主機結束碼 1：找到原因是測試腳本隨機挑 Xvfb 顯示編號，撞到同時在跑的另一個測試時，遊戲會接到別人的 X 伺服器，對方結束時遊戲跟著以 1 結束（已確認 X 斷線的結束碼是 1）；改用 `Xvfb -displayfd` 由伺服器自己挑空號，失敗時印出的 log 也包含 X 斷線和 crash 行。全套 e2e 23 項通過。
- L4 中文輸入法：輸入框有焦點時開 SDL3 文字輸入，輸入法送出的中文進框（ASCII 照舊走按鍵），沒有輸入框要求就關掉；玩家名稱、部隊名稱改成允許輸入法（依路線圖）；Windows manifest 設 UTF-8 程式碼頁；輸入腳本 `text`、流程 `mp_player_prefs_ime`（英文、繁中通過）、`unit_win_manifest`（只在 Windows）。順便修了流程測試裡開房間的流程共用 27015 埠、同時跑會互相搶（改成各自隨機埠）。ctest 33/33。
- L6 完成（L 線全部完成）：翻譯版測試畫文字時檢查翻譯文字有沒有超出區域（`[l10n] text overflow`，所有 e2e 都會失敗）；各語言包 11 張截圖（`tests/golden/l10n/`，`shots-<代碼>`，GL／GPU 都符合）；缺字由建語言包時擋下。只抓到更新對話框超出框（中英文都是），拿掉空行。文件：README、安裝包 README（改正切換語言步驟）、Release Notes、語言包說明。全套 e2e 24 項通過。
- 補測試（沒涵蓋的程式）：`unit_update` 加 `cleanupAfterUpdate`（`.mc2old`、舊套件、`.blocks`、dev 版全清）；流程 `update_install`（tar.gz 安裝結構：下載、SHA-256、取代檔案、會重開）、`update_bad_package`（檢查碼不符：失敗對話框、檔案不動）、`salvage`（打贏第二關：戰利品、升級、駕駛員檢視、寫出存檔）、`airstrike`（支援面板叫空襲和感應探測，看不到的地方改小空襲；遊戲加 `[artillery] ... called`／`strike hit` 兩行 stderr）。ctest 33/33，全部流程通過。
- 文件整理：`doc/DEVELOPMENT*.md` 改成索引，內容拆到 `doc/dev/`（建置、架構、聯機、更新與存檔、測試、發佈、待辦與決策，中英各一份）；路線圖拆成 `doc/roadmap/`，一個里程碑一個檔案，總覽留在 `doc/ROADMAP_MULTIPLAYER_ZH.md`。
- 注意：Linux 遊戲載入的是 `libmc2res.so`。

## 下一步

1. F10 手把等實機確認：Windows 上 Xbox 手把和一支其他品牌手把；拔掉再插上可以繼續操作；只用手把從主選單進第一關、選取、移動、攻擊、暫停並離開。
2. 等使用者 M3 實機回報（M3 問題優先修）。收到後才開始 M4 G1。請使用者用 test.99 以後的版本測（所有電腦同一版）。
