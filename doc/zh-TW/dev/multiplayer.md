# 區網聯機

[English](../../en/dev/multiplayer.md) ｜ [開發說明](../DEVELOPMENT.md)

## 區網聯機的實作

玩家操作見[區網對戰說明書](../manual/lan-skirmish.md)。

### 運作方式

- **主機權威**：主機跑完整的模擬（AI、命中判定、傷害、任務勝負）；客端只送出指令，並顯示主機送來的狀態。客端掉線時，主機的 AI 接手他的單位；主機掉線時，客端的任務結束。
- **重新連線（F14）**：客端加入時主機發一個 token（`MCMSG_PlayerCID.rejoinToken`），客端把它和主機位址存在使用者資料夾的 `rejoin.cfg`（`code/mprejoin.cpp`，3 小時內有效）。掉線時跳出重新連線（`MainMenu::showRejoinDialog`，60 秒內重試），重開遊戲時主選單會詢問。加入請求帶著 token；主機（`code/multplyr_rejoin.cpp`）把新連線放回原本的位子，重送房間、設定與所有玩家的機甲資料，客端照一般流程載入任務，期間丟掉世界訊息。客端回報載入完成後，主機分幾個畫面送出快照（`code/multplyr_wire.h` 的 `NetRejoin*`：名單與增援、受損建築、每台單位的位置、裝甲、內部結構與致命傷、任務目標），送完才再接受該玩家的指令。世界不暫停，期間由 AI 控制單位。主機掉線無法恢復。
- **任務中踢人（F15）**：聯機沒有快速儲存和讀取：暫停選單隱藏這兩個按鈕、其餘往上補位（`PauseWindow::layoutButtons`），房主在快速儲存的位置得到「踢出玩家」（`code/pausewindow.cpp`，每位玩家各確認一次）。`MultiPlayer::bootPlayer` 在任務中把踢人訊息送給所有人、作廢該玩家的重連 token 並斷線；之後走掉線流程，部隊交給 AI，聊天顯示被房主移出。被踢的客端清掉重連票，並用 `kickedByHost` 記住被踢（主選單顯示被踢對話框時連線已關閉）。
- 傳輸層是 [ENet](../../../thirdparty/enet)（可靠／不可靠 UDP），包在 `GameOS/gameos/net/gos_net.h` 後面，遊戲碼不直接碰 ENet。
- 星狀拓撲：客端只連主機，主機轉送。訊息是 `code/multplyr.h` 中的 `MCMSG_*` 結構，欄位一律是固定大小的型別，三個平台的位元組排列相同。
- 房間探索和遊戲共用 UDP 27015：掃描端把查詢送到 255.255.255.255、每張網卡的子網廣播位址和 127.0.0.1，每個主機回覆自己的房間資訊。
- `code/multplyr.cpp`：房間、名單、顏色與隊伍、聊天、載入握手。`code/multplyr_sync.cpp`：任務中的同步——單位的移動／狀態 chunk（有變動才送，10 Hz）、開火、致命傷、無線電、命中、世界事件（地雷、火焰、砲擊、佔領建築）、指令、支援單位、勝負判定。聯機沒有暫停：暫停選單打開時戰鬥照跑（`code/mission.cpp` 的 `MissionSimPaused`），P／Pause 沒有作用（`togglePauseKey`）；訊息編號 `MCMSG_UNUSED_PAUSE` 保留，後面的編號不變。

### 除錯用環境變數

| 變數 | 作用 |
|---|---|
| `MC2_NET_LOG=2` | 標準輸出列出每一則網路訊息（預設 `1` 只列連線、加入、載入步驟等事件，`0` 關閉） |
| `MC2_NET_STATEFILE=<檔案>` | 任務中每秒寫下所有單位的位置與狀態、擊殺／損失（客端用主機的任務時鐘），用來比對兩台電腦是否一致 |
| `MC2_NET_TEST_ROSTER_START=<n>` | 僅測試用，每台電腦設同一個值：聯機編號從 n 開始發，少量單位也會用到高編號 |
| `MC2_NET_TRAFFIC=<秒>` | 任務中每隔這麼多秒記下本機送出的流量：`[traffic] 時間 區間 連線數 存活單位 線上B/s 內容B/s 類型:B/s:則/s ...`（內容乘上收件人數；線上是 ENet 的總量，含標頭與重送） |
| `MC2_PROFILE_SIM=<秒>` | 任務中記下尋路、單位更新、偵測、碰撞、任務腳本每幀的平均與最慢毫秒數（`[sim]`） |
| `MC2_NET_TEST_CHARGE=1` | 只給自動測試用：主機在第 10 秒命令自己的單位攻擊最近的敵人 |
| `MC2_NET_TEST_VERSION=<版本>`、`MC2_NET_TEST_PROTOCOL=<stamp>` | 只給自動測試用：假裝成另一個版本（房間廣播裡的遊戲版本、網路協定 stamp） |

### 測試

- `unit_net`（CTest）：本機開主機與客端，互傳 1000 個可靠封包（順序與內容）、64 KB 分片、廣播、房間探索（廣播與直接 IP）、本機網卡列舉（每個位址都能被直接 IP 查到）、連不上時的逾時。
- 聯機情境的寫法：每個情境是 `scripts/run_net_test.py` 裡的一個類別，寫著它測什麼、每個遊戲做什麼、最後必須發生什麼；基底類別是一般的戰鬥，所以各類別只寫不同的地方。`scripts/lan_games.py` 負責啟動、等待、停止遊戲（`Run`），並讀取留下的記錄（`Game.log`、`Game.state()`），bot 測試也用它。加一個帶 `@scenario` 的類別，`run_e2e.py` 和 CI 就會跑到。`run_net_test.py --help` 列出所有情境。
- `scripts/run_net_test.py game`：在同一台機器開兩個遊戲實例，用腳本操作主選單 → 開房／加入 → 任務整備 → 開始遊戲，進入 WetWork 作戰。客端下移動命令（`MCMSG_PlayerOrder`），主機要印出 `[net] order ... from commander 1`，客端的單位要真的移動。接著客端叫空襲（`sendPlayerArtillery`；主機先調高房間的資源點，主機印出 `[net] artillery 1 from commander 1`），再按兩下 Pause 鍵，不能暫停任何東西（兩邊的記錄都不能有 `[net] paused`），再按住 Tab 打開局內數據面板（F12），面板要列出兩位玩家和主機送來的數字（`[stats] player ...`）。房間清單要從主機的回應得到房間的遊戲模式（F13：`[net] room "..." mode 0`；`coop` 情境要是 mode 1，客端加入前先把房間清單的篩選切到對戰（合作房間消失）、再切到合作（房間回來））；比對兩邊的擊毀與失能狀態、擊殺數及位置。
- `scripts/run_net_test.py game --scenario version`：主機假裝成 9.9.9 版、協定也不同；客端的房間列表要顯示「VERSION 9.9.9」，按 Join 要跳出版本對話框，而且不能連上。
- `scripts/run_net_test.py game --scenario gamemods`：主機開啟 Mod 入門範本，它的武器資料表屬於權威部分（F9）；客端沒有 Mod。客端可以加入並看到遊戲 Mod 不同的提示，主機看到誰不同，主機按「開始」都不能開始任務。（`--scenario away` 測另一邊：主機的貼圖 Mod 只有客端部分，不提示、照常開始。）
- `scripts/run_net_test.py game --scenario groupspeed`：合作房間裡客端買一台 Atlas 和一台跑得比較快的 Bushwacker，全選後下跑步命令（F11）。主機和客端兩邊（`[track]` 的 `cap`、`cmd`）都要看到 Bushwacker 被限制在 Atlas 的速度（客端的上限由主機送來），兩台走的路程一樣快。
- `scripts/run_net_test.py game --scenario rejoin`：客端進入整備後，從簡報的 System 選單離開房間，再加入一次並整備；兩邊都要載入兩台整備好的機甲（不能沿用舊的整備）。
- `scripts/run_net_test.py game --scenario abort`：開戰後房主從暫停選單結束任務（Abort → Yes），兩邊看到結算畫面後回到房間，客端不能再載入一次任務。
- `scripts/run_net_test.py game --scenario reconnect`：在 `coop01` 上，房主衝鋒，開戰二十多秒後直接結束客端的遊戲，再用同一個使用者資料夾重開。主選單要問是否回去，載入任務、收到快照（兩邊都印 `back in command`），之後名單、被摧毀單位、位置和裝甲總和（狀態檔第 10 欄）都要和主機一致。
- `scripts/run_net_test.py game --scenario kick`：同 battle，房主按 Esc、踢出玩家、移出（F15）。主機印 `[net] booted commander 1 from the mission`，之後照常進行、單位名單不變；客端顯示被踢對話框，不提供重連，也沒有 `rejoin.cfg`。
- `scripts/run_net_test.py game --scenario boot`：房主鎖住房間，客端以位址加入時被拒絕並看到訊息框。房主解鎖後客端進得來，房主再選取它並踢出。客端必須回到主選單並顯示被踢對話框。
- `scripts/run_net_test.py game --scenario chat`：客端用位址加入（網際網路，直接 TCP/IP；位址要記住）；在房間裡把底色改成藍色（設定頁的預覽機甲要跟著變），對全體說一句、對主機密語一句；主機密語回覆、對全體說一句後離開房間。兩邊都要依序看到四則訊息（log 只記長度，不記內容），客端要跳出與房主斷線的對話框。
- `scripts/run_net_test.py game --scenario support`：在 `coop01` 上兩人同隊。客端呼叫布雷車並沿路布雷，每顆雷都要傳到客端；主機的機甲倒下（除錯鍵）後，客端的回收隊要在兩邊都把它收編，並且能接受客端的移動命令和固守位置。任務中客端還會對所有人（Enter）與對隊友（Shift＋Enter）說話。
- `scripts/run_net_test.py game --scenario hostlost`：開戰後直接結束房主的遊戲；客端要自己離開任務，回到主選單並提供重新連線（F14；房間和整備畫面仍跳出「與房主的連線已中斷」）。
- `scripts/run_net_test.py game --scenario solo`：房主用 coop 模式開房（`MC2_GAME_MODE=coop`，新模式還沒有選單入口），一個人開始，任務不能自己結束，最後從暫停選單中止。開始前先看房間教學（按「是」，Enter 翻完 6 張），任務中要看到 3 張任務教學卡（`code/missiontutorial.h`）：一張時間到換下一張、一張按住 Tab 看數據後換、一張按 K 呼叫補給後換。原版房間只有一人時不能開始。新模式設定在 `data/coop/`（`code/coop/coopconfig.h`），原版不讀這裡。
- `scripts/run_net_test.py game --scenario effects`：同 solo，但 `MC2_COOP_TEST_BURN=1` 在開局 20 秒後讓主機的單位著火（持續傷害狀態效果，`code/coop/modifiers.h`），單位要燒毀，任務自己以無人獲勝結束。
- `scripts/run_net_test.py game --scenario coop`：同 logistics，但在 coop 房間。兩人都拿到兩人份預算（`data/coop/budget.csv`），也都收到對方的出戰配置（`NetLoadout`，顯示在玩家列表下方），客端重新整備後再收到一次。
- `scripts/run_net_test.py game --scenario ammo`：同 battle，但在 coop 房間。彈藥有限，交火會消耗，`MC2_COOP_TEST_SUPPLY=60` 把所有單位補滿，客端彈藥跟著主機（`MCMSG_AMMO_UPDATE` 每秒一次；新模式下客端不自己扣彈）。第 70 秒（`MC2_COOP_TEST_CALL_SUPPLY`）兩人各在第一台單位上呼叫補給：主機提前 5 秒給資源點數並扣掉一半彈藥，客端的呼叫走 `MCMSG_RESUPPLY_CALL`，箱子用 `MCMSG_RESUPPLY` 送到客端，旁邊的單位補滿。
- `--net-lag 毫秒 --net-loss 百分比`（任何情境，T2）：每個遊戲送出的聯機訊息都先壓住這麼久（`MC2_NET_SIM_LAG_MS`，依序放出），收到的封包丟掉這個比例（`MC2_NET_SIM_LOSS`；可靠訊息 ENet 會重送）。`run_e2e.py` 把 `battle`、`coop`、`reconnect` 用 100 ms／3% 再跑一次（`net-<s>-lossy`，`LOSSY_SCENARIOS`）。
- `--scenario coop` 也讓客端在房間的全隊配置裡打開房主的機甲（唯讀配裝視窗，按鈕 id 5000＝指揮官 0 的第一台），再按 Esc 關掉。
- `scripts/run_net_test.py game --scenario classic_ammo`：原版房間由房主取消「無限彈藥」，雖然雙方選項畫面都開著無限彈藥（那個選項只管戰役和單人任務），兩邊彈藥都要會減少。房主也勾「戰爭迷霧」（M4 G9，原版房間左下框裡的勾選框，`MissionSettings.fogOfWar`），兩台都要記下 `[fog] on`。「擊毀機甲給資源點」也勾起來：打倒機甲的人必須得到資源點。
- `scripts/run_net_test.py game --scenario tutorial`：coop 房間的教學（`code/mptutorial.h`、`data/tutorial/coop.fit`），一個人分三次執行：進房間時的詢問、按「是」、用 Enter 和點擊翻頁、Esc 跳過、房間的「教學」按鈕重新開始；接著按「不再提示」，`options.cfg` 要記下 `ModeTutorialsOff`，重開遊戲後不再詢問。其他情境一開始就關掉詢問（`ModeTutorialsOff = 1022`：所有模式、M5 任務和 M7 對戰地圖），以免擋住房間。第四次在生成的護送地圖開合作房間：出現護送任務自己的四張卡（`data/tutorial/escort.fit`，M5 K4）。
- 新模式的目標只由主機判定（`MultiPlayer::sendObjectives`，`MCMSG_OBJECTIVES`，有目標的每一隊各送一份，每次變動和每 5 秒送一次；對戰時每方收到自己的）；客戶端的 `CObjective::hostDecides` 讓它不自己判定（客戶端的世界比主機慢一點，以前會晚好幾分鐘才完成目標），`ApplyHostStatus` 照主機結果播音效、執行動作。原版房間仍各機器自己判定。
- `scripts/run_coop_bot_test.py game`（e2e `coop-bot`）：腳本玩家單人和兩人各打通一次 coop01，兩人時每遊戲分鐘比對兩台機器的目標、建築和單位。
- `scripts/run_net_test.py game --scenario mission`：兩人玩合作地圖 `coop01`（由 `scripts/build_coop_maps.py` 產生，見「合作地圖」）。雙方都要載入地圖上的敵軍（兩人份），主機的部隊衝向敵軍（`MC2_NET_TEST_CHARGE`），雙方看到的存活敵軍要一致。`MC2_COOP_TEST_OBJECTIVES=20` 讓主機每 20 秒完成下一個主要目標：各階段要依序完成（0、1、2，隱藏的第三階段觸發後是 4、5），第一波增援要離開集結點，雙方都要看到玩家勝利。開場時敵軍要一台不少（以前玩家機甲會佔掉最前面幾台敵方機甲的位置）。上面的 M2 情境都在 WetWork 上跑（`MC2_NET_TEST_MAP=mc2_m01`），以免碰到敵軍。
- `scripts/run_net_test.py game --scenario genmap`：一個人在合作房間玩產生的地圖 `gen_poc`（先跑 `scripts/genmap_poc.py`，見「產生地圖」）。載入時要建好移動資料，敵方機甲要從山脊西側繞過北端走到東側的目標，不能穿過山脊。
- `scripts/run_net_test.py game --scenario stress`：兩個玩家玩 `gen_stress`（`scripts/genmap_poc.py --stress 120`）：120 台敵方機甲（一個隊伍的上限）對玩家兩台。兩台電腦的聯機編號都從 130 開始，所以單位會用到 127 以上的編號（chunk 裡 8 位元）；兩邊的名單要一致、客端上每台敵機都要移動，另外照常比對位置和毀損。會印出兩台電腦的流量和每幀模擬成本。

### 房間裡的版本

- 房間廣播的最後是主機的遊戲版本。0.2 以前的主機送的是較短的廣播，仍然收得到，版本顯示成「< 0.2」。客端在協定 stamp 和遊戲資料雜湊都和自己相同時，才把房間標成可加入。
- 不能加入的房間，地圖欄改顯示 `VERSION x.y.z`（版本相同但資料不同時顯示 `DIFFERENT GAME DATA`）。按 Join 不會連線，直接顯示雙方的版本。主機比較新時，房間列表的對話框有 **Download**（打開 Release 頁面）；直接輸入 IP 的面板則寫出下載位置。主機比較舊時，提示主機要更新。
- 能不能一起玩由連線 stamp 決定，版本字串只用來顯示。stamp 是 `NetWireStamp()`（`code/netlayout.h`）：`MC2_NET_PROTOCOL_STAMP`（`code/multplyr_wire.h` 的 `MC2NET-15`）加一個點，再加所有訊息與封包結構大小的雜湊（16 位元），所以大小一變 stamp 就自動不同。`unit_netlayout` 記錄這個雜湊（所有平台同一個值：大小在不同系統上不一樣，跨平台就無法連線）；大小改變後更新 `tests/unit/test_netlayout.cpp` 的 `kCurrent`。大小不變的改動（例如 chunk 內的位元配置）仍要手動更新 `MC2_NET_PROTOCOL_STAMP`。
