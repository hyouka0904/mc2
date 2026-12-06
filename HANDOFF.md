# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)（各里程碑在 `doc/roadmap/`）。
> 最後更新：2026-12-06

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
- 最新測試版：[v0.1.2-test.76](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.76)（dev `c34c75d`：M3＋G0＋聯機單位上限 255＋L4 中文輸入法；L6 的測試與文件還在分支上）。
- 停止點 1＋U-a 實機測試通過（2026-11-30：雙機搜房對戰、中止任務回房間、房主斷線、各自語言訊息、區塊更新）。
- 正式版 v0.1.1 已公開（master `9c04233`，2026-12-01）。
- **M2 完成**（框架＋自動測試）：S1、S5、S4、S2、S3、S6。
- **M3 完成，等實機測試**（已併 dev）：C0 敵軍、C1 地圖 coop01、C2 目標與階段、C3 商店、C4 結算畫面、從地圖清單選合作模式、教學 7 張卡、說明書。
- **M4 G0（PoC）通過**（使用者同意在等 M3 實測時先做 G0；G1 起等 M3 回報）：`scripts/genmap_poc.py` 寫出地圖 `gen_poc`，遊戲載入時建移動資料（`code/gen/genmap.*`），敵方機甲會繞過山脊走到目標。已併 dev（test.66）。
- **聯機單位上限 96 → 255**（使用者要求，已併 dev，test.74 起）：chunk 的單位編號改 8 位元（`MC2NET-10`）；駕駛員池 256、ABL 實例 400；合作敵軍最多 120（一個隊伍的上限）。另外：音樂改成播放時解碼（換曲卡頓 60／393 ms → 3／5 ms）、彈藥更新只送有變的單位。量測工具 `MC2_NET_TRAFFIC`、`MC2_PROFILE_SIM`，聯機 `stress` 情境。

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
- ASan＋UBSan：見 `doc/dev/testing.zh-TW.md`「記憶體與未定義行為檢查」（Debug、`-fno-sanitize-recover`，執行加 `ASAN_OPTIONS=detect_leaks=0`；同時跑太多聯機情境會記憶體不足，一次 3 個）。

## 最近一次結果（2026-12-06）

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
2. 等使用者 M3 實機回報（M3 問題優先修）。收到後才開始 M4 G1。請使用者用 test.76 測。
