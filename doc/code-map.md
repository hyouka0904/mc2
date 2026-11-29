# 功能與檔案索引

先查相關條目，再用 `rg -n` 確認符號、呼叫端和測試。下表的程式路徑皆從 repo 根目錄起算。建置和實機測試準備見[開發說明](DEVELOPMENT.zh-TW.md)，未實作項目的依賴見[roadmap](ROADMAP_MULTIPLAYER_ZH.md)。

| 功能 | 入口與定位 | 狀態來源與連動 | 驗證 |
|---|---|---|---|
| 聯機開房、加入與模式入口 | `code/multplyr.cpp` 的 `MultiPlayer::hostSession`、`joinSession`；`code/mpconnectiontype.cpp`、`code/mpgamebrowser.cpp`、`code/mpparameterscreen.cpp` | 主機維護房間與名單。訊息結構在 `code/multplyr.h`，其他封包結構和協定 stamp 在 `code/multplyr_wire.h`，傳輸在 `GameOS/gameos/net/`，進關同步在 `code/multplyr_sync.cpp`。改封包格式時要更新 stamp，`unit_netlayout` 會擋下只改大小沒改 stamp 的情況。 | `unit_net`、`unit_netlayout`、LAN 測試與 `--scenario version` |
| 地圖與關卡載入 | `code/mission.cpp` 的 `Mission::init`；`mclib/terrain.cpp` 的 `Terrain::init` | Mission 讀取關卡設定與地圖封包，再初始化地形、物件和目標。多人地圖載入畫面在 `code/mploadmap.cpp`。新增地圖時一起驗證載入與尋路。 | 冒煙測試與 LAN 測試 |
| 任務目標 | `code/objective.cpp` 的 `CObjectives::Read`、`Status`、`Save` | 目標由任務設定載入到陣營，`code/team.cpp` 查詢狀態，`code/missiongui.cpp` 與 `code/controlgui.cpp` 讀取並顯示。調整判定時一起確認完成條件、獎勵和結算。 | 實際完成一個目標並確認 HUD、獎勵及結算 |
| 房間準備、部署與聊天 | `code/mpparameterscreen.cpp`、`code/missionbegin.cpp`、`code/pilotreadyscreen.cpp`、`code/chatwindow.cpp` | `code/multplyr.cpp` 核對整備狀態和預算、從房間啟動載入握手並轉送聊天。`code/multplyr.h` 定義收件人及訊息格式。 | LAN 整備與開局、多人收件人檢查 |
| System 選單（右上角） | `code/logisticsmenu.{h,cpp}` 的 `LogisticsMenu`、`LogisticsLeaveDialog`；由 `code/missionbegin.cpp` 的 MAINMENU 分支開啟 | 按鈕沿用 `mcl_mm.fit` 94–97，確認框用 `mcl_dialog.fit`（Esc、點框外 = 取消）。回到主選單：戰役問要不要存（寫 `savegame/Autosave.fit`），聯機問要不要離開房間（`leaveToTitle` 釋放 MPlayer），Solo 直接離開。關閉時呼叫原畫面的 `begin()`。 | 流程 `main_menu`、聯機 `--scenario away` |
| 房間準備與暫離 | `code/mpparameterscreen.cpp` 的 `setPresent`、`preparationValid`、`toggleAway` | 只有整備有效、人在房間畫面、沒暫離時才是 ready。開 System 選單、Player Prefs、Add AI 時取消 ready，回來時自動恢復。`MC2Player::away` 由主機接收，`allPlayersReady()` 遇到暫離回傳 false。`canReadyForMap()` 依地圖名稱快取。整備只在同一場連線內沿用（`MultiPlayer::instanceSerial`）：離開房間再加入一定重新整備，因為任務資料已清掉。 | 聯機 `--scenario away`、`logistics`、`rejoin` |
| 聯機任務結束與中止 | `code/multplyr_sync.cpp` 的 `calcMissionStatus`、`abortMission`、`sendEndMission`、`handleEndMission`；`code/pausewindow.cpp` | 只有主機決定結束：房主在暫停選單按 Abort 時呼叫 `abortMission()`（沒有勝方），客端收到 END_MISSION 後一起進結算（`code/mpstats.cpp`），按 Next 回房間。`MPStats::begin()` 呼叫 `resetForNewGame()` 清掉 `startLoading`、`endMission`，否則客端回房間會再載入任務。 | 聯機 `--scenario abort` |
| 機甲設計（共用配置庫） | `code/logisticsdata.cpp` 的 `enterDesigns`、`leaveDesigns`、`loadDesigns`、`saveDesign`、`deleteDesign`；`code/missionbegin.cpp` 的 `beginDesigns`、`endDesigns`；`MechBayScreen::designMode` | 入口：主選單原「Return to game」按鈕（`MainMenu`，點選單外仍是返回遊戲）、System 選單 93 號按鈕。設計畫面用一份新的 `LogisticsData` 副本（全部零件、每種機甲一台、資金一億），離開時刪掉副本、換回原本的戰役或房間資料；副本解構時不銷毀聊天視窗。配置存成使用者資料夾 `designs/*.var`（加密格式同原版），多人模式開房和改裝時也讀寫這裡，舊版 `data/multiplayer/*.var` 仍會讀。戰役不使用。 | 流程 `mech_designs` |
| 聯機任務中的聊天面板 | `code/controlgui.cpp` 的 `renderPlayerStatus`、`isTypingInChatPanel`；`code/chatwindow.cpp` 的 `placeAt`、`restorePlace` | 多人模式按 F9 打開記分板時，把房間的 `ChatWindow`（含收件人選單）移到記分板下方，`ControlGui::update` 每幀更新它；沒畫出來就移回原位，`MPStats::begin()` 也會移回。輸入框有焦點時 `MissionInterfaceManager::update` 不處理任何快捷鍵，Enter 由面板送出。 | 聯機對戰中按 F9、輸入並送出 |
| 聯機出生點與中立砲塔 | `code/mpspawn.cpp` 的 `PickSpawnZones`（由 `MultiPlayer::calcDropZones` 呼叫）；`code/turret.cpp` 的 `hostileNeutral` | 主機在載入前讀地圖 `.fit` 的 Parts（每個 CommanderId 一個出生區）、`.pak` 的地形物件封包和 `object2.pak` 的物件類別，隨機分配出生區，先用離中立砲塔射程（AttackRadius，沒有時用 ExtentRadius，再加 400）以外的區域；LAN 對戰測試（`MC2_NET_TEST_CHARGE`）仍用前兩個出生區，好讓雙方在時限內交火。聯機時沒有隊伍的砲塔（team -1）攻擊所有玩家，控制建築被佔領後跟著換隊。 | LAN 對戰測試（log 有 `[mp] spawn zones`、`[mp] neutral turret`） |
| 與房主斷線 | `code/multplyr.cpp` 的 `handlePeerDisconnected`（`lostHostName`）；`code/controlgui.cpp` 的 `showServerMissing`；`code/mainmenu.cpp` 的 `setHostLeftDlg` | 房間或整備畫面直接回主選單；對戰中像 Abort 一樣離開任務。主選單跳「與房主（名字）的連線已中斷」。 | LAN `--scenario hostlost` |
| 聯機單位的感測器 | `code/objmgr.cpp` 的 `newMech`、`newVehicle`；`code/contact.cpp` 的 `calcContactStatus` | 聯機單位全部由 `Mission::addMover` 建立，要在這裡補上 `OBJECT_FLAG_SENSOR`，否則感測器掃不到，看不到敵機，AI 也不反應。測試狀態檔每行最後兩欄是隊伍和本機玩家的接觸狀態。 | 聯機 battle（雙方都要看到敵機） |
| 本機 IP 顯示 | `code/lanaddresses.cpp`；`GameOS/gameos/net/gos_net.cpp` 的 `gos_NetLocalInterfaces` | 三個大廳畫面共用。只顯示預設路由的位址加「(+N)」，滑鼠移上去時列出全部位址和網卡名稱。搜房會對每張網卡的子網廣播位址送查詢。 | `unit_net` |
| 更新檢查與通知 | `GameOS/gameos/update/gos_update.cpp`；`code/mainmenu.cpp` | 更新模組維護版本、快取與頻道；「稍後」只隱藏到下次啟動（`MainMenu::bUpdateLater`）。`code/optionsarea.cpp` 設定測試版頻道，下面有常駐更新按鈕（`OptionsGamePlay::updateButtonText`），安裝由 `gos_update_install.cpp` 處理（AppImage 的區塊更新在 `gos_update_delta.cpp`，清單由 `scripts/blockmap.py` 產生）；提示框的預計下載量來自 `startEstimate()`（背景讀 manifest、比對已裝檔案），下載中顯示 `downloadBytes()` 的已下載／總量。執行測試版時，測試版勾選框右側有「回到正式版」按鈕（`switchToStable()`）：關閉測試頻道並重新檢查，最新正式版即使比較舊也會列為可用，接著自動開始下載。聯機版本握手走 `code/multplyr.cpp`。 | `unit_update`、LAN `--scenario version` |
| Mod 載入與執行中生成／回收 | `GameOS/gameos/mods/`、`tools/mc2mod/`；檔案層外的讀取（字型、著色器、gos 貼圖、串流音效）用 `gos_ModPathOr`；`code/ablmc2.cpp` 的 `execCreateInfantry` | Mod 資料載入與 ABL 執行是兩個入口。單位生成和移除走 `code/mission.cpp` 的 `Mission::addMover`、`removeMover`，重用槽位要一起檢查 `code/objmgr.cpp` 及感測器、外觀、無線電和移動資源。 | `unit_mods`、`tool_mc2mod`；用關卡腳本反覆生成與移除，檢查槽位及檔案描述符 |
| 資源點 HUD 與多人同步 | `code/logisticsdata.cpp` 的 `LogisticsData::addResourcePoints`、`decrementResourcePoints`、`syncResourcePoints` | `code/controlgui.cpp` 顯示、預扣及退回點數，`code/multplyr_sync.cpp` 交換變動並套用主機快照，`code/saveload.cpp` 處理存讀檔。 | 用主客端各自確認支援指令預扣與取消，並檢查低解析度 HUD |
| 維修命令與脫困 | `code/warrior.cpp` 的 `MechWarrior::orderRefit`；`code/missiongui.cpp` | UI 下令後由單位執行維修，檢查脫困移動與替換命令時的維修預約和目標狀態。維修命令的續行判定在 `code/tacordr.cpp`，可搜尋 `TACTICAL_ORDER_REFIT`。 | 令維修車在卡住並脫困後繼續維修，再下替換命令確認取消 |
| 繁中預覽 | `localization/zh-TW/strings.txt`、`scripts/build_zh_tw_patch.py`、`scripts/check_translations.py`；`res/libmain.cpp` | `code/optionsarea.cpp` 提供語言選項，立即重啟使用 `GameOS/gameos/update/gos_update_install.cpp` 的關閉後重啟流程。`code/prefs.cpp` 在使用者目錄保存選擇，`code/mechcmd2.cpp` 啟動時將語言交給 `GameOS/gameos/gameos_res.cpp`。字串用原版資源 ID 覆寫。 `GameOS/gameos/gos_font.cpp` 讀取擴充字形，`gameos_graphics.cpp` 解碼、斷行與繪製，`gui/afont.cpp` 測量簡報清單的行高。 `code/missionbriefingscreen.cpp` 與 `code/mechlopedia.cpp` 保留文字縮排及捲軸空間，`code/mploadmap.cpp` 處理原版直接儲存的「2of3」顯示名稱。 | 按[繁中補丁文件](localization.zh-TW.md)產生補丁，核對設定、戰役、戰鬥與多人房間，並比較預設英文截圖 |
| 執行紀錄檔與閃退位置 | `GameOS/gameos/utils/log_file.cpp`（`main` 開頭呼叫 `log_file::start`） | stdout、stderr 各換成一條 pipe，執行緒轉給原本的輸出並寫進使用者資料夾 `logs/`，每行加啟動後秒數；啟動時刪掉舊檔，只留最新 5 個。閃退時寫訊號／例外和呼叫堆疊。重新啟動遊戲前（`launchPendingRestart`）先 `stop()`，新行程不能繼承 pipe。ASan 版不裝閃退處理。`MC2_NO_LOG_FILE=1` 關閉。 | `unit_log_file` |

測試入口（從 repo 根目錄執行，`build` 與 `game` 需先依開發說明準備）：

```sh
ctest --test-dir build -R 'unit_net|unit_update|unit_mods|tool_mc2mod' --output-on-failure
timeout 900 python3 scripts/run_net_test.py game
timeout 900 python3 scripts/run_net_test.py game --scenario version
scripts/smoke_test.sh game mc2_01 60
```
