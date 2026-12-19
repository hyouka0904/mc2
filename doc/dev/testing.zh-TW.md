# 自動化測試

[English](testing.md) ｜ [開發說明](../DEVELOPMENT.zh-TW.md)

## 自動化測試

### 單元與工具測試（CTest）

```bash
ctest --test-dir build --output-on-failure
```

| 測試 | 內容 |
|---|---|
| `unit_platform` | 跨平台字串函式（`S_strcmp` 等）與 Win32 替代實作（`MessageBox` 自動回應） |
| `unit_kv_registry` | Windows 登錄檔模擬（讀寫、格式、邊界情況） |
| `unit_image_tga` | TGA 貼圖解碼：未壓縮與 RLE 壓縮、24/32/16 位元、損壞資料 |
| `unit_pqueue` | 路徑搜尋優先佇列，包含與參考模型比對的隨機測試 |
| `unit_run_options` | 決定性模式參數、PNG 截圖編碼、固定步長時鐘、輸入腳本解析、手把死區、游標速度與按鍵配置 |
| `unit_sound` | 音效 API（SDL3_mixer）：播放一次 / 迴圈 / 暫停 / 停止、音量線性、左右聲道定位、釋放資源；3D 音效的距離衰減、依聽者方向定位、都卜勒、移動聽者；輸出限幅器（小聲不變、大聲不削波並會恢復、多個大聲音效同時播放不削波）；不需要音效卡 |
| `unit_heap` | GameOS 記憶體堆積：`gos_Malloc` / `new` 依目前 heap 記錄、`gos_DestroyMemoryHeap(heap, false)` 釋放剩餘配置、`(heap, true)` 只回報洩漏且區塊仍可用 |
| `unit_render_state` | 由 GameOS 渲染狀態推出的管線描述、32 位元管線鍵（可逆、互不重複）、管線快取 |
| `unit_net` | 區網傳輸層，見[區網聯機的實作](multiplayer.zh-TW.md#區網聯機的實作) |
| `unit_update` | 版本檢查，見[版本檢查](updates-saves.zh-TW.md#版本檢查) |
| `unit_savelayout` | 快速存檔寫入的資料結構大小，見[存檔相容性](updates-saves.zh-TW.md#存檔相容性) |
| `unit_netlayout` | 聯機訊息與封包結構的大小和協定 stamp 相符 |
| `unit_foggrid` | 戰爭迷霧格（M4 G9）：感測器圓、`MCMSG_FOG` 的列打包、探索千分比 |
| `unit_versus` | 雙人對戰的佔領規則（M7）：佔領、雙方都在時暫停、倒退、勝利條和勝方、`data/coop/pvp.fit` 的 `[Capture]` |
| `translations` | 每個語言包 `localization/<代碼>/`：`language.ini` 的代碼和資料夾同名；`strings.txt` 每個名稱都存在且有英文原文、沒有重複、printf 佔位符一致，原文是檔名（例如字型 `AgencyFB11.d3f`）的字串只能譯成 ASCII 檔名（`scripts/check_translations.py`） |
| `render_isolation` | 檢查 OpenGL 只出現在 `GameOS/gameos/render/gl/` |
| `shader_validation` | 以 glslangValidator 離線編譯並連結所有著色器變體（與執行時相同的 `#version 420`、`ALPHA_TEST` 定義與 `#include` 展開），不需要 GPU；未安裝 `glslang-tools` 時略過 |
| `shader_spirv` | 所有變體編成 Vulkan SPIR-V 並通過 `spirv-val`、兩個階段的介面能連結、轉出 MSL / HLSL，並檢查 `PerDraw` uniform block 與 C++ 結構的位移一致；`-DMC2_SHADER_REQUIRE=msl,hlsl` 可要求轉換器必須存在（CI 使用） |
| `unit_mods` / `tool_mc2mod` | Mod 系統與製作工具（詳見 [doc/modding.zh-TW.md](../modding.zh-TW.md)） |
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
scripts/run_e2e.py game --only 'net-*,flows-gl'              # shell 樣式
scripts/run_e2e.py game --list --shard 1/3                   # CI 第一組會跑哪些
```

`scripts/run_e2e.py` 會自己找出所有測試：`--renderers`（預設 `gl,gpu`）每個繪圖後端的冒煙測試、截圖比對、UI 流程，以及 `run_net_test.SCENARIOS` 的每個聯機情境。所以新增流程或情境不用改任何清單，本機和 CI 都會跑到（`classic_ammo` 曾經存在卻從沒在 CI 跑過）。各項共用 CPU（`--jobs`，預設全部；一個聯機情境算兩個）。每個聯機情境用自己的 UDP 埠（`MC2_NET_TEST_PORT`），可以同時跑。`net-genmap` 和 `net-stress` 需要產生的地圖：有 `--srcdata` 時在背景佔一顆 CPU 產生，其他項目照常先跑，只有這兩項等它；沒有地圖時這兩項記為略過，整體算失敗。每項留下 `<out>/<項目>.log` 和 `<out>/<項目>/`，失敗時印出記錄檔最後 40 行。`--shard I/N` 依各項在 CI 上的一般耗時（`TYPICAL`）分組。

速度：截圖、流程、聯機腳本都加 `-draw-captures-only`，遊戲每幀照樣跑完繪圖程式，但只有要截圖的幀真的畫出來、送上畫面（Mesa 軟體繪圖時，繪圖約佔一幀的 80%）。有沒有這個選項截圖都逐位元組相同（20 張基準圖），`--draw-every-frame` 可關掉。聯機腳本另加 `-frame-pace 3`：主機和客端按幀數執行輸入腳本，幀時間沒有下限的話，忙碌的機器上兩邊會差很多。兩人情境裡，主機等客端準備好（`[net] commander 1 ready`；logistics 和合作模式要等客端整串「準備好／沒準備」走完）就開局，客端在任務開始後跑固定幀數（`MISSION_PLAY_FRAMES`）或等到最後要檢查的事發生就離開，主機收到客端道別就結束；幀數只是上限。腳本的 wait 依序比對 log：第 k 個 wait 由「滿足第 k-1 個的那行」之後第一行含該文字的行滿足，即使那行在腳本走到之前就印出來了（輸入腳本自己印的行不算）。`run_e2e.py` 設 `LP_NUM_THREADS=1`，Mesa 不會在每個遊戲裡為每顆 CPU 開一條繪圖執行緒。4 核機器上全部約 8 分鐘。

翻譯：每次都有一半用語言包跑。gpu 冒煙測試和 gpu 流程用語言包（gl 維持英文，所以每個流程英文、翻譯各跑一次），每個聯機情境的客端用語言包（沒有客端時是主機），順便測混合語言的房間。這些項目輪流使用遊戲目錄裡的語言包，語言變多不會增加項目，腳本裡也不寫任何語言（語言包見 [doc/localization.zh-TW.md](../localization.zh-TW.md)）。這些遊戲另設 `MC2_L10N_MARK=1`：還沒翻譯的文字會變成 `「...」`，同樣不是 ASCII（數字和本身是檔名的文字不變）。遊戲資料一律用 ASCII 命名、以遊戲目錄為基準，每次找遊戲檔都經過 `gos_ModResolvePath`，相對路徑裡有非 ASCII 位元組就記 `[l10n] non-ASCII game file path: ...`。每套測試看到這行、`[pilot] no picture` 或 `[l10n] text overflow: ...` 就失敗（`scripts/log_checks.py`）：這些遊戲裡，翻譯文字放不進它的區域時（有一個字比區域寬，或換行後的行數超過區域放得下的）遊戲會記這一行；英文和還沒翻譯的文字維持原版排版，不檢查。只檢查測試走得到的畫面。所以只要把顯示文字當成檔名，不論有沒有翻譯，程式一跑到測試就會失敗；繁中駕駛員圖片就曾經用中文名稱去找，遊戲因此結束。原始碼裡有、遊戲目錄卻沒有的語言包會記為略過，整體算失敗：

```bash
python3 scripts/build_language_pack.py game --all   # 全部語言包；字型寫在各自的 language.ini
```

### 端到端冒煙測試（實際執行遊戲）

在 Xvfb 虛擬顯示器與 Mesa 軟體 OpenGL 下實際遊玩一個任務，不需要 GPU：

```bash
sudo apt-get install xvfb x11-utils imagemagick libgl1-mesa-dri
```

```bash
scripts/smoke_test.sh game mc2_01 60
```

最後一個參數是任務要實際跑幾秒，從任務第一幀開始算（`MC2_PROFILE_SIM=1` 讓遊戲每秒印一行 `[sim]`）；載入最多等 `MC2_SMOKE_LOAD_SECONDS` 秒（預設 90）。`run_e2e.py` 跑 10 秒（`--smoke-seconds`）。
測試使用全新的使用者資料目錄（`MC2_USER_DIR`），所以也檢查第一次啟動：遊戲必須直接進入任務，並把 `options.cfg` 寫到使用者目錄。
若遊戲提前結束（當機）、沒跑滿要求的秒數、跳出訊息框、出現 OpenGL 錯誤、不回應 SIGTERM、沒有寫出設定檔，或畫面全黑，測試就會失敗。
結果截圖會存為 `game/smoke.png`。額外的遊戲參數放在環境變數 `MC2_SMOKE_ARGS`，例如以 SDL3 GPU 後端執行：

```bash
MC2_SMOKE_ARGS="-renderer gpu" scripts/smoke_test.sh game mc2_01 60
```

SDL3 GPU 後端在沒有 GPU 的環境使用 Mesa 的軟體 Vulkan（lavapipe）：`sudo apt-get install mesa-vulkan-drivers vulkan-validationlayers`。

### 環境變數

遊戲讀的每個 `MC2_*` 變數都列在 `GameOS/include/gos_env.h`（`GOS_ENV_LIST`，附用途），程式一律用 `gos_Env(GosEnv::名稱)` 讀。ctest `env_vars`（`scripts/check_env_vars.py`）在遊戲程式直接 `getenv("MC2_...")`，或腳本、workflow、文件用了清單沒有的變數時失敗。大多是測試或除錯用；`MC2_GAME_MODE` 會改變房間規則（只給測試用）。

### 截圖比對測試（決定性模式）

除了比對整張圖，`scripts/run_screenshot_tests.py` 的 `PIXEL_CHECKS` 逐點檢查專案自己畫的顏色（ARGB，經過無貼圖的 `gos_vertex`）：紅藍對調時即使用 `--update` 也會失敗。

遊戲支援幾個 GameOS 層的命令列參數，讓每次執行都產生逐像素相同的畫面：

| 參數 | 作用 |
|---|---|
| `-fixedstep <ms>` | 決定性模式：每一步邏輯時鐘固定前進 `<ms>` 毫秒（不加時遊戲邏輯以實際時間每 1/60 秒一步），`frameRate` 固定為 `1000/<ms>`，主迴圈不再 sleep |
| `-headless` | 不開視窗、不播音（M8 A1）：沒有顯示器時用 SDL 的 offscreen 影像驅動（EGL），否則開隱藏視窗；dummy 音效驅動；OpenGL；隱含 `-draw-captures-only`、`-windowed`、`-noupdatecheck`。截圖照常可用。`mc2gym` 用它啟動遊戲 |
| `-bot-port <port>` | Bot 接口（M8 A3，`proto/mc2api.proto`）：TCP 127.0.0.1:`<port>` 一個客戶端；遊戲邏輯從第一步就等 Step 請求。客戶端：Python 套件 `python/mc2gym`（`scripts/mc2bot.py` 是給測試腳本用的轉接）。`scripts/run_bot_test.py`（e2e 的 `bot`）把 mc2_01 用兩種切法各跑 1500 步（其中一輪每 5 步觀察一次），單位軌跡必須相同，並檢查觀察資料的內容 |
| `-logic-steps <n>` | 搭配 `-fixedstep`：每畫一幀先跑 `<n>` 步遊戲邏輯（1–8），模擬慢的電腦在實際時間下補跑。幀數（腳本、截圖、`-exit-after`）以邏輯步計。`scripts/run_logic_steps_test.py`（e2e 的 `logic-steps`）用 1、2、3 步各跑一次 `mission_commands` 流程，單位軌跡必須完全相同：畫面畫幾次不能改變模擬 |
| `-seed <n>` | 固定亂數種子，取代所有以時間為種子的地方（`gos_srand`、`srand(time)`、ABL `seedRandom(-1)`） |
| `-capture-frames a,b,c` | 在指定幀（從 1 起算）讀回 back buffer 存成 PNG |
| `-capture-dir <dir>` | 截圖輸出目錄 |
| `-exit-after <n>` | 第 `<n>` 幀後結束（預設為最後一個截圖幀） |
| `-input-script <file>` | 依腳本重播滑鼠／鍵盤事件，期間忽略真實輸入（格式見 `GameOS/gameos/utils/input_script.h`）。`wait <文字>` 讓腳本停住，直到遊戲印出含這段文字的一行；`button <id>` 停住直到該 GUI id 的按鈕出現而且可以按，再點它的中央；`button? <id>` 一樣，但按鈕 60 幀都沒出現就放棄（log `[input] no button <id>: skipped`，略過這次點擊），用在可能沒有的按鈕（噸位裝不下的第 4 台機甲）；`quit` 結束這次執行（接在 `wait` 後面，跑完該做的就結束）；`buttons` 印出畫面上按鈕的 id。停住幾幀，後面的事件和 `-exit-after` 就往後順延幾幀（截圖幀號不變）。腳本的每次點擊都會在 log 記下點到的按鈕：`[input] click 0 at x,y on button <id>`（畫面上有別的按鈕同 id 時加 `(id shared)`），可以用來把測試腳本裡的座標換成按鈕 id。測試腳本點按鈕一律用 id，只有清單列、地形和 id 重複的按鈕還用座標。 |
| `-perf-csv <file>` | 每幀寫一行統計：幀號、實際耗時（毫秒）、draw call 數、管線狀態切換次數、出現過的不同管線數、主執行緒 CPU 時間（毫秒） |
| `-datapath <dir>` | 指定遊戲目錄（含 `data/` 的目錄） |
| `-version` | 顯示版本後結束 |
| `-genmap <種子> <關卡> <assault|defense> <資料夾>` | 把生成地圖 `gen1_...`（M4，`code/gen/mapgen.*`）和 512 像素俯視預覽 `<名稱>.preview.tga` 寫到 `<資料夾>`，印出摘要後結束。遊戲第一次讀這張地圖的任何檔案時也會自己生成（使用者資料夾 `generated/`） |
| （e2e `gen-bot-escort`、`gen-bot-salvage`、`gen-bot-recon`） | 生成地圖上的 M5 任務（護送用雙人）。bot 走在友軍車隊前面、打靠近車隊的敵人；只有旗標的主目標就去最近的未完成可選目標標記（殘骸、調查點），沒有了就掃 4×4 格（偵查）。主機 log 除了成功那行，還要有該任務的旗標（`[coop] flag convoy_done`、`salvage_done`、`scout_done`） |
| （e2e `rogue-assault`、`rogue-defense`） | M6 闖關（`run_coop_bot_test.py --rogue assault|defense --levels N [--start-level L]`）：每關一局，`MC2_GAME_MODE=rogue_*`、`MC2_RUN_SEED`、`MC2_RUN_PICK=0`，主機的使用者資料夾帶到下一關，房間地圖由 run 決定。主機 log 要有每關過關、每位玩家帶進下一關的錢（`[run] <名稱> brings <n> C-Bills`）；從存好的第 3 關開始時要有選到的詛咒和套用倍率（`[run] curses on`）；每關要算出每位玩家的協同（`[run] synergy of commander 0:`），每位玩家都設 `MC2_RUN_MOD=1`，要有解鎖（第一關）、安裝和主機把改裝給單位（`[run] mod <id> on <型號> of <玩家>`）；雙人狀態比對要連續兩次都不同才算錯；客端要收到主機的 run。`--seed <hex>` 指定 run 種子，`--summary <檔案>` 每關加一行 JSON（種子、結果、C-Bills、牆鐘秒數、地圖）。`scripts/rogue_sim.py <遊戲> --mode assault|defense --runs N --out 目錄` 用它跑 N 個種子各 10 關，寫出 `levels.jsonl`、`summary.txt`（每關勝率、耗時、C-Bills；每輪過了幾關）和每輪 bot 輸出 `<種子>.txt`：平衡參考（doc/roadmap/m6.md R9），不是 CI 測試 |
| （e2e `selfplay`） | M8 A7（`scripts/run_selfplay_test.py [--mission mc2_01] [--seconds 300]`）：`mc2gym.Mc2Env` 用 `-headless`、不設 `DISPLAY` 開 mc2_01，`mc2gym.selfplay.play_match` 讓隊伍 0 和隊伍 1 各由一個 `ScriptedPolicy` 控制（各自只看得到自己那邊）。必須有交戰、log 乾淨，同一個種子再打一場，每一步的狀態雜湊和最後的數字都要相同 |
| （e2e `versus-bot`） | M7 雙人對戰（`scripts/run_versus_bot_test.py [--mode capture|annihilate|both]`）：對戰房間（`MC2_GAME_MODE=versus`）打 `gen1_v00000001_03` 和 `gen1_w00000001_03`，主機四台 Catapult，客端一台停在陣地不動。佔領：主機 bot 依 `[versus] point ... at` 的據點逐一佔領，勝利條要讀滿（`[versus] result: winner 0`）；殲滅：主機 bot 打自己的目標（摧毀對方指揮中心）。兩台機器的地圖 GUID、據點被哪一方佔領的順序、勝利條讀滿時的數字都要一致；每分鐘的狀態比對在兩人不同隊時不比目標和迷霧 |
| （e2e `gen-bot`、`gen-bot-defense`） | `run_coop_bot_test.py --map gen1_...`：腳本玩家打完生成的攻堅地圖（單人和雙人）和防守地圖；必要目標從觀察資料取（api 5 的目標帶 `targets`，即條件指到的單位和建築的監看編號），攻堅地圖最後一個必須是撤離，每台機器記錄的 `[gen] made ... guid` 必須相同。生成地圖有戰爭迷霧（M4 G9）：每台機器的 `[fog] mission end: explored` 要大於 0、主客端相差不超過 1.5%，每 30 秒的探索比例也要一致（api 6 的觀察資料有 `explored`，千分比）。`--capture 9000,16000` 存下每台機器那幾幀（lockstep 一次跑多步時跨過的幀也會拍） |
| `-mods <dir>` / `-modpack <file>` | 啟用 Mod / Modpack（見 [doc/modding.zh-TW.md](../modding.zh-TW.md)） |
| `-windowed` | 忽略遊戲的全螢幕設定，一律以視窗執行（全螢幕行為取決於視窗管理員，會讓截圖因環境而異） |
| `-shader-reload` | 開發用：著色器原始碼變更時在遊戲中重新編譯（每半秒檢查一次，預設關閉） |
| `-renderer gl\|gpu` | 繪圖後端：`gpu`＝SDL3 GPU（預設，Linux 上為 Vulkan），`gl`＝OpenGL。截圖比對腳本一律明確指定。環境變數 `MC2_GPU_DEBUG=1` 開啟 Vulkan 驗證層，`SDL_GPU_DRIVER` 可指定驅動 |
| `-no-batching` | 關閉繪製合併，每個 `gos_Draw*` 呼叫各畫一次（比較效能或排查問題用） |
| `-gpu-shapes` | 3D 模型的實心部分改用 `gos_RenderShape` 在 GPU 上轉換與打光（光照與 CPU 路徑一致）；在軟體繪圖上較慢，預設關閉 |

測試在 800×600 的 Xvfb 畫面上以 `-windowed` 執行，每一局都用自己的全新使用者目錄，預先放入低畫質預設（`minprefs.cfg`，基準圖以此產生），所以各局可以同時跑（`--jobs`，預設用全部 CPU；`run_e2e.py` 給每個截圖項目兩個），也不會看到別局留下的東西。`tests/golden/manifest.txt` 列出 20 張基準圖：4 個任務各 3 幀、主選單、戰役選擇、Solo Mission 畫面、
暫停中的任務、載入範例 Mod / Modpack 的主選單，以及 coop 房間的教學詢問和第一張提示卡。每列開頭可以寫 `名稱=值` 設定該次執行的環境變數；教學那兩列會開房，並用 `MC2_TEST_LAN_ADDRESS` 固定位址那一行。執行與比對：

```bash
sudo apt-get install python3-pil python3-numpy
```

```bash
scripts/run_screenshot_tests.py game shots
```

任一通道差異大於 8/255 的像素算「不同」，不同像素達 0.5% 即失敗，並在 `shots/diff/` 輸出熱度圖。
基準圖由 OpenGL 後端產生；SDL3 GPU 後端用同一組基準圖比對（`--renderer gpu`，加 `--gpu-validation` 時開啟 Vulkan 驗證層，記錄中出現任何驗證訊息即失敗）。
在 lavapipe 上量得兩個後端的差異：選單與介面畫面 0%，任務畫面最多 0.25%（3D 模型邊緣的光柵化差異），因此門檻維持 0.5% 不變。
畫面刻意變更（例如修改 shader）後，用 `--update` 重新產生基準圖並一起提交。
單獨比較兩張圖或兩個資料夾可用 `scripts/compare_screenshots.py`。

每個語言包另有一組文字最多的畫面：主選單、選擇戰役、駕駛員評估、選擇任務、任務簡報、機甲庫、駕駛員、單人任務、任務中的 HUD、暫停選單、教學卡。項目在 `tests/golden/l10n/manifest.txt`（裡面不寫語言），基準圖在 `tests/golden/l10n/<代碼>/`；`--language <代碼>` 用 `MC2_LANGUAGE` 跑這些項目（不加標記，和玩家看到的一樣），`run_e2e.py` 為遊戲目錄裡每個語言包加一個 `shots-<代碼>`。新語言包用 `--language <代碼> --update` 產生基準圖。基準圖和建語言包時用的字型有關（`language.ini` 的 `[build] font`；CI 安裝 `fonts-noto-cjk`）。

### UI 流程測試（走過遊戲的每個畫面）

```bash
scripts/run_flow_tests.py game --renderer gl          # 全部流程
scripts/run_flow_tests.py game --only pause_menu      # 只跑指定的流程
```

用腳本操作滑鼠和鍵盤，實際玩過每個畫面。每個流程都有逾時（預設 300 秒），超過就判定為卡死。記錄檔中不能出現 STOP、FATAL、ASSERT、MSGBOX、Segmentation，也不能有翻譯文字被當成檔名（`scripts/log_checks.py`）。

翻譯檢查：`run_e2e.py` 有一半的遊戲用翻譯版跑。gpu 的煙霧測試和流程用語言包（gl 維持英文，所以每個流程英文、翻譯各跑一次），每個聯機情境的 client 用語言包（沒有 client 的情境改由 host），順便測試不同語言混合的房間。這些項目輪流使用遊戲目錄裡的語言包，語言變多不會多出測試項目；腳本裡沒有寫死任何語言（語言包見 [doc/localization.zh-TW.md](../localization.zh-TW.md)）。這些遊戲同時設 `MC2_L10N_MARK=1`，讓還沒翻譯的文字也顯示成「...」，一樣不是 ASCII（數字和本身是檔名的字串不加）。遊戲資料一律用 ASCII 命名，路徑相對於遊戲目錄。所有讀檔都會經過 `gos_ModResolvePath`，相對路徑裡只要有非 ASCII 字元，就記錄 `[l10n] non-ASCII game file path: ...`。各套測試只要看到這行或 `[pilot] no picture` 就判定失敗。因此不論文字有沒有翻譯，只要被拿去當檔名，相關程式一執行就會測出來（以前繁中版就是用中文名字找駕駛員頭像，結果遊戲直接關閉）。原始碼裡有、遊戲目錄裡沒有的語言包（`scripts/build_language_pack.py --all`），`run_e2e.py` 會回報被跳過並判定失敗。流程可以依語言加環境變數和預期的記錄行（`by_language`）；`MC2_TEST_SHOW_TEXT=<片段>[|<片段>...]` 讓遊戲把每個片段第一個畫出的相符文字寫進記錄（`[text] shown: ...`；`=<文字>` 表示整段相同），Mod 文字的流程就是這樣確認各語言按鈕上的字；`MC2_TEST_MOD_FILES=1` 在每個 Mod 檔第一次被開啟時記錄 `[mods] file: <路徑> from <Mod>`（入門範本的流程用它確認每個例子都有被用到）。使用者目錄的路徑刻意包含大寫字母與空格，和預設的 `~/.local/share/MechCommander2` 一樣。每 300 幀和最後一幀各截一張圖（`--capture-every N` 可改間隔），和記錄檔一起留在 `<out>/<流程>/`，方便查出流程在哪裡出錯。

| 流程 | 操作與檢查 |
|---|---|
| `options` | 主選單 → Options，切換四個分頁後按 Accept；解析度不能被改掉 |
| `encyclopedia` | 百科的六個分類 → Close |
| `exit` | Exit → Yes，遊戲要在時限前自行結束 |
| `campaign` | 新戰役 → 第一關（用除錯鍵 Ctrl+Alt+Shift+W 直接過關）→ 結算 → 選關 → 簡報 → 機甲庫 → 駕駛員 → 出擊第二關；要留下戰役存檔 |
| `load_game` | Load Game 要列出 `campaign` 留下的存檔，讀檔後進入後勤畫面 |
| `solo_mission` | Solo Mission 要列出已完成的任務，選取後進入簡報、機甲庫、駕駛員畫面 |
| `salvage` | 讀 `campaign` 留下的存檔，打贏第二關（第一個有戰利品的任務）：戰利品畫面（拿一台機甲）、任務報告、駕駛員升級、駕駛員檢視；必須寫出 `After_Mission_mc2_02.fit` |
| `match_stats` | mc2_01：按住 Tab 出現局內數據面板、放開消失（F12）；按 Q 切換控制面板分頁 |
| `debug_keys_off` | mc2_01：不設 `MC2_DEBUG_KEYS`（玩家的情況）按任務中存檔、讀檔、直接獲勝的除錯鍵，都不能有反應 |
| `quick_save` | 用快捷鍵：沒有存檔時先 Quick Load（滑鼠不能被鎖住），再 Quick Save、Quick Load；記錄檔要有 `Saved game` / `Loaded game` |
| `mech_designs` | 主選單 → 機甲設計：改裝 Atlas、存成「test」、返回；使用者資料夾裡要有 `designs/test.var` |
| `mech_swap` | 主選單 → 機甲設計 → Atlas：把 ER 雷射拖到 LRM 上，兩者要互換位置（log 有 `mech lab: swapped`） |
| `pause_menu` | 先框選單位，再用暫停選單 Quick Save、Quick Load、Options → Accept、Exit → Yes |
| `old_campaign_save` | 用 `tests/saves` 裡每個版本的戰役存檔「讀取遊戲」；log 必須顯示格式、3 台機甲、80000 C-Bills，且沒有任何東西被略過 |
| `old_quick_save` | Quick Load 0.1.0 的快速存檔；必須印出 `Loaded game` |
| `foreign_quick_save` | Quick Load 一份帶別的版本標記的快速存檔；必須顯示訊息拒絕、沒有 `Loaded game`、任務繼續 |
| `update_notice` | 本機伺服器（`MC2_UPDATE_URL`）上有較新的版本（9.9.9）：主選單顯示通知，點下去開啟更新對話框，「稍後」關閉（log `[update] dialog 1 ...`） |
| `update_install` | 同樣的通知，但在 tar.gz 安裝結構（`usr/bin/mc2`、`usr/share/mechcommander2`）：下載，用 `SHA256SUMS.txt` 檢查套件，安裝取代檔案（舊檔留成 `.mc2old`），然後會重新啟動遊戲（`MC2_TEST_NO_RELAUNCH`） |
| `update_bad_package` | 套件和 `SHA256SUMS.txt` 對不上：顯示失敗對話框，不安裝，檔案保持原樣 |
| `mp_mode` | 自己開房間，打開房間的遊戲模式選單選合作（F13）：房間載入第一張合作地圖，LOAD MAP 只列出合作地圖（只有一個分組） |
| `mp_player_prefs` | 自己開房間並打開玩家設定：改名字（最後用數字鍵盤打數字：Num Lock 關時不出字，打開後出數字）、選底色與條紋色和徽章、Accept；`options.cfg` 要存著新的名字、顏色和徽章 |
| `mp_player_prefs_ime` | 玩家名稱用按鍵加輸入法輸入（腳本的 `text`）：中文會加進去，放不下的整段組字被拒絕，`options.cfg` 存 UTF-8 名稱 |
| `mission_commands` | mc2_01：框選、移動、跑步、三個指令頁、守衛、點小地圖、方向鍵捲動、停止；被追蹤的單位必須移動（`MC2_TRACK_UNITS`） |
| `rain_mission` | 開啟非武器特效的 mc2_10（`"prefs"` 改掉複製來的 `minprefs.cfg` 其中一行）：下雨（log `[weather] active: rain level 3.0`），再 Quick Save、Quick Load |
| `hotkeys` | mc2_01 選取部隊後：F1 快捷鍵表、Tab、羅盤、任務目標、鏡頭鍵、縮放、守衛、關機與開機、跑步、跳躍、資訊、導航點、編隊、原地待命、強制開火、射程攻擊、原地開火、瞄準射擊、彈射游標；被追蹤的單位必須收到守衛、關機、開機和攻擊地點命令。所有流程遇到 `input script: unknown key` 都會失敗，按鍵名稱打錯不會默默通過 |
| `group_speed` | mc2_01：全隊一起跑到同一點；跑得比較快的 Werewolf 速度上限設成 Bushwacker 的速度（`[track]` 的 `cap`），和它們一樣快 |
| `group_speed_alone` | 同樣的跑步命令只選 Werewolf：沒有上限，比 `group_speed` 裡跑得快 |
| `gamepad` | 只用手把（輸入腳本 `pad`、`padaxis`）：從主選單進入戰役第一關、選取部隊（RB）、移動、護衛（十字鍵上）、強制開火（十字鍵左）、捲動與縮放、暫停再繼續（Back）、開選單（Start）並中止任務；被追蹤的單位要移動並收到護衛和攻擊地點命令 |
| `gamepad_options` | 選項 > 快捷鍵：關掉手把、游標速度調高一級，Accept；`options.cfg` 要存著 `UseGamepad = FALSE`、`GamepadCursorSpeed = 150` |
| `support_repair` | mc2_01：用除錯鍵 Alt+6 打傷游標下的一台己方機甲，支援面板叫維修車飛進場（log `[support] vehicle 182 called`／`arrived`），選取維修車後對那台機甲下修理命令（`[track]` 出現 `TACTICAL_ORDER_REFIT`） |
| `support_recovery` | mc2_01：用 Alt+0 讓一台己方機甲失去行動能力，回收小隊的 Karnov 把它吊回來，由新駕駛員接手（log `[support] vehicle 147 called`、`[support] mech recovered`） |
| `airstrike` | mc2_01 的支援面板：對部隊還看不到的地方叫空襲和感應探測（空襲改成較小、會散開的那種）；log `[artillery] ... called` 和 `[artillery] strike hit` |
| `memory_missions`、`memory_rooms` | 連打 5 場戰役任務／連開 6 次聯機房間，每次回主選單（`MC2_MEM_REPORT` 在那裡印出 C 配置器的存活量）；前幾輪之後，每輪增加不能超過 64 KB。只用 GL 繪圖：SDL 的 Vulkan 後端會先逐漸加大描述子池 |

`load_game` 和 `solo_mission` 會用到 `campaign` 留下的存檔，所以要和它一起跑，或排在它之後。

這些流程曾經抓到的問題（都已修正）：

- 顯示卡名稱很長時，選項畫面的文字換行陷入無窮迴圈。
- 在選項畫面按 Accept，解析度就被改掉：SDL3 回報的色深是 24，設定檔存的是 32，比對不到時清單選了第一項。
- 使用者目錄的路徑被整個轉成小寫，在 Linux 上存檔全部失敗。
- 讀檔失敗時，滑鼠沒有恢復。
- 暫停選單的按鈕點了沒反應：判斷「是不是剛拖曳完」用的是上一次點擊的狀態，而且這個狀態沒有初始化。框選單位之後，第一下點擊一定會被吞掉。
- 用 `-mission` 直接開始任務時，在暫停選單的 Options 按 Accept 會當掉。

### 持續整合

`.github/workflows/ci.yml` 在每次 push / PR 時執行；只改文件（`*.md`、`doc/`）的 push 會跳過，要強制執行時在 Actions 頁面按「Run workflow」：

1. 以 RelWithDebInfo 與 Debug 建置並執行全部 CTest 測試（Linux，ccache 編譯快取；RelWithDebInfo 先上傳執行檔再跑單元測試，端對端測試可以早點開始）；Windows（MSVC、Ninja、sccache 編譯快取、vcpkg 套件快取）與 macOS（Apple Silicon，在獨立的工作流程「CI macOS」，排不到 macOS runner 不會讓 CI 失敗）建置並執行單元測試；
2. `e2e` 分三組在三台機器上跑：遊戲資料依上游 commit 快取（沒有快取時才用 LFS 下載），建置資料和繁中補丁，再執行 `scripts/run_e2e.py --shard N/3`（冒煙測試、截圖、流程、所有聯機情境），上傳截圖、熱度圖和記錄檔。

macOS job 另外檢查 `mc2.app` 的內容，並執行 `mc2 -version`，輸出不對或程式當掉時該步驟失敗。

每個 job 都設有 `timeout-minutes`，遊戲卡住時不會一直佔用 CI。

`.github/workflows/release.yml` 建置並測試三個平台的安裝包，見[安裝包與發佈](releases.zh-TW.md#安裝包與發佈)。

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
