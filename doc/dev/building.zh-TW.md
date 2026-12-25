# 建置與執行

[English](building.md) ｜ [開發說明](../DEVELOPMENT.zh-TW.md)

## 在 Linux 上建置

已在 **Ubuntu 24.04（GCC 13、CMake 3.28）** 驗證過。

### 1. 安裝相依套件

```bash
sudo apt-get install build-essential cmake git libglew-dev libgl-dev zlib1g-dev libfreetype-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libxfixes-dev libxkbcommon-dev libpulse-dev libasound2-dev
```

Ubuntu 24.04 沒有 SDL3 套件，所以第一次設定時 CMake 會自動下載並靜態編譯固定版本的
SDL 3.4.8、SDL3_mixer 3.2.4（只開 WAVE 等不需外部函式庫的格式）與 SDL3_ttf 3.2.2（使用系統 FreeType），
產出的執行檔不依賴任何 SDL 共享函式庫。上面的 X11 / PulseAudio / ALSA 開發套件是讓 SDL3 能編進對應的後端。
若系統已安裝 SDL3（例如 `/opt/sdl3`），可用 `-DCMAKE_PREFIX_PATH=/opt/sdl3` 讓 CMake 直接使用。

### 2. 編譯

```bash
cmake -S . -B build
```

```bash
cmake --build build -j"$(nproc)"
```

未指定 `CMAKE_BUILD_TYPE` 時，預設使用 `RelWithDebInfo`（有最佳化、保留除錯資訊）。
其他選項：

| 選項 | 說明 |
|---|---|
| `-DCMAKE_BUILD_TYPE=Debug` | 除錯版，啟用 `gosASSERT` 等斷言 |
| `-DMC2_BUILD_TESTS=OFF` | 不編譯測試 |
| `-DMC2_ENABLE_ASAN=ON` | 啟用 AddressSanitizer 檢查記憶體錯誤 |
| `-DMC2_SDL3_SOURCE=AUTO\|SYSTEM\|FETCH` | SDL3 來源：預設 `AUTO`（有安裝就用、沒有就下載）；`SYSTEM` 只用已安裝的；`FETCH` 一律下載 |
| `-DMC2_BUILD_MODSTUDIO=OFF` | 不編譯 Mod Studio（不下載 Dear ImGui、glslang 和 SPIRV-Cross） |
| `-DMC2_MODSTUDIO_SHADERS=OFF` | 編譯不含著色器編譯器的 Mod Studio（不用 glslang／SPIRV-Cross） |

### 3. 產出檔案

| 檔案 | 用途 |
|---|---|
| `build/mc2` | 遊戲執行檔 |
| `build/out/res/libmc2res_64.so` | 字串資源（放進遊戲目錄時需改名為 `libmc2res.so`） |
| `build/out/data_tools/{aseconv,makefst,makersp,pak}` | 資料建置工具 |
| `build/out/text_tool/text_tool` | 字型烘焙工具 |
| `build/out/tools/mc2mod/mc2mod` | Mod 命令列工具：清單、檢查、格式轉換、打包 |
| `build/out/tools/mc2modstudio/mc2modstudio` | Mod Studio，視覺化的 Mod 工具（`doc/modding.zh-TW.md`） |

## 建置遊戲資料並執行

### 1. 取得遊戲資料

```bash
git clone https://github.com/alariq/mc2srcdata.git
```

過場動畫以 Git LFS 儲存。若已安裝 `git-lfs`，clone 後執行：

```bash
git -C mc2srcdata lfs pull
```

另外需要 `ffmpeg`：資料建置會把動畫轉成 MPEG-1（`.mpg`），遊戲用內建的 [pl_mpeg](../../thirdparty/pl_mpeg/pl_mpeg.h)（MIT 授權）解碼播放。

```bash
sudo apt-get install ffmpeg
```

### 2. 建置資料並組出遊戲目錄

```bash
scripts/prepare_game_dir.sh build mc2srcdata game
```

這個腳本會把資料工具複製到 `mc2srcdata/build_scripts`，執行資料建置（約 15 秒），
再把資料、執行檔、`libmc2res.so` 與 `shaders/` 組合到 `game/` 目錄。
它也會複製 repo 的 `data/coop`、`data/tutorial` 和 `data/missions`（合作模式的 AI 腳本和商店），並產生合作地圖。

#### 合作地圖

合作地圖不放在 repo 裡：`scripts/build_coop_maps.py <mc2srcdata> <game>` 用原版多人地圖加上 `scripts/coop_maps/<名稱>.json` 的配置，產生 `data/missions/<名稱>.fit` 和 `.pak`。地形、水面、地表色圖和樹木沿用原圖，配置檔指定：

- `anchors`：具名座標點，其他項目用 `"at"` 加上 `dx`/`dy` 參照。
- `objects`：新增的建築和砲塔（物件編號取自 `object2.pak`，第 7 隊是敵軍；`parent` 把砲塔連到控制塔、控制塔連到發電機）；`swaps`：把原圖的物件換成別的類型（用索引指定；不刪除物件，因為地圖記錄了它們佔的格子）。
- `units`：敵軍（`tier`：玩家人數達到這個值才出現；`brain`：`CoopGuard`，或 `CoopWave` 加上觸發目標 `trigger` 和目的地 `target`）；`drop_zones`：玩家出生點。
- `objectives`：原版的目標系統（`DestroySpecificStructure`、`CaptureSpecificStructure`、`MoveAnyUnitToArea`、`MoveAllSurvivingMechsToArea`、`BooleanFlagIsSet`；動作 `SetBooleanFlag`、`DisplayResourceTextMessage`），用旗標串起各階段。
- `coop`：`[CoopMission]` 的設定（`ExtractionObjective`、`ExtractionTime`、`ResupplyObjective`）；`settings`：`[MissionSettings]` 的設定，例如 `GameMode = "coop"` 和 `PurchaseFile`。
- 對戰地圖（M7，`pvp01`、`pvp02`）：`versus` 寫 `[Versus]`（`mode` 是 capture 或 annihilate，`points` 的陣地據點用 `base` 標是哪一方的）；物件、`swaps` 和目標可以帶 `team` 0 或 1；`claims` 把某點 `radius` 內原圖的砲塔、閘門和它們的控制站歸給一方（沒有主人的砲塔會打所有人）；`rival: <方>` 的單位是那一方沒有玩家時上場的 AI 小隊（大腦 `VersusRival`，走向 `target`）；出生點第 k 格是第 k % 2 方。

#### 產生地圖（M4 G0）

`scripts/genmap_poc.py <mc2srcdata> <game> [--seed N]` 從零寫出測試地圖 `gen_poc`：地形高度（從南邊伸出的山脊加隨機小丘）、地表色圖、合作模式 `.fit`（四個出生點、一台用 `GoTarget` 腳本的敵方機甲，`data/missions/warriors/gotarget.abl`）和空的移動資料。`.fit` 寫了 `[MissionSettings] b GeneratedMap = TRUE`，遊戲載入時才建移動資料（`code/gen/genmap.*`：地圖邊緣或坡度超過 33 度的格子不可通行，這個值和原版地圖吻合）。`prepare_game_dir.sh` 不會產生它，跑聯機 `genmap` 前要先執行。`MC2_TRACK_UNITS=<秒>` 會定時記下每個單位的位置（`[track]`）。`--stress N` 另外寫出 `gen_stress`：同一塊地形，N 台敵方機甲（最多 120，一個隊伍的上限）朝玩家出生點前進，聯機 `stress` 用它。

若無法取得 LFS 動畫檔，可以用 1 秒的測試畫面代替（遊戲可正常執行，只是過場動畫是測試畫面）：

```bash
MC2_PLACEHOLDER_MOVIES=1 scripts/prepare_game_dir.sh build mc2srcdata game
```

### 3. 執行

```bash
cd game && ./mc2
```

- **第一次執行**時直接以最高畫質預設（`hiprefs.cfg`）開始。原版會先跑一次硬體檢測再自動結束，現在只有加 `-sniffer` 時才會執行。
- 顯示版本：`./mc2 -version`（視窗標題也會顯示）。版本號在 CMake 設定時由 `git describe` 決定，也可用 `-DMC2_VERSION=1.2.3` 指定。
- 直接進入指定任務（跳過選單）：`./mc2 -mission mc2_01`
- 設定檔（`options.cfg`、`orgprefs.cfg`）與存檔放在系統的應用程式資料目錄（`SDL_GetPrefPath`），所以遊戲目錄可以是唯讀的：
  Linux 為 `~/.local/share/MechCommander2/`（或 `$XDG_DATA_HOME/MechCommander2/`），
  macOS 為 `~/Library/Application Support/MechCommander2/`，Windows 為 `%APPDATA%\MechCommander2\`。
  設定環境變數 `MC2_USER_DIR` 可改用其他目錄（測試時用來從空目錄開始）。
- **舊存檔遷移**：舊版放在 `~/.mechcommander2/`（或 `$XDG_CONFIG_HOME/.mechcommander2/`、Windows 的
  `%USERPROFILE%\.mechcommander2\`）。新目錄是空的時候，遊戲會把舊目錄的內容複製過去，並在舊目錄留下
  `MOVED.txt` 說明新位置；舊檔案不會刪除。新目錄已有資料時不會再複製。
  舊版寫在遊戲目錄裡的 `options.cfg` / `orgprefs.cfg` 也會在第一次啟動時複製到新目錄。
- 遊戲需要在遊戲目錄（含 `data/` 的目錄）中執行。從檔案管理員（Finder、檔案總管）直接開啟時，
  遊戲會依序到執行檔旁邊、執行檔的 `../share/mechcommander2/`（Linux 安裝包）、macOS `.app` 的 `Contents/Resources/`、或 `.app` 旁邊尋找 `data/` 並切換過去。
  也可以用 `-datapath <目錄>` 直接指定遊戲目錄。注意其他參數裡的相對路徑（例如 `-mods`）會以該目錄為基準。
- **記錄檔**：每次執行都會在使用者目錄寫 `logs/mc2-<日期>-<時間>-<pid>.log`，內容是標準輸出和標準錯誤的副本，每行附上啟動後的秒數；當掉時另外記下訊號或例外和堆疊（模組＋位移，用同一個建置執行 `addr2line -e mc2 <位移>`）。啟動時刪掉最舊的記錄，只留最新 5 個。`MC2_NO_LOG_FILE=1` 關閉。程式碼：`GameOS/gameos/utils/log_file.cpp`。
- **錯誤回報包**（T1）：選項 → 畫面 → 產生錯誤回報，或 `mc2 -report`（印出路徑就結束，不另寫紀錄檔，免得擠掉舊的），在桌面寫 `mc2-report-<日期>-<時間>.zip`（`MC2_REPORT_DIR` 指定，沒有桌面時放使用者資料夾）：`system.txt`（版本、平台、處理器、記憶體、驅動）、最新 3 個紀錄檔、使用者資料夾的 `*.cfg`、`replays/` 最新 3 個檔（`-record <檔名>` 不帶資料夾時寫在這裡）。程式碼：`GameOS/gameos/utils/report_bundle.cpp`。
- 錯誤訊息會以對話框顯示並等待選擇；以 `-fixedstep`、輸入腳本執行，或設定 `MC2_NO_DIALOGS=1` 時，
  只寫到標準錯誤輸出並自動回答（測試腳本都會設定）。
- 設定 `MC2_NO_MOVIES=1` 時所有過場動畫立即結束。截圖測試與效能基準會設定它，讓結果與動畫檔（Git LFS 的真正影片或長度不同的測試畫面）無關。

## 在 Windows 上建置

> CI（`windows-latest`、MSVC x64）會建置全部程式並執行單元測試；安裝包由玩家實機測試。

SDL3 系列會由 CMake 自動下載並靜態編譯（與 Linux 相同）。zlib、GLEW、FreeType 建議用 vcpkg 安裝
（靜態函式庫 + 動態 CRT，與 CMake 的 Release 設定相同）：

```bat
vcpkg install zlib glew freetype --triplet x64-windows-static-md
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build --config RelWithDebInfo
ctest --test-dir build -C RelWithDebInfo
```

字串資源 `mc2res_64.dll` 會跟主程式一起建置，放在 `mc2.exe` 旁邊或遊戲目錄中即可。
SDL3 GPU 後端在 Windows 上會使用 Vulkan（讀取 SPIR-V）；D3D12 需要 DXIL，目前依決策暫緩。

## 在 macOS 上建置

> CI（`macos-latest`、Apple Silicon）會建置全部程式、執行單元測試並檢查 `.app`；macOS 實機遊玩仍需人工驗證。

最低支援 macOS 13。macOS 只有已淘汰的 OpenGL 4.1，所以預設不建置 OpenGL 後端（`MC2_ENABLE_OPENGL=OFF`），
只使用 SDL3 GPU（Metal）：

```bash
brew install glslang spirv-tools spirv-cross freetype
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMC2_SHADER_REQUIRE=msl
cmake --build build -j"$(sysctl -n hw.ncpu)"
ctest --test-dir build
```

產出 `build/mc2.app`（字串資源 `libmc2res.dylib` 在 `Contents/Resources/`）。`scripts/prepare_game_dir.sh`
會把 `mc2.app` 複製到遊戲目錄，並建立 `./mc2` 指向其中的執行檔，可在終端機執行；
從 Finder 開啟時，遊戲會到 `.app` 旁邊尋找 `data/`。
