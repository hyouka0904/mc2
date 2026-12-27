# 交接資訊（HANDOFF）

> 只記下次接手需要的狀態。改動細節看 `git log`，設計和檔案位置看 [code-map](doc/zh-TW/code-map.md)，計畫看 [ROADMAP](doc/zh-TW/roadmap.md)（各里程碑在 `doc/zh-TW/roadmap/`），新需求看 [BACKLOG](doc/zh-TW/backlog.md)。
> 最後更新：2026-12-27

## 任務目標

- MechCommander 2 原始碼移植：跨平台（Windows、Linux、macOS）、繁中、自動更新、Mod，加上新的區網聯機玩法（ROADMAP M2–M8）。

## 目前狀態

- 正式版 v0.1.1（master `9c04233`，2026-12-01）。最新測試版 [v0.1.2-test.104](https://github.com/hyouka0904/mc2/releases/tag/v0.1.2-test.104)（dev `cc397e9`，迷霧視野依感測器分級）。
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
- BACKLOG 待挑：F16 模型、貼圖支援更多外部工具（FBX、OBJ、DAE…，部位對應、動畫）；F17 武器特效匯出編輯（`mc2.fx` 拆解、序列幀匯入、單一特效覆蓋）。待確認項目已照建議定案。
- M8 A0 細項（畫面內插等）見 `doc/zh-TW/roadmap/m8.md`。

## 工作規則（使用者指定，補充 CLAUDE.md）

- 工作分支 `claude/admiring-maxwell-3xhqba`。推 `dev` 要先問（使用者說「要」才合併並發測試版，README 連結更新也一樣）。不碰 master 和 tag，不開 PR。
- 原版行為優先；確認是 bug 才改。
- 新功能先寫進 `doc/zh-TW/backlog.md`，使用者指定後才做；修 bug、改既有功能照常處理。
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
ctest --test-dir build --output-on-failure
timeout 1500 python3 scripts/run_e2e.py game --srcdata ../mc2srcdata --out e2e   # 全部端對端測試，平行（本機 4 核約 8 分鐘）
timeout 1500 python3 scripts/run_e2e.py game --only 'net-*,flows-gl'             # 只跑部分
```

- 測試前把 `build/mc2` 和 `build/out/res/libmc2res_64.so` 複製到遊戲目錄（Linux 改名 `libmc2res.so`）。
- 容器重開後要重裝 glslang-tools、spirv-tools、spirv-cross、mesa-vulkan-drivers、libegl1、fonts-noto-cjk，否則 gpu 組和 zh-TW 組會失敗。
- ASan＋UBSan 見 `doc/zh-TW/dev/testing.md`「記憶體與未定義行為檢查」（一次最多 3 個聯機情境）。
- Blender 無介面測試：scratchpad 的 venv 裝 `pip install bpy` 即可（流程見 `doc/zh-TW/modding-tools.md`「用外部軟體修改」）。

## 最近一次結果（2026-12-27）

- 文件分語言資料夾 `doc/en/`、`doc/zh-TW/` 已完成（4fd271e）。
- F16 進行中（這次提交是半成品，能編譯、ctest 44/44）：
  - 已加：`cmake/MC2ModKitDeps.cmake`（stb_image、libwebp v1.6.0、Assimp v6.0.2，選項 `MC2_MODKIT_ASSIMP`、`MC2_MODKIT_WEBP`）；`mk_image` 讀 JPG／PSD／GIF／WebP／DDS（BC1–3、未壓縮）、寫 PSD、`resized`（面積平均／雙線性）、`fitTexture`（非 2 的次方調到最近的 2 的次方、超過 1024 縮小）；`mk_assimp.{h,cpp}`（`exportModel`／`importModel`，經 glTF 轉 FBX／DAE／OBJ／3DS／X／PLY／STL）；`mk_model.h` 的 `ModelImportOptions`、`requiredParts` 宣告。
  - 還沒做／沒測：`importGltf` 還沒用 options（部位對應、自動配對、缺部位補位、`--fit`、`turn`、`wrapper_node` 丟掉 Assimp 的根節點、`flat` 格式用原模型的中心）；有原模型時依角點還原頂點編號、旗標、面法線、顏色（讓沒改的模型各格式來回相同）；`requiredParts` 未實作；`mc2mod` 指令（model export/import 用新格式、`--map`、`--fit`、`--turn`，texture import 自動 `fitTexture`）；Mod Studio；.agl 動畫匯出匯入；`unit_modkit`／`tool_mc2mod` 測試、e2e 截圖；文件兩語；新格式都還沒實際跑過。
- 之前：Blender 改模型、特效貼圖與雷射光束都能換進遊戲；e2e 45/45 綠（cc397e9）。

## 下一步

1. 完成 F16（見上面「還沒做」），再做 F17（特效拆解、覆蓋、序列幀），找 bug 修到找不到，併入 dev 發測試版（使用者已同意，2026-12-27）。
2. 使用者回報驗證清單的結果時優先修。
