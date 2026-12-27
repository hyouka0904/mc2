# 專案架構

[English](../../en/dev/architecture.md) ｜ [開發說明](../DEVELOPMENT.md)

## 專案架構

### 分層結構

程式由上而下分為四層，上層只依賴下層：

```
┌──────────────────────────────────────────────────────────────┐
│ code/      遊戲邏輯：任務、機甲與載具、AI、戰鬥、後勤畫面、UI     │
├──────────────────────────────────────────────────────────────┤
│ gui/       UI 元件（按鈕、清單、字型、動畫）                      │
│ mclib/     遊戲引擎：地形、物件、路徑搜尋、ABL 腳本、貼圖管理       │
│   ├ mlr/     繪圖管線（MLR, 3D 模型與頂點池）                     │
│   ├ gosfx/   特效系統（粒子、卡片、形狀特效）                     │
│   └ stuff/   數學與容器函式庫（向量、矩陣、四元數、鏈結串列、串流）  │
├──────────────────────────────────────────────────────────────┤
│ GameOS/    平台抽象層（本專案重新實作的部分）                     │
│   ├ include/   原始 GameOS 介面 + Win32 型別定義                 │
│   ├ gameos/    以 SDL3 / SDL3_mixer 實作視窗、輸入、音效、檔案、字型；  │
│   │   └ render/  繪圖後端介面（Device / Shader / PipelineState）；     │
│   │       ├ gl/  OpenGL 實作（全專案唯一呼叫 OpenGL 的地方）        │
│   │       └ gpu/ SDL3 GPU 實作（Vulkan / D3D12 / Metal）            │
│   │            utils/ 為影像、矩陣、截圖、輸入腳本等工具             │
│   └ src/       Win32 API 的替代實作（字串、檔案、訊息框、時間…）    │
├──────────────────────────────────────────────────────────────┤
│ 第三方：SDL3（含 mixer、ttf）、GLEW、zlib、pl_mpeg、ENet     │
└──────────────────────────────────────────────────────────────┘
```

### 目錄說明

| 目錄 / 檔案 | 說明 |
|---|---|
| `code/` | 遊戲主程式（約 200 個檔案）。入口在 `mechcmd2.cpp`，負責初始化、命令列解析與主迴圈。 |
| `mclib/` | 遊戲引擎核心。例如 `move.cpp`（A* 路徑搜尋）、`pqueue.cpp`（路徑搜尋用的優先佇列）、`txmmgr.cpp`（貼圖與繪製批次管理）、`abl*.cpp`（ABL 任務腳本直譯器）、`ffile.cpp` / `packet.cpp`（`.fst` / `.pak` 資料包格式）。 |
| `gui/` | 介面元件庫。 |
| `GameOS/` | 平台層，見上方分層圖。 |
| `shaders/` | GLSL 著色器。OpenGL 後端執行時從遊戲目錄的 `shaders/` 載入；建置時另外編成 SPIR-V / MSL / HLSL（見「著色器」）。 |
| `res/` | 字串資源動態函式庫 `libmc2res_64.so`，以及遊戲碼引用的 `resource.h`（控制項與對話框 ID）。`res/strings/strings.res.h` 定義每個 `IDS_*` 的編號，`res/strings/strings.res.cpp` 是英文原文。`res/strings/original/` 保留原作者最早產生它們的 `Script1.rc` 和 `res_conv.pl`，已不再更新。 |
| `tools/data_tools/` | 資料建置工具：`aseconv`（ASE 模型轉 TGL）、`makefst`（打包 / 解包 `.fst`）、`makersp`（產生檔案清單）、`pak`（打包 / 解包 `.pak`）。 |
| `tools/text_tool/` | 字型烘焙工具：把 TTF 字型轉成遊戲使用的字型圖集（`.bmp`）與字元資訊（`.glyph`）。不需要顯示器。 |
| `GameOS/gameos/mods/` | Mod 系統（`mod_system.h`：版本、manifest、Modpack、載入順序、檔案覆蓋層；`gos_mods.h`：遊戲端掛勾）。 |
| `tools/mc2mod/` | Mod 製作工具 `mc2mod`（建立、檢查、列出、解析載入順序）。 |
| `examples/mods/`、`examples/modpacks/` | 範例 Mod 與 Modpack（也用於自動測試）。 |
| `thirdparty/enet/` | ENet 1.3.18（MIT 授權）可靠 UDP 函式庫，區網聯機用。遊戲只透過 `GameOS/gameos/net/gos_net.h` 使用它（連線、可靠／不可靠通道、在遊戲埠 27015 上回應房間探索查詢）。 |
| `thirdparty/pl_mpeg/` | 單檔 MPEG-1 影片／MP2 音訊解碼器（MIT 授權），播放過場動畫用。`code/mc2movie.cpp` 把每幀轉成 RGBA 更新到一張材質，以一個四邊形畫出，所以所有繪圖後端都能顯示；動畫的聲音經 `gosAudio_*PCMStream` 送進 SDL3_mixer。若 `data/sound/` 有同名 `.wav`，則改播那個檔案。 |
| `thirdparty/ARM/` | 原版 XNA ARM（素材資源管理）介面的標頭檔，`mclib/msl.cpp` 和 `aseconv` 用它記錄素材關聯；本移植版一律編譯它的空實作（`LINUX_BUILD`）。 |
| `tests/` | 自動化測試（見[自動化測試](testing.md#自動化測試)）。 |
| `scripts/` | `prepare_game_dir.sh`（建置遊戲資料並組出可執行的遊戲目錄）、`smoke_test.sh`（無頭端到端測試），以及測試、打包、效能量測腳本。 |
| `cmake/MC2Dependencies.cmake` | 取得 SDL3 / SDL3_mixer / SDL3_ttf：優先用已安裝的版本，否則自動下載固定版本並靜態編譯。 |
| `.github/workflows/ci.yml` | GitHub Actions：建置、單元測試、實際執行遊戲的冒煙測試。 |
| `doc/` | 玩家說明書與 Mod 說明。 |

### 遊戲資料流程

遊戲資料不在本 repo，而是放在 [mc2srcdata](https://github.com/alariq/mc2srcdata)。建置流程如下：

```
mc2srcdata（原始素材）
   │  aseconv / makefst / makersp / pak / text_tool / ffmpeg
   ▼
*.fst、*.pak、data/、assets/（打包後的遊戲資料）
   │  scripts/prepare_game_dir.sh
   ▼
遊戲目錄：mc2 + libmc2res.so + shaders/ + 遊戲資料
```

執行時，`File::open()` 會先找遊戲目錄中的散檔，找不到再到 `.fst` 資料包中找。
