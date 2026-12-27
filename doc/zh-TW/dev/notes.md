# 已知限制、決策與待辦

[English](../../en/dev/notes.md) ｜ [開發說明](../DEVELOPMENT.md)

## 已知限制與待辦事項

### 繪圖後端

`GameOS/gameos/render/render_device.h` 定義後端介面，遊戲端程式碼不需要知道用的是哪一個：

| 後端 | 參數 | 說明 |
|---|---|---|
| SDL3 GPU | 預設，或 `-renderer gpu` | Linux 與 Windows 上為 Vulkan，macOS 上為 Metal；讀取建置時編好的 `shaders/compiled/`。只向 SDL 要求實際附上的著色器格式，目前沒有 DXIL，所以 Windows 不會用 D3D12 |
| OpenGL | `-renderer gl`；或 SDL3 GPU 無法啟動時自動改用 | OpenGL 4 Core Profile，執行時編譯 `shaders/`；位於獨立的 `gameos_gl` 函式庫，只有遊戲本體連結它 |

未指定 `-renderer` 時先試 SDL3 GPU，失敗（例如沒有 Vulkan 驅動、缺少 `shaders/compiled/`，或驅動程式無法建立附上的著色器）就重建視窗改用 OpenGL；明確指定時不會自動切換。OpenGL 後端保留一個版本週期作為備援，之後再移除（見下方「決策紀錄」）。

GameOS 是即時模式 API，SDL3 GPU 則要求上傳不能在 render pass 裡做，狀態也要預先烘進 pipeline。所以 `render/gpu/gpu_device.cpp` 先錄下整個畫面：pipeline、貼圖、參數，以及這一幀改過的頂點資料（複製到每幀的上傳環形緩衝區）。畫面結束時一次上傳，重播到離屏目標，再複製到 swapchain。沒有變動的緩衝區會升級成獨立的 GPU 緩衝區。viewport 偏移 0.01 像素，讓點陣化結果和 GL 一致（選單逐像素相同）。

兩個後端共用（`gameos_graphics.cpp`）：

- **合併繪製**：連續、狀態相同的繪製合成一次，繪製順序不變。`-no-batching` 可以關閉。
- **貼圖圖集**：32／64／128 像素的貼圖另外複製到 1024×1024 的頁面。只有在貼圖座標保證落在格子內時才使用，所以畫面完全相同。
- **`gos_RenderShape`**：直接傳入網格、矩陣和光源索引，連續的模型會合併。3D 模型的硬體路徑使用它。

成果：mc2_01 每幀的繪製次數從 242 降到 68，GL 平均幀時間從 26.7 ms 降到 11.5 ms（Mesa）。

**`-gpu-shapes`**（3D 模型在 GPU 上變換和打光）預設關閉：

- 上游版本會在右邊 100 像素處把每個模型再畫一次（「鬼影」建築）。本移植拿掉了這一份，只用 CPU 路徑，和原版相同。
- GPU 路徑已經修好，打光也移到 shader（`shaders/include/lighting.hglsl`），和 CPU 路徑的 golden 圖相差在 0.25% 以內。
- 在 Mesa 軟體繪圖上反而比較慢，要等真實 GPU 實測。

### 效能基準與 CPU 端優化

- `scripts/benchmark.py <遊戲目錄>` 用決定性模式各跑 mc2_01、mc2_07 900 幀，回報實際時間和主執行緒的 CPU 時間。
- `--exe a,b` 可以交錯執行兩個執行檔做 A/B 比較。不同時間跑的結果會差 5–10%。
- 在 Mesa 上，實際時間大多花在軟體點陣化。換成真實 GPU 時，瓶頸是主執行緒的 CPU 時間（每幀約 2.8 ms）。
- 已經做過兩輪優化，沒有剩下的熱點；遊戲邏輯的各個子系統各佔 5–10%。
- 有些 kernel 上 `perf` 不能用。這時用 gdb 取樣，計時用 `std::chrono`：固定步長模式下，遊戲自己的計時器回報的是模擬時間。

### 著色器

`shaders/` 是同一份 GLSL 原始碼，供兩種目標使用：

| 目標 | 編譯時機 | 說明 |
|---|---|---|
| OpenGL | 執行時，由驅動程式編譯 | GameOS 在前面加上 `#version 420` 與變體定義（如 `ALPHA_TEST`） |
| Vulkan / Metal / D3D12 | 建置時，`scripts/build_shaders.py` | glslangValidator 編成 SPIR-V → `spirv-val` 驗證 → spirv-cross 轉 MSL 與 HLSL → 有安裝 `dxc` 時再編成 DXIL |

建置輸出在 `<build>/shaders_out/{spirv,msl,hlsl,dxil}/<程式>.<變體>.<階段>.*`，另有 `shaders.json` 列出每個階段使用的取樣器與 uniform buffer 數量（SDL3 GPU 建立著色器時需要）。`prepare_game_dir.sh` 會把它複製到遊戲目錄的 `shaders/compiled/`。CMake 找不到 `glslangValidator` 或 `spirv-val` 時略過這一步，不影響 OpenGL 版。

撰寫規則（`shaders/include/gos_common.hglsl`）：

- 不要寫 `#version`，也不要宣告零散的 `uniform`。所有由 C++ 以名稱設定的參數（`mvp`、`wvp_`、`vp`、`fog_color`、`Foreground`…）都在共用的 `PerDraw` uniform block 裡，對應 `GameOS/gameos/render/shader_params.h` 的 `gos_render::PerDraw`。新增參數時兩邊一起改，並更新 `build_shaders.py` 的位移表。
- uniform block 用 `GOS_UBO(GL 綁定點, 階段內序號)`，貼圖用 `GOS_SAMPLER(單元)`。在 Vulkan 下它們會依 SDL3 GPU 的規則展開成 `set` / `binding`（頂點階段：貼圖 set 0、uniform set 1；片段階段：貼圖 set 2、uniform set 3）。
- 階段之間的 `in` / `out` 都要寫 `layout(location = N)`，兩個階段的編號要一致。
- `gl_Position` 經過 `gos_clip()`：OpenGL 下不變，其他目標會把深度範圍從 -1..1 轉成 0..1。
- 加上 `-shader-reload` 參數時，修改 `shaders/` 下的檔案會在遊戲中自動重新編譯（開發用，預設關閉）。

### 決策紀錄

| 問題 | 決定 |
|---|---|
| 音效遷移方式 | 直接改用 SDL3_mixer（不經過 SDL2_mixer 過渡期） |
| 著色器來源語言 | 保留 GLSL，改為 Vulkan 風格後編成 SPIR-V / MSL / HLSL（方案 A） |
| SDL3 取得方式 | 先找系統安裝的版本，找不到就自動下載並編譯固定版本（`MC2_SDL3_SOURCE=AUTO\|SYSTEM\|FETCH`） |
| 最低支援平台 | Ubuntu 24.04、Windows 10、macOS 13 |
| OpenGL 備援 | SDL3 GPU 成為預設後，OpenGL 後端保留一個版本週期再移除 |
| Viewer（模型檢視器） | 不再需要，已移除 |
| 階段 7 的停止條件 | mc2_01 每幀 draw call 降到 100 以下 |
| DXIL 輸出 | 暫緩：需要在 CI 下載 Microsoft 的 dxc 預編譯執行檔，待另行決定 |
| 新檔案的授權標頭 | 本移植新增的原始碼、腳本、著色器、CMake 與 CI 檔加上 `SPDX-License-Identifier: GPL-3.0-only`；微軟原始檔不加，維持原有聲明 |
| 網路對戰 | 列入範圍：區網聯機已完成，其餘模式見工作清單 |

### 音效輸出

- 混音器跑在裝置的取樣率（通常是 48 kHz、浮點）。沒有音效裝置時（例如測試）是 22.05 kHz。
- 每條音軌以一半音量混音，最後由 `gosLimiter` 補回來，所以加總後不會硬削波。
- 裝置緩衝區預設 2048 frames，可以用 `SDL_AUDIO_DEVICE_SAMPLE_FRAMES` 覆寫。
- 在 Windows 上的效果還要實機確認。

### 其他尚未完成的項目

- `-gpu-shapes` 要不要改成預設：要等真實 GPU 實測。
- OpenGL 備援在一個發佈週期後移除（見決策紀錄）。DXIL 暫緩。
- 區網聯機已在 Windows 實機測試通過；macOS 遊玩、真實 GPU 的效能和長時間遊玩仍未驗證。遊戲的 CI 只在 Linux＋Mesa 上跑。
- 編譯警告目前是 0（GCC 13），之後也要維持。
- `code/`、`mclib/` 和 `GameOS/include/platform_*.h` 裡的 `HACK`、`FIXME` 註解來自原版或上游，描述的是刻意的行為，不要動。
