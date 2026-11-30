# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/code-map.md)，計畫看 [ROADMAP](doc/ROADMAP_MULTIPLAYER_ZH.md)。
> 最後更新：2026-11-30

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
- 最新測試版：[v0.1.1-test.62](https://github.com/hyouka0904/mc2/releases/tag/v0.1.1-test.62)（dev `e558083`；macOS 這次沒建成：runner 15 分鐘沒排到被取消，只有 Windows／Linux）。
- 停在停止點 1＋U-a：等使用者實機回報。**收到回報前不開始 M2。**

## 待使用者實機確認

1. M1、N9、U1–U3：Windows＋Linux 兩台搜房、加入、對戰、版本提示。
2. 區塊更新：連發兩個測試版，第二次應只下載程式區塊；裝在 Program Files 時跳 UAC。提示框顯示預計下載量，下載中顯示「已下載／總量 MB（%）」。按「稍後」後重開遊戲會再提示；選項 > Gameplay 的更新按鈕可直接下載。
3. 大廳：
   - 房主從 System 選單離開後，客端的畫面。
   - 「暫離／我回來了」的中文寬度，長房名和 AWAY 按鈕會不會重疊。
   - 房主暫離時，客端看得到、房主不能開始。
   - 同隊時聊天出現 TEAM。
   - Windows 網卡名稱（中文 Windows）。
   - 打開 Map Info 時，後面的玩家列仍在。
   - TEAM 下拉清單展開時數字完整（`7efe2f9`）。
   - 重新進 Prepare 再按 Back 仍保持 ready；離開房間再加入不會閃退。
4. 聯機對戰（這一輪修正）：
   - 雙方看得到對方機甲，中立單位會正常反應（`29ce86c`）。
   - 房主暫停選單「中止任務」→ 所有人經結算回到房間，第二局能正常開始。
   - 對戰中按 F9：記分板下方有聊天面板，可選收件人；打字時快捷鍵不作用。
5. 機甲設計：主選單「機甲設計」與 System 選單按鈕 → 「自訂機甲」並命名存檔 → 回來時模型預覽仍在 → 原版連機對戰的購買清單一定列出所有自訂配置；陣營沒有該機甲／裝備或房主「禁用自訂型號」時呈灰色，點下去跳出原因；從戰役 System 選單進出後，戰役小隊和資金不變。
6. 畫面：
   - 所有畫面固定用 800×600 版面、拉伸填滿視窗（無黑邊）；解析度只決定視窗大小，選項只列 4:3。進任務不跳動，HUD、暫停選單、確認框位置與原版一致。
   - 遊戲解析度大於桌面時，視窗縮小置中，HUD 完整。
   - 主選單右側中文說明字變大；機甲庫存變體名、駕駛員專長、部署圖示上的駕駛員名不再超框或過小；專長名稱有中文。
7. 戰役 System → 回到主選單 → 儲存，`Autosave.fit` 能否讀回。
8. 機甲顏色預覽（選項畫面和戰場）、繁中語言切換、小字清晰度。
9. 擱置：選項畫面預覽機甲「穿模」，使用者說先不處理。
10. 上一輪（test.61）：
    - 機甲實驗室：把武器拖到同形狀的武器上會互換位置。
    - 房主中斷：客端（房間或對戰中）回主選單並跳「與房主的連線已中斷」。
    - 開始提示、加入／離開訊息：每個人用自己的語言顯示（協定 `MC2NET-5`）。
    - 出生點：隨機分配，先避開中立砲塔射程；中立砲塔在被佔領前攻擊所有玩家。
    - 更新：關掉遊戲後再下載會接著下載；斷線重試時顯示「重新連線中」。
    - 暫離時按開始的錯誤音效重播兩次：測試重現不了（只播一次），只修了一般按鈕按下＋放開各響一次的問題，要再確認。
11. Mod Studio（F1–F4，test.61）：
    - Windows：安裝程式勾選「Mod Studio」後開始選單有捷徑；沒勾選的安裝更新後不會多出工具。介面中文（微軟正黑體）、檔案對話框、拖放匯入。
    - macOS：dmg 裡的「MechCommander 2 Mod Studio」能開啟遊戲內的工具；Metal 著色器在工具內編譯後遊戲能用。
    - Linux：AppImage 加 `--modstudio` 開啟工具。
    - 不碰命令列做一個改雷射數值的 Mod（`compbas.csv`），從工具啟動遊戲後數值有變。
    - 在 Blender 匯入匯出的機甲 glTF、改形狀後匯入，遊戲裡外觀改變，能走、射擊、被打壞。
12. 這一輪（test.62）：
    - 維修車：對移動中的機甲下維修指令 → 機甲停下原本的動作朝維修車走、維修車追著機甲現在的位置走，兩邊靠近後都停下才開始維修動畫（沒有自動測試，要實機看）。
    - 繁中：維修車等車輛駕駛員說話時有頭像／影片，不再跳「找不到 data/movies/維修.tga」然後閃退。
    - Windows：遊戲的訊息視窗中文不再是亂碼（例如把 `misc.fst` 改名後啟動：要跳「MechCommander 2 檔案遺失」並說明重新安裝或再更新一次，按確定後結束）。

## 未完成事項

- U4 minisign 簽章：需要使用者建立 secret `MINISIGN_KEY`，不急。
- 之後的里程碑：M2–M8、U5–U7、L4–L6，見 ROADMAP。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 使用者回報的新功能先寫成任務放進 `doc/BACKLOG_ZH.md`，使用者指定後才做；修 bug、改既有功能照常處理。
- HANDOFF 在每個重要階段完成後更新，跟該階段的改動放在同一個 commit，不單獨發 commit（使用者指定）。

## 重要決策

- 名稱：原版的多人模式叫「原版連機對戰」（中文介面），和之後的新聯機模式區分（使用者指定）。
- 聯機：主機權威星狀拓撲，協定 stamp 目前是 `MC2NET-5`，搜房共用 UDP 27015。房間 1–4 人，一人可開。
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
scripts/run_screenshot_tests.py game shots [--renderer gpu]
scripts/run_flow_tests.py game --renderer gl
timeout 900 python3 scripts/run_net_test.py game [--scenario logistics|version|away]
```

- 測試前要把 `build/mc2` 和 `build/out/res/libmc2res_64.so` 複製到遊戲目錄（Linux 要改名成 `libmc2res.so`，遊戲載入的是這個名字），否則會跑到舊版本，或出現 missing string res。
- ASan：`-DCMAKE_BUILD_TYPE=Debug -DMC2_ENABLE_ASAN=ON`。`unit_stuff` 的洩漏報告來自原版記憶體池，可以忽略。

## 最近一次結果（2026-11-30）

- 本機 ctest 28/28；流程測試全過（campaign、solo_mission、mech_designs 另跑繁中）；聯機 logistics、battle 通過；拿掉 `misc.fst` 時跳「檔案遺失」並結束。
- test.62 CI：Linux、Windows 通過，macOS 沒排到 runner（使用者說這次不用補）。
- 注意：Linux 遊戲載入的是 `libmc2res.so`。

## 下一步

1. 等實機回報；有問題就先修。
2. 使用者確認後開始 M2，順序 S5 → S1 → S4 → S2 → S3 → S6（ROADMAP 第 4 節），做完再停下來等實測。
