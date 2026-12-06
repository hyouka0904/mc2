# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)。
> 最後更新：2026-12-05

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
- 最新測試版：[v0.1.2-test.66](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.66)（dev `fbbc067`：M3＋G0＋開場敵軍數量修正；macOS 沒排到 runner 被取消，只有 Windows／Linux）。
- 停止點 1＋U-a 實機測試通過（2026-11-30：雙機搜房對戰、中止任務回房間、房主斷線、各自語言訊息、區塊更新）。
- 正式版 v0.1.1 已公開（master `9c04233`，2026-12-01）。
- **M2 完成**（框架＋自動測試）：S1、S5、S4、S2、S3、S6。
- **M3 完成，等實機測試**（已併 dev）：C0 敵軍、C1 地圖 coop01、C2 目標與階段、C3 商店、C4 結算畫面、從地圖清單選合作模式、教學 7 張卡、說明書。
- **M4 G0（PoC）通過**（使用者同意在等 M3 實測時先做 G0；G1 起等 M3 回報）：`scripts/genmap_poc.py` 寫出地圖 `gen_poc`，遊戲載入時建移動資料（`code/gen/genmap.*`），敵方機甲會繞過山脊走到目標。已併 dev（test.66）。
- **聯機單位上限 96 → 255**（使用者要求，分支版本，還沒進 dev）：chunk 的單位編號改 8 位元（`MC2NET-10`）；駕駛員池 256、ABL 實例 400；合作敵軍最多 120（一個隊伍的上限）。另外：音樂改成播放時解碼（換曲卡頓 60／393 ms → 3／5 ms）、彈藥更新只送有變的單位。量測工具 `MC2_NET_TRAFFIC`、`MC2_PROFILE_SIM`，聯機 `stress` 情境。

## 待使用者實機確認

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

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- S3 的補給站建築、空投補給箱、呼叫補給的介面等 M3 有地圖時做（核心 `coop::ResupplyArea` 已有）；S2 的「點隊友機甲看配裝細節」等 M3 設計合作整備畫面時做；之後 M3–M8、U7、L4、L6，見 ROADMAP。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 使用者回報的新功能先寫成任務放進 `doc/BACKLOG_ZH.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- HANDOFF 在每個重要階段完成後更新，跟該階段的改動放在同一個 commit，不單獨發 commit（使用者指定）。

## 重要決策

- 名稱：原版的多人模式叫「原版連機對戰」（中文介面），和之後的新聯機模式區分（使用者指定）。
- 聯機：主機權威星狀拓撲，協定 stamp 目前是 `MC2NET-12`，搜房共用 UDP 27015。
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
- ASan＋UBSan：見 `doc/DEVELOPMENT.zh-TW.md`「記憶體與未定義行為檢查」（Debug、`-fno-sanitize-recover`，執行加 `ASAN_OPTIONS=detect_leaks=0`；同時跑太多聯機情境會記憶體不足，一次 3 個）。

## 最近一次結果（2026-12-05）

- 完善測試：新流程 `memory_missions`（連打 5 場戰役任務）、`memory_rooms`（連開 6 次聯機房間），每輪回主選單記一次 C 配置器存活量（`MC2_MEM_REPORT`、`gos_AllocatedBytes`），不准持續增加；拿掉聊天視窗修正時確實失敗（每輪 +440 KB）。只在 GL 跑：GPU 版的增加來自 SDL Vulkan 描述子池（ASan 記憶體剖析確認，逐輪減半），不是遊戲洩漏。`unit_stuff` 加跑原版 Chain、SafeChain、SortedChain、Table、Tree、MString、NotationFile、FileStream 自我測試和矩陣反矩陣檢查（原版兩個矩陣測試是空殼），實作原本會 STOP 的 GameOS 檔案函式（`gos_FindFiles`、`gos_GetFile`、`gos_DoesFileExist`、`gos_CreateDirectory`、`gos_DeleteFile` 等）。測出並修掉：`FileStream`／`DynamicMemoryStream::WriteBytes` 參數是 `DWORD`、基底是 `size_t`，沒覆寫到（寫檔寫進空指標、動態串流不會變大）；`FileStream::Close` 沒清指標，解構時重複釋放；`READWRITE` 開檔用了不存在的模式 `"rwb"`（實際唯讀）；`gos` 開檔不轉 `\`；`NotationFile` 遇 `!` 指令會停下的除錯 `PAUSE`。聯機位置比對改成跳過機器卡住後的第一秒（全套負載下客端停 6 秒後先記舊位置，`stress` 第 63 秒差 713）。`-Woverloaded-virtual` 掃過全部原始碼：其餘都是原版有意的多載；`BattleMech::calcSpriteSpeed` 呼叫到基底 `getVelocityOfGesture`（永遠 0），ABL 指定速度時機甲一律全速跑；原版註解寫明要依步行／跑步速度選擇，使用者決定照註解修（`Mech3DAppearance` 改成真的覆寫），全套 23 項通過。Debug 與 RelWithDebInfo 的 `unit_stuff` 25/25，ctest 33/33。
- 遊玩中的記憶體洩漏：同一行程把「新戰役→打完任務→回主選單」跑 1、3、6 次，以及「開聯機房間→離開」跑 8 次，比較 ASan 洩漏報告（依配置位置）和每輪主選單時的存活記憶體。修掉會隨次數增加的：讀取畫面每次切解析度重讀進度條圖（約 76 KB）、`aListBox` 解構時沒刪捲動條、結算畫面駕駛員卡片範本（重複配置、`s_icons[7]` 和屬性條沒刪、沒陣亡駕駛員時範本沒刪）、簡報畫面目標標記、新戰役／聯機時庫存只清清單沒刪機甲、戰術小地圖貼圖每場任務一張（約 65 KB＋驅動那份）、聊天視窗每開一次房間整個重建（約 440 KB）、後勤 ABL 模組、`UserHeap` 名稱、`MemoryBlock` 的 gos 堆、存檔對話框的日期字串。修好後戰役和聯機循環的記憶體都持平；結束時剩下的 61 KB 是原版刻意不釋放的單例。ctest 33/33；ASan 版全部 27 個流程和 9 個聯機情境通過。全套第二次 23 項 489 秒全過；第一次 `net-ammo` 在負載下同步偏差（第 58 秒差 365），單獨重跑、同時跑 3 次也都通過，記為偶發。
- 整體除錯／最佳化／重構：ASan＋UBSan（含對齊、遇錯即停）跑完 ctest、全部流程和全部 17 個聯機情境，修掉：packed 聯機訊息的結構成員改用 memcpy、主機斷線時客端用 `commanderID=-1` 讀玩家表、地圖上緣外的格子位移負數、`MoveMap` 沒初始化的 `moverWithdrawing`（任務開場尋路讀到垃圾值）、單位陣亡時 `1 << -1`、ABL 程式碼區與舊存檔 bool 的未對齊讀取、`mechicon`／`estring`／`terrobj` 的空指標 memcpy、`heap.cpp` 讀堆疊取呼叫位址；`mk_model` 的 use-after-move。重構：`IsHumanPlayer`／`IsPresentPlayer` 取代 14 處重複條件；遊戲 Mod 雜湊延後到第一次聯機才算。ctest 33/33，全套 23 項 429 秒全過。`data/sound/noise.pak` 第 0 包解壓長度不符是原版資料問題（上游已容錯），沒改。
- F9 Mod 客端／權威部分：Mod 檔案依遊戲路徑自動分類（貼圖、音效、字型、影片、shader、文字等算客端；`data/objects`、任務、地圖、ABL、認不出的檔案算權威，`.fst` 依內容）。聯機只比對權威部分的檔案雜湊（`MC2NET-12`）：只差客端部分照常加入開始、不提示；權威部分不同可加入，聊天欄說明主機和自己的遊戲 Mod、所有人看到誰不同，主機不能開始（按了會說明）。`mc2mod validate/list/which` 和 Mod Studio 顯示分類。新聯機情境 `gamemods`，`away` 改成檢查不提示。ctest 33/33，`gamemods`、`away` 通過。
- F8 Mod 入門範本（Mod Starter Kit，`starter_kit`）：隨遊戲附在 `<遊戲>/mods/starter_kit.mc2mod`，預設不啟用；六個例子（主選單貼圖字樣、百科全書按鈕文字英／繁中、ER Laser 傷害 2.5→9.9 和說明文字、主選單音樂、`support.pak` 嗶聲、粗體按鈕字型），`guide/` 逐項說明。原始檔 `examples/mods/starter_kit/`，`scripts/make_starter_kit.py` 從原版檔重做。複製成新 Mod：`mc2mod new-from`、Mod Studio「新增 Mod」→「複製『Mod 入門範本』」。`mod.ini` 新增 `name.<代碼>`／`description.<代碼>`，選項的 Mod 分頁顯示「Mod 入門範本」。新流程 `starter_kit`、`starter_kit_stats`、`starter_kit_off`（英文、繁中；`MC2_TEST_MOD_FILES` 確認六個檔都被開啟，`MC2_TEST_SHOW_TEXT` 改成可用 `|` 分多段、`=` 整段相同）。CI 的 Linux 建置產物加上 `mc2mod`（`prepare_game_dir.sh` 用它打包）。ctest 33/33，全套 22 項 455 秒全過。
- F7 Mod 改遊戲文字：Mod 放 `localization/<語言>/strings.txt`（`IDS_名稱<TAB>文字`，只列要改的），依載入順序逐條覆蓋；`en` 改英文，其他語言沒譯文時才用 Mod 的英文。壞條目（不存在的名稱、佔位符不同、字型檔名被改）略過並記錄。Mod 也能新增整種語言（`language.ini`＋`strings.txt`）。`mc2mod check`／`validate` 和 Mod Studio 的新「遊戲文字」分頁（搜尋、編輯、即時檢查）用同一套檢查；`check_translations.py --self-test` 和 `unit_mods` 共用 `tests/fixtures/string_checks.tsv`。新流程 `mod_text`、`mod_text_off`，英文、繁中都確認主選單按鈕顯示 Mod 的字、關掉後恢復。ctest 33/33（`unit_mods`、`unit_language`、`tool_mc2mod`、`tool_modstudio`、`translations` 都加了測試），全套 22 項 447 秒全過。測試用 `MC2_TEST_SHOW_TEXT` 讓遊戲記錄畫面上出現的文字。
- F6 選項的 Mod 分頁：五個分頁（原本四個按鈕縮窄）；清單、勾選、依賴自動帶入或一起取消、「套用」→ 確認重啟（否：保留勾選）、勾選和已存設定不同時離開選項會詢問（返回／放棄變更）；命令列指定或任務中不能改。聯機：房間廣播帶主機的 Mod 清單（`MC2NET-11`），Mod 不同的房間在列表標示「（Mod 不同）」，加入後聊天欄提示，仍可加入。新流程 `mods_tab`、`mods_after_restart`（英文、繁中都過），聯機 `away` 的主機改帶 Mod 並檢查客端收到提示。ctest 33/33，全套 22 項通過（GPU 截圖的教學兩張曾因和 GL 組同時用預設埠開房失敗，已改用各自的埠）。測試用 `MC2_TEST_NO_RELAUNCH` 只記錄重啟不真的重開。
- F5 Mod 打包檔：`.mc2mod`（zip）放進使用者資料夾的 `mods/` 就能用，遊戲檢查後解到 `mods-cache/`（檔案有變才重解）；開關記在 `mods.cfg`；預設模式下壞掉或不能用的 Mod 只列出原因並略過，遊戲照常啟動（`-mods`、`-modpack` 仍然一有問題就停止）。`mc2mod package` 和 Mod Studio 改輸出 `.mc2mod`，新增 `mc2mod install`。截圖 `main_menu_mods` 改用打包檔，畫面不變。ctest 33/33（`unit_mods` 加打包檔、惡意路徑、zip bomb、選擇與預設模式），gl 流程全過。
- 語言解耦：語言改成資料，`localization/<code>/` 放 `language.ini`（名稱、`[ui]` 版面設定、建包用字型）＋`strings.tsv`＋`fonts/`，程式不再寫死任何語言（`gos_language.h`）；選項的語言按鈕在已安裝語言間輪換；`build_language_pack.py --all`、`check_translations.py`、CI、run_e2e 都改成逐包處理，加新語言只要加資料夾。重建的繁中字型與舊的逐位元組相同。ctest 33/33（新增 `unit_language`），全套 22 項 433 秒全過。
- 翻譯不准動到路徑：所有讀遊戲檔的路徑都經過 `gos_ModResolvePath`，相對路徑裡有非 ASCII 字元就記 `[l10n] non-ASCII game file path`，各套測試看到這行或 `[pilot] no picture` 就失敗（`scripts/log_checks.py`）。gpu 煙霧測試和流程、每個聯機情境的 client（沒有 client 時是 host）用繁中跑，並設 `MC2_L10N_MARK=1`（還沒翻譯的文字也加「」）和 `PilotVideos`。取代原本 7 個 `_zh` 流程，全套 22 項 431 秒全過（之前 497 秒）；ctest 32/32（新增 `unit_l10n_mark`，`zh_tw_translations` 多查「原文是檔名的字串只能譯成 ASCII 檔名」）。反向驗證：把駕駛員檔名改回用顯示名稱，`mission_commands` 失敗（`data/movies/「hacks.tga`）。新抓到並修好：輸入框以位元組移動游標、Backspace 會把中文刪成亂碼（改成 UTF-8）；戰役自動存檔檔名用了會被翻譯的文字（改用英文原文）。
- 測試加速第二輪：全套 22 項 474 秒全過（流程 16→22＋繁中 7，ctest 31/31）。新流程 `mp_player_prefs`（玩家設定：名字、顏色、徽章寫進 options.cfg）、`mission_commands`（框選、移動、跑步、三個指令頁、守衛、小地圖、方向鍵、停止）、`rain_mission`（mc2_10 下雨＋快速存讀；流程可用 `"prefs"` 改 minprefs 的一行）。覆蓋率（gcov，第一輪）：行 51.2%、函式 52.1%；仍沒覆蓋：salvagemecharea、artlry、更新安裝 `gos_update_install`。CI 雙機時客端、主機按幀數跑腳本會在 CPU 忙時錯開（shard 1 的 coop、logistics、hostlost 失敗）：聯機測試加 `-frame-pace 3`（每幀至少 3 ms 真實時間），run_e2e 設 `LP_NUM_THREADS=1`。覆蓋率版（慢約 3 倍）每幀超過 3 ms，雙機情境仍錯開，聯機覆蓋率只算單機情境。
- 測試加速：本機 4 核全套 22 項 303 秒（CI 原本依序跑約 33 分鐘）。單項：截圖 186→32 秒（20 張與每幀都畫時逐位元組相同）、16 個流程 21 秒、聯機每個情境約 25 秒（CI 原本 70–100 秒）。新加 6 個繁中流程；`classic_ammo` 第一次在 CI 跑。改快後 `ammo` 失敗：聯機送出頻率用的是真實時間，測試裡遊戲比真實時間快約 15 倍，改用 GameOS 時鐘（遊戲中等於真實時間，玩家不受影響），流量仍是 4.8 KB/s。

- 單位上限 255：聯機 stress 通過（敵軍 120＋玩家 2，編號 130–251，雙方名單、位置一致）。主機一個客端：流量平均 4.0 KB/s、最高 6.3 KB/s（以遊戲時間計；本機兩個實例加軟體繪圖，遊戲只跑到約一半速度），其中 MOVER_UPDATE 3.4、AMMO_UPDATE 0.2（改前 1.6）。模擬每幀平均約 1.4 ms（尋路 0.73、單位 0.47、碰撞 0.11、偵測 0.02），最慢一幀尋路 4.4 ms；perf：主執行緒的遊戲程式只佔 15%，大部分是軟體繪圖。ctest 31/31。駕駛員超過 125 人時命令佇列池不夠（快速存檔讀回當掉），改成每人一份；感測器池 150 → 400。

- M4 G0：聯機 genmap 通過（敵方機甲 110 秒到目標，實走 6314、直線 3000，最北到 y=-490，沒有穿過山脊）；mission 通過且開場敵軍 30/30（修正前 28）。修了三個問題：玩家機甲覆蓋地圖 Part 產生的敵方機甲（`Logistics::beginMission` 把 `numMechs` 歸零）；產生器把玩家 Part 的 `TeamID` 都寫成 0（空降點對不到，單位全落在原點）；整數型大腦格子寫成 `f Value`，讀檔提早結束，靜態變數（目的地）沒讀到。
- M3 C4 後全套：截圖 20/20、流程測試全過；聯機 battle、logistics、version、away、rejoin、abort、hostlost、solo、effects、coop、ammo、classic_ammo、tutorial、mission（含雙方結算「success, 5/5, 0/2, B」）全部通過；ctest 31/31。修掉繁中結算行用了字型沒有的全形空白（會讓繁中補丁建不出來）。CI 的 mission 曾失敗：`prepare_game_dir.sh` 沒複製 `coop01purchase.fit`，遊戲停在 PAUSE；改成複製整個 `data/missions`，地圖的商店檔不存在時改用陣營清單（本機拿掉商店檔跑 mission 通過）。
- M3 C0–C3：ctest 31/31；截圖 20/20（教學兩張基準圖改為 coop01 房間、7 張卡）；聯機 mission（敵軍雙方一致、階段依序、增援出動、撤離勝利）、battle、solo、coop 通過。修了三個原有問題：`pointerOnHeap` 留著除錯中斷（簡報選到沒有模型的目標就結束遊戲）、建築被佔領後感應器偵察記錄指向它導致當機、地形過渡貼圖寫回 `data/textures` 讓不同地圖互相覆蓋（戰役出現洋紅色地塊）。

- S6：ctest 31/31（新增 `unit_tutorial`）；截圖 20/20（新增 `tutorial_ask`、`tutorial_card`，GPU 也比對通過）；聯機 tutorial（英文與繁中）、solo、effects、coop、ammo、logistics 通過。
- S1：ctest 29/29（新增 `unit_coopconfig`；`unit_netlayout` 更新為 `MC2NET-6`）。
- S5：聯機 solo（coop 單人跑 184 秒不自動結束、中止回房間；原版一人不能開始）、battle、abort 通過。
- CI 的 coop 情境曾失敗：CI 上客端加入較晚（主機第 3000 幀後），預算縮減讓主機已準備的配置失效（設計如此）。coop、ammo 的主機準備改到第 4800 幀，本機兩者通過；失敗時腳本會印出雙方 `[net]`/`[coop]` log。
- 選項「無限彈藥」標註（戰役＆單人任務）；聯機 classic_ammo 確認原版房間的無限彈藥設定有效（先前懷疑的覆蓋問題不存在）。
- S3：聯機 ammo（彈藥會用完、80 秒補給後回升、客端跟主機一致）、coop、battle 通過；ctest 30/30（`MC2NET-8`）。
- S2：聯機 coop（兩人預算 90 萬、雙方收到對方配置並更新、房間顯示全隊配置）、logistics（原版）通過；ctest 30/30（`unit_netlayout` 更新為 `MC2NET-7`）。
- S4：ctest 30/30（新增 `unit_modifiers`）；截圖 18/18、流程測試全過（單人結果不變）；聯機 effects（著火燒毀→自動結束、無人獲勝）、solo、battle 通過。
- 先前：本機 ctest 28/28；流程測試全過（campaign、solo_mission、mech_designs 另跑繁中）；聯機 logistics、battle 通過；拿掉 `misc.fst` 時跳「檔案遺失」並結束。
- test.62 CI：Linux、Windows 通過，macOS 沒排到 runner（使用者說這次不用補）。
- 注意：Linux 遊戲載入的是 `libmc2res.so`。

## 下一步

1. 等使用者 M3 實機回報（M3 問題優先修）。收到後才開始 M4 G1。請使用者用 test.66 測。
