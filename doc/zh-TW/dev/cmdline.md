# 命令列參數

[English](../../en/dev/cmdline.md) ｜ [開發說明](../DEVELOPMENT.md)

遊戲程式（`mc2`）給開發和測試用的參數，大多是為了讓每次執行逐像素相同。`MC2_*` 環境變數則全部列在 `GameOS/include/gos_env.h`（見[自動化測試](testing.md#環境變數)）。

| 參數 | 作用 |
|---|---|
| `-fixedstep <ms>` | 決定性模式：每一步邏輯時鐘固定前進 `<ms>` 毫秒（不加時遊戲邏輯以實際時間每 1/60 秒一步），`frameRate` 固定為 `1000/<ms>`，主迴圈不再 sleep |
| `-headless` | 不開視窗、不播音（M8 A1）：沒有顯示器時用 SDL 的 offscreen 影像驅動（EGL），否則開隱藏視窗；dummy 音效驅動；OpenGL；隱含 `-draw-captures-only`、`-windowed`、`-noupdatecheck`。截圖照常可用。`mc2gym` 用它啟動遊戲 |
| `-bot-port <port>` | Bot 接口（M8 A3，`proto/mc2api.proto`）：TCP 127.0.0.1:`<port>` 一個客戶端；遊戲邏輯從第一步就等 Step 請求。客戶端：Python 套件 `python/mc2gym`（`scripts/mc2bot.py` 是給測試腳本用的轉接）。`scripts/run_bot_test.py`（e2e 的 `bot`）把 mc2_01 用兩種切法各跑 1500 步（其中一輪每 5 步觀察一次），單位軌跡必須相同，並檢查觀察資料的內容 |
| `-record <file>`、`-replay <file>`、`-replay-check` | 重播（M8 A2，`code/replay.*`）：`-mission <名稱> -record <檔>` 記下玩家（或 bot）的指令、排隊的航點、暫停切換，以及每 60 步一次的狀態雜湊；`-replay <檔>` 照記錄重玩一次任務（點擊不會傳到單位）；`-replay-check` 在錄製結尾離開，雜湊全部相符時結束碼 0，否則 3。bot 每次 StepDone 也帶同一個雜湊（`state_hash`，api 4）。`scripts/run_replay_test.py`（e2e `replay`）錄 bot 局、點滑鼠的局和即時模式的局再重播，竄改過的檔案必須報出從哪一步開始分歧 |
| `-logic-steps <n>` | 搭配 `-fixedstep`：每畫一幀先跑 `<n>` 步遊戲邏輯（1–8），模擬慢的電腦在實際時間下補跑。幀數（腳本、截圖、`-exit-after`）以邏輯步計。`scripts/run_logic_steps_test.py`（e2e 的 `logic-steps`）用 1、2、3 步各跑一次 `mission_commands` 流程，單位軌跡必須完全相同：畫面畫幾次不能改變模擬 |
| `-seed <n>` | 固定亂數種子，取代所有以時間為種子的地方（`gos_srand`、`srand(time)`、ABL `seedRandom(-1)`） |
| `-capture-frames a,b,c` | 在指定幀（從 1 起算）讀回 back buffer 存成 PNG |
| `-capture-dir <dir>` | 截圖輸出目錄 |
| `-exit-after <n>` | 第 `<n>` 幀後結束（預設為最後一個截圖幀） |
| `-input-script <file>` | 依腳本重播滑鼠／鍵盤事件，期間忽略真實輸入（格式見 `GameOS/gameos/utils/input_script.h`）。`wait <文字>` 讓腳本停住，直到遊戲印出含這段文字的一行；`button <id>` 停住直到該 GUI id 的按鈕出現而且可以按，再點它的中央；`button? <id>` 一樣，但按鈕 60 幀都沒出現就放棄（log `[input] no button <id>: skipped`，略過這次點擊），用在可能沒有的按鈕（噸位裝不下的第 4 台機甲）；`point unit <編號>`（`MC2_TRACK_UNITS` 的 `[track]` 行裡的編號）和 `point enemy` 停住直到那個單位或任一敵人出現在畫面上，把游標移到它身上，不點擊；`quit` 結束這次執行（接在 `wait` 後面，跑完該做的就結束）；`buttons` 印出畫面上按鈕的 id。`wheel <格數>` 轉動滑鼠滾輪。停住幾幀，後面的事件和 `-exit-after` 就往後順延幾幀（截圖幀號不變）。腳本的每次點擊都會在 log 記下點到的按鈕：`[input] click 0 at x,y on button <id>`（畫面上有別的按鈕同 id 時加 `(id shared)`），可以用來把測試腳本裡的座標換成按鈕 id。測試腳本點按鈕一律用 id，只有清單列、地形和 id 重複的按鈕還用座標。 |
| `-perf-csv <file>` | 每幀寫一行統計：幀號、實際耗時（毫秒）、draw call 數、管線狀態切換次數、出現過的不同管線數、主執行緒 CPU 時間（毫秒） |
| `-datapath <dir>` | 指定遊戲目錄（含 `data/` 的目錄） |
| `-version` | 顯示版本後結束 |
| `-genmap <種子> <關卡 1–99> <assault|defense|escort|salvage|recon|capture|annihilate> <資料夾>` | 把生成地圖 `gen1_...`（M4，`code/gen/mapgen.*`，見[新聯機模式](modes.md#生成地圖)）和 512 像素俯視預覽 `<名稱>.preview.tga` 寫到 `<資料夾>`，印出摘要後結束。遊戲第一次讀這張地圖的任何檔案時也會自己生成（使用者資料夾 `generated/`） |
| `-report` | 產生錯誤回報 zip（紀錄檔、設定、重播、系統資訊；`MC2_REPORT_DIR` 取代桌面），印出 `Bug report: <路徑>` 就結束（流程 `bug_report`） |
| `-mods <dir>` / `-modpack <file>` | 啟用 Mod / Modpack（見 [doc/zh-TW/modding.md](../modding.md)） |
| `-windowed` | 忽略遊戲的全螢幕設定，一律以視窗執行（全螢幕行為取決於視窗管理員，會讓截圖因環境而異） |
| `-shader-reload` | 開發用：著色器原始碼變更時在遊戲中重新編譯（每半秒檢查一次，預設關閉） |
| `-renderer gl\|gpu` | 繪圖後端：`gpu`＝SDL3 GPU（預設，Linux 上為 Vulkan），`gl`＝OpenGL。截圖比對腳本一律明確指定。環境變數 `MC2_GPU_DEBUG=1` 開啟 Vulkan 驗證層，`SDL_GPU_DRIVER` 可指定驅動 |
| `-no-batching` | 關閉繪製合併，每個 `gos_Draw*` 呼叫各畫一次（比較效能或排查問題用） |
| `-frame-pace <ms>` | 測試用：搭配 `-fixedstep`，每幀至少佔這麼多毫秒的實際時間，機器忙時兩局照幀數寫腳本的遊戲（聯機測試）才不會錯開 |
| `-draw-captures-only` | 測試用：每幀照樣執行遊戲的繪圖程式，但只真的畫 `-capture-frames` 指定的幀（上傳與狀態照常，截圖結果不變） |
| `-gpu-shapes` | 3D 模型的實心部分改用 `gos_RenderShape` 在 GPU 上轉換與打光（光照與 CPU 路徑一致）；在軟體繪圖上較慢，預設關閉 |
