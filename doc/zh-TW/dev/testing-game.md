# 實際執行遊戲的測試：冒煙、截圖、UI 流程

[English](../../en/dev/testing-game.md) ｜ [開發說明](../DEVELOPMENT.md)

遊戲在 Xvfb 虛擬顯示器與 Mesa 軟體繪圖下執行，不需要 GPU。這些測試都包含在 `scripts/run_e2e.py` 裡（見[自動化測試](testing.md)）；由 bot 玩的對局在 [Bot、重播與機器學習](bot.md)，聯機測試在[區網聯機](multiplayer.md)。遊戲的命令列參數見[命令列參數](cmdline.md)。

## 端到端冒煙測試（實際執行遊戲）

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

## 截圖比對測試（決定性模式）

除了比對整張圖，`scripts/run_screenshot_tests.py` 的 `PIXEL_CHECKS` 逐點檢查專案自己畫的顏色（ARGB，經過無貼圖的 `gos_vertex`）：紅藍對調時即使用 `--update` 也會失敗。


測試在 800×600 的 Xvfb 畫面上以 `-windowed` 執行，每一局都用自己的全新使用者目錄，預先放入低畫質預設（`minprefs.cfg`，基準圖以此產生），所以各局可以同時跑（`--jobs`，預設用全部 CPU；`run_e2e.py` 給每個截圖項目兩個），也不會看到別局留下的東西。`tests/golden/manifest.txt` 列出 20 張基準圖：4 個任務各 3 幀、主選單、戰役選擇、Solo Mission 畫面、
暫停中的任務、載入範例 Mod / Modpack 的主選單，以及 coop 房間的教學詢問和第一張提示卡。每列開頭可以寫 `名稱=值` 設定該次執行的環境變數；教學那兩列會開房，並用 `MC2_TEST_LAN_ADDRESS` 固定位址那一行。執行與比對：

```bash
sudo apt-get install python3-pil python3-numpy
```

```bash
scripts/run_screenshot_tests.py game shots
```

任一通道差異大於 8/255 的像素算「不同」，不同像素達 0.5% 即失敗，並在 `shots/diff/` 輸出熱度圖。面積太小、不到這個比例的地方，用單一像素檢查（腳本裡的 `PIXEL_CHECKS`）。
基準圖由 OpenGL 後端產生；SDL3 GPU 後端用同一組基準圖比對（`--renderer gpu`，加 `--gpu-validation` 時開啟 Vulkan 驗證層，記錄中出現任何驗證訊息即失敗）。
在 lavapipe 上量得兩個後端的差異：選單與介面畫面 0%，任務畫面最多 0.25%（3D 模型邊緣的光柵化差異），因此門檻維持 0.5% 不變。
畫面刻意變更（例如修改 shader）後，用 `--update` 重新產生基準圖並一起提交。
單獨比較兩張圖或兩個資料夾可用 `scripts/compare_screenshots.py`。

每個語言包另有一組文字最多的畫面：主選單、選擇戰役、駕駛員評估、選擇任務、任務簡報、機甲庫、駕駛員、單人任務、任務中的 HUD、暫停選單、教學卡。項目在 `tests/golden/l10n/manifest.txt`（裡面不寫語言），基準圖在 `tests/golden/l10n/<代碼>/`；`--language <代碼>` 用 `MC2_LANGUAGE` 跑這些項目（不加標記，和玩家看到的一樣），`run_e2e.py` 為遊戲目錄裡每個語言包加一個 `shots-<代碼>`。新語言包用 `--language <代碼> --update` 產生基準圖。基準圖和建語言包時用的字型有關（`language.ini` 的 `[build] font`；CI 安裝 `fonts-noto-cjk`）。

## UI 流程測試（走過遊戲的每個畫面）

```bash
scripts/run_flow_tests.py game --renderer gl          # 全部流程
scripts/run_flow_tests.py game --only pause_menu      # 只跑指定的流程
```

用腳本操作滑鼠和鍵盤，實際玩過每個畫面。每個流程都有逾時（預設 300 秒），超過就判定為卡死。記錄檔中不能出現 STOP、FATAL、ASSERT、MSGBOX、Segmentation，也不能有翻譯文字被當成檔名（`scripts/log_checks.py`）。

翻譯檢查：`run_e2e.py` 有一半的遊戲用翻譯版跑。gpu 的煙霧測試和流程用語言包（gl 維持英文，所以每個流程英文、翻譯各跑一次），每個聯機情境的 client 用語言包（沒有 client 的情境改由 host），順便測試不同語言混合的房間。這些項目輪流使用遊戲目錄裡的語言包，語言變多不會多出測試項目；腳本裡沒有寫死任何語言（語言包見 [doc/zh-TW/localization.md](../localization.md)）。這些遊戲同時設 `MC2_L10N_MARK=1`，讓還沒翻譯的文字也顯示成「...」，一樣不是 ASCII（數字和本身是檔名的字串不加）。遊戲資料一律用 ASCII 命名，路徑相對於遊戲目錄。所有讀檔都會經過 `gos_ModResolvePath`，相對路徑裡只要有非 ASCII 字元，就記錄 `[l10n] non-ASCII game file path: ...`。各套測試只要看到這行或 `[pilot] no picture` 就判定失敗。因此不論文字有沒有翻譯，只要被拿去當檔名，相關程式一執行就會測出來（以前繁中版就是用中文名字找駕駛員頭像，結果遊戲直接關閉）。原始碼裡有、遊戲目錄裡沒有的語言包（`scripts/build_language_pack.py --all`），`run_e2e.py` 會回報被跳過並判定失敗。流程可以依語言加環境變數和預期的記錄行（`by_language`）；`MC2_TEST_SHOW_TEXT=<片段>[|<片段>...]` 讓遊戲把每個片段第一個畫出的相符文字寫進記錄（`[text] shown: ...`；`=<文字>` 表示整段相同），Mod 文字的流程就是這樣確認各語言按鈕上的字；`MC2_TEST_MOD_FILES=1` 在每個 Mod 檔第一次被開啟時記錄 `[mods] file: <路徑> from <Mod>`（入門範本的流程用它確認每個例子都有被用到）。使用者目錄的路徑刻意包含大寫字母與空格，和預設的 `~/.local/share/MechCommander2` 一樣。每 300 幀和最後一幀各截一張圖（`--capture-every N` 可改間隔），和記錄檔一起留在 `<out>/<流程>/`，方便查出流程在哪裡出錯。

| 流程 | 操作與檢查 |
|---|---|
| `options` | 主選單 → Options，切換四個分頁後按 Accept；解析度不能被改掉 |
| `encyclopedia` | 百科的六個分類 → Close |
| `exit` | Exit → Yes，遊戲要在時限前自行結束 |
| `campaign` | 新戰役 → 第一關（用除錯鍵 Ctrl+Alt+Shift+W 直接過關）→ 結算 → 選關 → 簡報 → 機甲庫 → 駕駛員 → 出擊第二關；要留下戰役存檔 |
| `load_game` | Load Game 要列出 `campaign` 留下的存檔，讀檔後進入後勤畫面 |
| `solo_mission` | Solo Mission 要列出已完成的任務，選取後進入簡報；買一台機甲、加入部署、派駕駛員、出擊：任務裡玩家單位必須正好是那一台（`[track]`） |
| `salvage` | 讀 `campaign` 留下的存檔，打贏第二關（第一個有戰利品的任務）：戰利品畫面（拿一台機甲）、任務報告、駕駛員升級、駕駛員檢視；必須寫出 `After_Mission_mc2_02.fit` |
| `salvage_list` | 第二關先癱瘓兩台敵方機甲（除錯鍵）：戰利品清單要有兩台，拿一台會扣錢並放進倉庫（`[logistics]`） |
| `campaign_save` | 用 `campaign` 存檔：系統選單 →「儲存遊戲」輸入名稱存檔，再覆蓋一個舊存檔，第三次取消，不寫自動存檔離開，最後載入自己命名的存檔 |
| `campaign_variant` | 用 `campaign` 存檔：在機甲實驗室拆一件武器、把改裝存成 `golf`、再進一次實驗室，然後存檔離開；`Autosave.fit` 裡必須有這個改裝 |
| `resolution_between` | 用 `campaign` 存檔：打輸一關後，在系統選單的選項選 1600x1200，再用新解析度重打 |
| `mission_lost` | 用 `campaign` 存檔：第二關失敗後回到任務簡報，進機甲實驗室不做改動直接按 Accept，再出擊一次 |
| `trade_and_drag` | 用 `campaign` 存檔的單人任務：買、賣、部署、收回、派駕駛員、收回駕駛員，各用拖放和按鈕做一次；`[logistics]`（庫存、部署、有駕駛員）必須照這個順序出現 |
| `pilot_killed` | 有五處傷的駕駛員（測試 Mod `tests/fixtures/mods_pilot`）被命令彈射而陣亡，駕駛員檢視要列出來（`[pilots] killed in action`） |
| `match_stats` | mc2_01：按住 Tab 出現局內數據面板、放開消失（F12）；按 Q 切換控制面板分頁 |
| `debug_keys_off` | mc2_01：不設 `MC2_DEBUG_KEYS`（玩家的情況）按任務中存檔、讀檔、直接獲勝的除錯鍵，都不能有反應 |
| `quick_save` | 用快捷鍵：沒有存檔時先 Quick Load（滑鼠不能被鎖住），再 Quick Save、Quick Load；記錄檔要有 `Saved game` / `Loaded game` |
| `mech_designs` | 主選單 → 機甲設計：改裝 Atlas、存成「test」、返回；使用者資料夾裡要有 `designs/test.var` |
| `mech_designs_again` | 接在 `mech_designs` 後面第二次進機甲設計（資料是新的一份；零件清單以前留著舊的那份而當機）：拆一個零件、拖另一個進來，再用「加入」做一次，從存檔視窗刪掉設計（`"absent_files"`：`designs/test.var` 要不見），其他都取消 |
| `mech_swap` | 主選單 → 機甲設計 → Atlas：把 ER 雷射拖到 LRM 上，兩者要互換位置（log 有 `mech lab: swapped`） |
| `pause_menu` | 先框選單位，再用暫停選單 Quick Save、Quick Load、Options → Accept、Exit → Yes |
| `old_campaign_save` | 用 `tests/saves` 裡每個版本的戰役存檔「讀取遊戲」；log 必須顯示格式、3 台機甲、80000 C-Bills，且沒有任何東西被略過 |
| `old_quick_save` | Quick Load 0.1.0 的快速存檔；必須印出 `Loaded game` |
| `foreign_quick_save` | Quick Load 一份帶別的版本標記的快速存檔；必須顯示訊息拒絕、沒有 `Loaded game`、任務繼續 |
| `update_notice` | 本機伺服器（`MC2_UPDATE_URL`）上有較新的版本（9.9.9）：主選單顯示通知，點下去開啟更新對話框，「稍後」關閉（log `[update] dialog 1 ...`） |
| `update_install` | 同樣的通知，但在 tar.gz 安裝結構（`usr/bin/mc2`、`usr/share/mechcommander2`）：下載，用 `SHA256SUMS.txt` 檢查套件，安裝取代檔案（舊檔留成 `.mc2old`），然後會重新啟動遊戲（`MC2_TEST_NO_RELAUNCH`） |
| `update_options` | 同一個更新，改從選項 > 遊戲的按鈕：直接下載，回到主選單後詢問是否安裝 |
| `update_bad_package` | 套件和 `SHA256SUMS.txt` 對不上：顯示失敗對話框，不安裝，檔案保持原樣 |
| `mp_mode` | 自己開房間，打開房間的遊戲模式選單選合作（F13）：房間載入第一張合作地圖，LOAD MAP 只列出合作地圖（只有一個分組） |
| `ui_skin_files` | Mod 帶介面圖片（F18），其中三個檔案是壞的：每個都在記錄檔寫出原因並略過，遊戲照常進行；好的那張有用上 |
| `mp_player_prefs` | 自己開房間並打開玩家設定：改名字（最後用數字鍵盤打數字：Num Lock 關時不出字，打開後出數字）、填單位名稱、選底色與條紋色和徽章、Accept；`options.cfg` 要存著新的名字與單位名稱、顏色和徽章。再次打開時，Main Menu 按鈕開出系統選單 |
| `mp_player_prefs_ime` | 玩家名稱用按鍵加輸入法輸入（腳本的 `text`）：中文會加進去，放不下的整段組字被拒絕，`options.cfg` 存 UTF-8 名稱 |
| `mission_commands` | mc2_01：框選、移動、跑步、三個指令頁、守衛、點小地圖、方向鍵捲動、停止；被追蹤的單位必須移動（`MC2_TRACK_UNITS`） |
| `save_in_action` | mc2_01：布雷車佈雷中、空襲在路上時快速存檔再讀回：每個單位的位置和裝甲都要回到存檔時，布雷車接著用剩下的地雷，空襲要命中，地雷要會炸 |
| `save_transport` | mc2_01：運輸機載布雷車飛來途中快速存檔，投放後再讀回：運輸機從存檔時的位置繼續，車輛在同一秒抵達 |
| `save_transport_leaving` | 同上，但在投放後存檔：讀回後運輸機仍在空中並飛離，車輛不會來兩次 |
| `load_sky` | tut_01：快速存檔再讀回後，地圖的天空（21 種的最後一種）不變 |
| `load_borrowed_ground` | 在地面借用別張圖貼圖的地圖（mc2_m02a）快速讀檔：地面貼圖不變 |
| `rain_mission` | 開啟非武器特效的 mc2_10（`"prefs"` 改掉複製來的 `minprefs.cfg` 其中一行）：下雨（log `[weather] active: rain level 3.0`），再 Quick Save、Quick Load |
| `objective_types` | `scripts/test_mods.py` 產生的任務，八個目標用到每一種條件與動作（摧毀、佔領、死亡或逃離、移動、守衛、區域、旗標、計時）；存檔再載入，然後獲勝（`[objective] All: done`） |
| `script_functions` | mc2_01 與一名駕駛員改用 `scripts/test_mods.py` 產生的腳本，用合理與錯誤的數值呼叫每一個腳本函式；全部呼叫完會發動一次感測器打擊，寫進 log |
| `gate_destroyed` | mc2_06：空襲摧毀玩家基地的一座閘門；Quick Save、Quick Load 之後它仍是毀掉的（再炸一次不會又毀一次） |
| `hotkeys` | mc2_01 選取部隊後：F1 快捷鍵表、Tab、羅盤、任務目標、鏡頭鍵、縮放、守衛、關機與開機、跑步、跳躍、資訊、導航點、編隊、原地待命、強制開火、射程攻擊、原地開火、瞄準射擊、彈射游標；被追蹤的單位必須收到守衛、關機、開機和攻擊地點命令。所有流程遇到 `input script: unknown key` 都會失敗，按鍵名稱打錯不會默默通過 |
| `group_speed` | mc2_01：全隊一起跑到同一點；跑得比較快的 Werewolf 速度上限設成 Bushwacker 的速度（`[track]` 的 `cap`），和它們一樣快 |
| `group_speed_alone` | 同樣的跑步命令只選 Werewolf：沒有上限，比 `group_speed` 裡跑得快 |
| `gamepad` | 只用手把（輸入腳本 `pad`、`padaxis`）：從主選單進入戰役第一關、選取部隊（RB）、移動、護衛（十字鍵上）、強制開火（十字鍵左）、捲動與縮放、暫停再繼續（Back）、開選單（Start）並中止任務；被追蹤的單位要移動並收到護衛和攻擊地點命令 |
| `gamepad_options` | 選項 > 快捷鍵：關掉手把、游標速度調高一級，Accept；`options.cfg` 要存著 `UseGamepad = FALSE`、`GamepadCursorSpeed = 150` |
| `options_default` | 選項：Default 按鈕還原改過的快捷鍵（快捷鍵頁），以及無限彈藥和難度（遊戲頁）；之後再選的 Veteran 要存進 `options.cfg` |
| `mp_direct_ip_nobody` | 網際網路（直接 TCP/IP）連到沒有人的位址：找 20 秒後放棄並跳出對話框。接著 `mc2 -genmap` 要寫出地圖檔，並拒絕錯誤的種子 |
| `rejoin_failed`、`rejoin_declined` | 聯機遊戲的重新加入憑證還在，但主機已經不在：主選單詢問要不要回去；選「是」會試一分鐘後顯示失敗，選「否」則丟掉憑證 |
| `hotkey_change` | 選項 > 快捷鍵：把 Control + Y 設給一個指令，再設給第二個（會詢問，按「是」後第一個回到預設），第三個設成 Y；`options.cfg` 要存著這三個鍵 |
| `support_repair` | mc2_01：用除錯鍵 Alt+6 打傷游標下的一台己方機甲，支援面板叫維修車飛進場（log `[support] vehicle 182 called`／`arrived`），選取維修車後對那台機甲下修理命令（`[track]` 出現 `TACTICAL_ORDER_REFIT`） |
| `support_recovery` | mc2_01：用 Alt+0 讓一台己方機甲失去行動能力，回收小隊的 Karnov 把它吊回來，由新駕駛員接手（log `[support] vehicle 147 called`、`[support] mech recovered`） |
| `airstrike` | mc2_01 的支援面板：對部隊還看不到的地方叫空襲和感應探測（空襲改成較小、會散開的那種）；log `[artillery] ... called` 和 `[artillery] strike hit` |
| `support_units` | mc2_01 的支援面板：依序叫固定火砲、偵察直升機、布雷車（log `[support] vehicle 415 / 393 / 120 called`、`arrived`），再對部隊看得到的地方叫空襲（log `[artillery] large strike called`） |
| `minelayer` | mc2_01：布雷車沿路布雷（按 V 再點地面；log `[mine] laid`），派一台機甲走過去會踩到（`[mine] unit of team 0 set one off`）並損失裝甲（`[track]`） |
| `fixed_artillery` | mc2_01：固定火砲收到攻擊地點命令（按 V 再點地面），站在那裡的機甲損失裝甲 |
| `right_button_orders` | mc2_01 用預設滑鼠按鍵（左鍵選取、右鍵下令；測試用的使用者資料夾是另一種配置）：跳躍、移動、彈射駕駛員、用按鍵呼叫大型空襲和感測探測、右鍵點小地圖 |
| `info_window` | mc2_01：左下的單位情報視窗，用捲動鈕、點捲軸下方、拖曳捲軸都能捲；Shift+Q、Q 切換分頁；用除錯鍵打傷再修好一個單位；按資訊指令後點地面取消。列出的內容由截圖測試 `info_window` 檢查 |
| `unit_bar` | mc2_01：下方的單位欄：點選取、Shift 加選、右鍵把鏡頭帶過去、連點兩下選取整個編隊；移動命令要剛好只到那個編隊 |
| `called_shots` | mc2_17 用預設滑鼠按鍵：瞄準手臂、頭、腿，中距離和短距離，省彈藥，不追擊；每個命令都要送到單位（`[track]` 的 aim、range、type、pursue） |
| `camera_keys` | mc2_01：記住鏡頭位置（Ctrl+F2 到 F5）、跳回、用方向鍵捲動和旋轉，用滾輪縮放（輸入腳本 `wheel`） |
| `capture_building` | mc2_02：右鍵點資源建築會下佔領命令 |
| `repair_bay` | mc2_06：受損的機甲佔領維修站，再派進去，裝甲要修回來 |
| `memory_missions`、`memory_rooms` | 連打 5 場戰役任務／連開 6 次聯機房間，每次回主選單（`MC2_MEM_REPORT` 在那裡印出 C 配置器的存活量）；前幾輪之後，每輪增加不能超過 64 KB。只用 GL 繪圖：SDL 的 Vulkan 後端會先逐漸加大描述子池 |

`load_game` 和 `solo_mission` 會用到 `campaign` 留下的存檔，所以要和它一起跑，或排在它之後。

這些流程曾經抓到的問題（都已修正）：

- 單人任務出擊的是任務預設隊伍，不是玩家買的機甲：旗標從沒設定。
- 顯示卡名稱很長時，選項畫面的文字換行陷入無窮迴圈。
- 在選項畫面按 Accept，解析度就被改掉：SDL3 回報的色深是 24，設定檔存的是 32，比對不到時清單選了第一項。
- 使用者目錄的路徑被整個轉成小寫，在 Linux 上存檔全部失敗。
- 讀檔失敗時，滑鼠沒有恢復。
- 暫停選單的按鈕點了沒反應：判斷「是不是剛拖曳完」用的是上一次點擊的狀態，而且這個狀態沒有初始化。框選單位之後，第一下點擊一定會被吞掉。
- 用 `-mission` 直接開始任務時，在暫停選單的 Options 按 Accept 會當掉。
