# 自動化測試

[English](../../en/dev/testing.md) ｜ [開發說明](../DEVELOPMENT.md)

其他測試頁面：

- [實際執行遊戲的測試](testing-game.md)：冒煙測試、截圖比對、UI 流程。
- [Bot、重播與機器學習](bot.md)：bot 協定、`mc2gym`、重播，以及由 bot 玩的 e2e 測試。
- [區網聯機](multiplayer.md#測試)：聯機情境。
- [命令列參數](cmdline.md)。
- 在執行中的遊戲裡看單一功能：`.claude/skills/verify-mc2/`（寫給 coding agent，也能手動用）。`drive.py flow <流程>` 或 `run <腳本>` 在背景播放，截圖、log 和存檔留在 `build/verify/<名稱>/`。

## 自動化測試

### 單元與工具測試（CTest）

```bash
ctest --test-dir build --output-on-failure -j 4
```

| 測試 | 內容 |
|---|---|
| `unit_platform` | 跨平台字串函式（`S_strcmp` 等）與 Win32 替代實作（`MessageBox` 自動回應） |
| `unit_kv_registry` | Windows 登錄檔模擬（讀寫、格式、邊界情況） |
| `unit_image_tga` | TGA 貼圖解碼：未壓縮與 RLE 壓縮、24/32/16 位元、損壞資料 |
| `unit_pqueue` | 路徑搜尋優先佇列，包含與參考模型比對的隨機測試 |
| `unit_nineslice` | 介面圖片切成九塊：四角大小不變、高解析度圖片、比四角還小的框 |
| `unit_run_options` | 決定性模式參數、PNG 截圖編碼、固定步長時鐘、輸入腳本解析、手把死區、游標速度與按鍵配置 |
| `unit_sound` | 音效 API（SDL3_mixer）：播放一次 / 迴圈 / 暫停 / 停止、音量線性、左右聲道定位、釋放資源；3D 音效的距離衰減、依聽者方向定位、都卜勒、移動聽者；輸出限幅器（小聲不變、大聲不削波並會恢復、多個大聲音效同時播放不削波）；不需要音效卡 |
| `unit_heap` | GameOS 記憶體堆積：`gos_Malloc` / `new` 依目前 heap 記錄、`gos_DestroyMemoryHeap(heap, false)` 釋放剩餘配置、`(heap, true)` 只回報洩漏且區塊仍可用 |
| `unit_render_state` | 由 GameOS 渲染狀態推出的管線描述、32 位元管線鍵（可逆、互不重複）、管線快取 |
| `unit_net` | 區網傳輸層，見[區網聯機的實作](multiplayer.md#區網聯機的實作) |
| `unit_update` | 版本檢查，見[版本檢查](updates-saves.md#版本檢查) |
| `unit_savelayout` | 快速存檔寫入的資料結構大小，見[存檔相容性](updates-saves.md#存檔相容性) |
| `unit_netlayout` | 聯機訊息與封包結構的大小和協定 stamp 相符 |
| `unit_netmessages` | 一台機器收哪些聯機訊息：方向、最小長度，以及重連玩家在世界備妥前要丟掉的 |
| `unit_roomrules` | 聯機房間的規則：主機數值的上下限、整備何時算數、何時能開始 |
| `unit_supportflight` | 支援運輸機何時投放、回收機甲、離開 |
| `unit_prefs` | `options.cfg`：每項設定與名稱清單存取一輪、缺漏或超出範圍時用預設值、最早版本的單一名稱 |
| `unit_foggrid` | 戰爭迷霧格（M4 G9）：感測器圓、`MCMSG_FOG` 的列打包、探索千分比 |
| `unit_versus` | 雙人對戰的佔領規則（M7）：佔領、雙方都在時暫停、倒退、勝利條和勝方、`data/coop/pvp.fit` 的 `[Capture]` |
| `translations` | 每個語言包 `localization/<代碼>/`：`language.ini` 的代碼和資料夾同名；`strings.txt` 每個名稱都存在且有英文原文、沒有重複、printf 佔位符一致，原文是檔名（例如字型 `AgencyFB11.d3f`）的字串只能譯成 ASCII 檔名（`scripts/check_translations.py`） |
| `render_isolation` | 檢查 OpenGL 只出現在 `GameOS/gameos/render/gl/` |
| `shader_validation` | 以 glslangValidator 離線編譯並連結所有著色器變體（與執行時相同的 `#version 420`、`ALPHA_TEST` 定義與 `#include` 展開），不需要 GPU；未安裝 `glslang-tools` 時略過 |
| `shader_spirv` | 所有變體編成 Vulkan SPIR-V 並通過 `spirv-val`、兩個階段的介面能連結、轉出 MSL / HLSL，並檢查 `PerDraw` uniform block 與 C++ 結構的位移一致；`-DMC2_SHADER_REQUIRE=msl,hlsl` 可要求轉換器必須存在（CI 使用） |
| `unit_mods` / `tool_mc2mod` | Mod 系統與製作工具（詳見 [doc/zh-TW/modding.md](../modding.md)） |
| `unit_stuff` | 執行原版 Stuff 函式庫內建、但從未被呼叫的自我測試（數學、容器、`MString`、`NotationFile`、`FileStream`），加上矩陣反矩陣檢查，以及它們用到的 GameOS 檔案函式（`gos_FindFiles`、`gos_GetFile` 等，在暫存資料夾裡跑） |
| `tool_fastfile` / `tool_pak` / `tool_rsp` | 資料工具的打包→解包往返測試 |
| `tool_text_tool` | 在沒有顯示器的環境下烘焙字型 |

測試使用 `tests/framework/mc2test.h` 這個不依賴外部套件的小型框架。新增測試的方式：

```cpp
#include "mc2test.h"

TEST(my_feature_works)
{
    CHECK(1 + 1 == 2);
    CHECK_EQ(answer(), 42);
}
```

再到 `tests/CMakeLists.txt` 用 `mc2_add_unit_test(...)` 註冊即可。

### 一次跑全部端對端測試

```bash
scripts/run_e2e.py game --srcdata mc2srcdata --out e2e      # 全部，平行
scripts/run_e2e.py game --only 'net-*,flows-gl-*'              # shell 樣式
scripts/run_e2e.py game --list --shard 1/3                   # CI 第一組會跑哪些
```

`scripts/run_e2e.py` 會自己找出所有測試：`--renderers`（預設 `gl,gpu`）每個繪圖後端的冒煙測試、截圖比對、UI 流程，以及 `run_net_test.SCENARIOS` 的每個聯機情境。所以新增流程或情境不用改任何清單，本機和 CI 都會跑到（`classic_ammo` 曾經存在卻從沒在 CI 跑過）。各項共用 CPU（`--jobs`，預設全部；一個聯機情境算兩個）。每個聯機情境用自己的 UDP 埠（`MC2_NET_TEST_PORT`），可以同時跑。`net-genmap` 和 `net-stress` 需要產生的地圖：有 `--srcdata` 時在背景佔一顆 CPU 產生，其他項目照常先跑，只有這兩項等它；沒有地圖時這兩項記為略過，整體算失敗。每項留下 `<out>/<項目>.log` 和 `<out>/<項目>/`，失敗時印出記錄檔最後 40 行。每個繪圖後端的流程拆成三項（`flows-gl-1` 到 `flows-gl-3`；`run_flow_tests.py --part I/N`，前後相接的流程留在同一份）。`--shard I/N` 依各項在 CI 上的一般耗時（`TYPICAL`）乘上佔用的 CPU 數分組。

每組測試都透過 `scripts/game_run.py` 啟動遊戲：專用的螢幕（`start_xvfb`）、低設定的全新使用者資料夾（`prepare_user_dir`）、環境變數與沒人用的連接埠（`game_env`、`free_port`），以及跑到結束（`play`）或和測試並行（`running`、`connect_bot`）。記錄檔不能出現的內容也只有一份清單：`scripts/log_checks.py` 的 `log_problems`。新的測試用這兩個，不要自己抄一份。

速度：截圖、流程、聯機腳本都加 `-draw-captures-only`，遊戲每幀照樣跑完繪圖程式，但只有要截圖的幀真的畫出來、送上畫面（Mesa 軟體繪圖時，繪圖約佔一幀的 80%）。有沒有這個選項截圖都逐位元組相同（全部基準圖），`--draw-every-frame` 可關掉。聯機腳本另加 `-frame-pace 3`：主機和客端按幀數執行輸入腳本，幀時間沒有下限的話，忙碌的機器上兩邊會差很多。兩人情境裡，主機等客端準備好（`[net] commander 1 ready`；logistics 和合作模式要等客端整串「準備好／沒準備」走完）就開局，客端在任務開始後跑固定幀數（`MISSION_PLAY_FRAMES`）或等到最後要檢查的事發生就離開，主機收到客端道別就結束；幀數只是上限。腳本的 wait 依序比對 log：第 k 個 wait 由「滿足第 k-1 個的那行」之後第一行含該文字的行滿足，即使那行在腳本走到之前就印出來了（輸入腳本自己印的行不算）。`run_e2e.py` 設 `LP_NUM_THREADS=1`，Mesa 不會在每個遊戲裡為每顆 CPU 開一條繪圖執行緒。4 核機器上全部約 8 分鐘。

翻譯：每次都有一半用語言包跑。gpu 冒煙測試和 gpu 流程用語言包（gl 維持英文，所以每個流程英文、翻譯各跑一次），每個聯機情境的客端用語言包（沒有客端時是主機），順便測混合語言的房間。這些項目輪流使用遊戲目錄裡的語言包，語言變多不會增加項目，腳本裡也不寫任何語言（語言包見 [doc/zh-TW/localization.md](../localization.md)）。這些遊戲另設 `MC2_L10N_MARK=1`：還沒翻譯的文字會變成 `「...」`，同樣不是 ASCII（數字和本身是檔名的文字不變）。遊戲資料一律用 ASCII 命名、以遊戲目錄為基準，每次找遊戲檔都經過 `gos_ModResolvePath`，相對路徑裡有非 ASCII 位元組就記 `[l10n] non-ASCII game file path: ...`。每套測試看到這行、`[pilot] no picture` 或 `[l10n] text overflow: ...` 就失敗（`scripts/log_checks.py`）：這些遊戲裡，翻譯文字放不進它的區域時（有一個字比區域寬，或換行後的行數超過區域放得下的）遊戲會記這一行；英文和還沒翻譯的文字維持原版排版，不檢查。只檢查測試走得到的畫面。所以只要把顯示文字當成檔名，不論有沒有翻譯，程式一跑到測試就會失敗；繁中駕駛員圖片就曾經用中文名稱去找，遊戲因此結束。原始碼裡有、遊戲目錄卻沒有的語言包會記為略過，整體算失敗：

```bash
python3 scripts/build_language_pack.py game --all   # 全部語言包；字型寫在各自的 language.ini
```

### 環境變數

遊戲讀的每個 `MC2_*` 變數都列在 `GameOS/include/gos_env.h`（`GOS_ENV_LIST`，附用途），程式一律用 `gos_Env(GosEnv::名稱)` 讀。ctest `env_vars`（`scripts/check_env_vars.py`）在遊戲程式直接 `getenv("MC2_...")`，或腳本、workflow、文件用了清單沒有的變數時失敗。大多是測試或除錯用；`MC2_GAME_MODE` 會改變房間規則（只給測試用）。

介面圖片：ctest `ui_skin_docs`（`scripts/check_ui_skin.py`）在 `gui/uiskin_elements.h` 的元件和 `doc/<lang>/modding.md` 的表格不一致時失敗。

任務腳本函式：ctest `script_functions`（`scripts/check_script_functions.py`）檢查 `code/ablmc2.cpp` 提供給腳本的每個函式，取用的參數和傳回的結果要和宣告相同；不同時腳本直譯器會讀錯位置。流程 `script_functions` 再於執行中的任務裡全部呼叫一次。

測試腳本用的埠一律低於 32768。更高的埠，Linux 會分配給對外連線；腳本若在遊戲開始監聽前反覆連這種埠，可能連到自己，遊戲就開不起來。

### 持續整合

`.github/workflows/ci.yml` 在每次 push / PR 時執行；只改文件（`*.md`、`doc/`）的 push 會跳過，要強制執行時在 Actions 頁面按「Run workflow」：

1. 以 RelWithDebInfo 與 Debug 建置並執行全部 CTest 測試（Linux，ccache 編譯快取；RelWithDebInfo 先上傳執行檔再跑單元測試，端對端測試可以早點開始）；Windows（MSVC、Ninja、sccache 編譯快取、vcpkg 套件快取）與 macOS（Apple Silicon，在獨立的工作流程「CI macOS」，排不到 macOS runner 不會讓 CI 失敗）建置並執行單元測試；
2. `e2e` 分三組在三台機器上跑：遊戲資料依上游 commit 快取（沒有快取時才用 LFS 下載），建置資料和繁中補丁，再執行 `scripts/run_e2e.py --shard N/3`（冒煙測試、截圖、流程、所有聯機情境），上傳記錄檔；截圖和熱度圖只在測試失敗時上傳（每組 2.8 GB）。

macOS job 另外檢查 `mc2.app` 的內容，並執行 `mc2 -version`，輸出不對或程式當掉時該步驟失敗。

每個 job 都設有 `timeout-minutes`，遊戲卡住時不會一直佔用 CI。

`.github/workflows/release.yml` 建置並測試三個平台的安裝包，見[安裝包與發佈](releases.md#安裝包與發佈)。

---

### 覆蓋率：哪些函式沒有測試跑過

```bash
cmake -S . -B build-cov -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_FLAGS="-fprofile-instr-generate -fcoverage-mapping" -DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate
cmake --build build-cov -j   # then copy its mc2 and libmc2res into a copy of the game directory
LLVM_PROFILE_FILE=$PWD/prof/%p.profraw python3 scripts/run_e2e.py <game copy> --srcdata ../mc2srcdata
llvm-profdata merge -sparse -o all.profdata prof/*.profraw
llvm-cov report build-cov/mc2 -instr-profile all.profdata -show-functions code/warrior.cpp
```

要用 `%p`（每個程序一個檔，總共約 1.5 GB）。用 `%m` 時多個遊戲共用檔案，被強制結束的連線測試會讓計數遺失。

---

### 記憶體與未定義行為檢查

```bash
cmake -S . -B build-asan -DMC2_ENABLE_ASAN=ON -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=undefined -fno-sanitize=vptr -fno-sanitize-recover=undefined" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=undefined"
```

```bash
cmake --build build-asan -j
```

- 執行時加 `ASAN_OPTIONS=detect_leaks=0`。原版有刻意不釋放的靜態記憶體池，所以 `unit_stuff` 的洩漏報告可以忽略。
- 聯機測試要放慢每幀節奏：`run_e2e.py <遊戲> --only 'net-*' --frame-pace 15`（或 `run_net_test.py --frame-pace 15`）。兩個遊戲都照幀數腳本操作，靠「每幀至少幾毫秒」保持同步；預設 3 毫秒時，比較慢的 sanitizer 版會落後幾百幀，點擊落在戰鬥結束之後。`--jobs` 用預設值（每顆 CPU 一個）：sanitizer 遊戲數是 CPU 的兩倍時，15 毫秒也不夠。每個測試看到 log 裡有 sanitizer 報告也會失敗（`scripts/log_checks.py`）。
- Debug 版也會檢查 assert，遇到 PAUSE 會中斷，除非設定了 `MC2_NO_DIALOGS`。`-fno-sanitize-recover` 讓第一個未定義行為就以結束碼 1 結束遊戲，測試會因此失敗。
- 對齊也會檢查：`MCMSG_*` 訊息是 packed，裡面的結構成員（`MC2Player`、`MissionSettings`、`CompressedMech`）要用 `memcpy` 複製。
- 遊戲以結束碼 1 結束但 log 裡沒有報告時，用 `gdb -batch -ex 'catch syscall exit_group' -ex run -ex bt` 執行（在遊戲目錄放一個叫 `mc2` 的包裝腳本，測試腳本就會用它）。
- 關卡、全部流程測試和每個聯機情境都這樣跑過，沒有錯誤（2026-12）。修正清單用 `git log -i --grep='asan\|ubsan'` 查。
- ASan 的配置器需要 sized delete 和 nothrow new 的多載，遊戲已經提供。
- 遊玩中持續增加的洩漏：只看結束時的報告，分不出它和遊戲刻意不釋放的單例。做法是在同一個行程裡把同一段介面操作跑 1 次和 3 次（`detect_leaks=1`），依配置位置比較兩份報告；會隨次數增加的就是真的洩漏。還掛在 `gos_Malloc` 記憶體堆上的區塊算是可達，報告裡看不到，所以也要在每一輪的同一個時間點比較存活的記憶體（`__sanitizer_print_memory_profile`，一般版用 `mallinfo2()`）。重複打任務和重複開聯機房間都這樣檢查過（2026-12），記憶體不再增加；流程 `memory_missions`、`memory_rooms` 會持續檢查（只用 GL 繪圖：SDL 的 Vulkan 後端會先逐漸加大描述子池）。
