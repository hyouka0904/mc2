# 版本檢查與存檔相容性

[English](../../en/dev/updates-saves.md) ｜ [開發說明](../DEVELOPMENT.md)

## 版本檢查

程式在 `GameOS/gameos/update/gos_update.{h,cpp}`（檢查）和 `gos_update_install.cpp`（下載與安裝），引擎初始化後由 `gameosmain.cpp` 啟動，`code/mainmenu.cpp` 負責顯示。

- 背景執行緒查詢 `https://api.github.com/repos/hyouka0904/mc2/releases/latest`（逾時 5 秒）。這個網址只回傳已發佈的正式版，不會有草稿或預覽版。取得的 tag 用語意化版本和 `MC2_VERSION` 比較（預覽版排在正式版之前）。
- 結果存在使用者資料夾的 `update.ini`，**24 小時最多連網查一次**。請求只帶一個通用的 `User-Agent`。
- HTTPS：Windows 用 WinHTTP；Linux 和 macOS 用 `dlopen` 載入系統的 libcurl（建置時不需要它，AppImage 也會用系統的憑證）。找不到 libcurl 就跳過檢查。
- 開發版不檢查：解析不了的版本、`0.0.0*`（本機和 CI 的測試建置），以及 `git describe` 產生、在 tag 之後的版本（`1.2.0-14-gabc1234`）。
- 主選單：左下角一行會閃爍的「NEW VERSION x.y.z AVAILABLE - CLICK HERE」，只在真正的主選單出現。對話框有 **Download**（打開 GitHub 的 Release 頁面；在跑新版之前，下次啟動還會提示）和 **Later**（隱藏通知到下次啟動遊戲）。選項 > Gameplay 的「接收測試版本」下面有更新按鈕（勾選時或已知有新版時出現）：可再檢查、下載並安裝（附預計大小），或顯示下載進度。
- 關閉方式：`-noupdatecheck`、`MC2_NO_UPDATE_CHECK=1`（CI 有設）、`update.ini` 裡的 `check=0`，以及決定性或腳本模式（`-fixedstep`、`-input-script`）。
- `MC2_UPDATE_URL=<網址>` 讓檢查改連測試伺服器（可以用 http）；設了它，開發版和腳本模式也會檢查。
- 測試：`unit_update`（CTest）涵蓋版本解析與排序、Release JSON（草稿、預覽版、格式錯誤、不是 GitHub 的網址）、`update.ini`、延後提示的規則，以及對 127.0.0.1 上小型 HTTP 伺服器的完整背景檢查（快取、伺服器錯誤、`check=0`、開發版）。
- **測試版頻道**：選項 > Gameplay >「Receive test versions」（`update.ini` 的 `channel=test`）。打開後每次啟動都查詢 `releases?per_page=20`（不受 24 小時限制），取最新的版本，預發布版也算；切換這個選項會立刻重新檢查。測試版來自手動執行 Release workflow（見[發佈新版本](releases.md#發佈新版本)）。
- **下載與安裝**：對話框的 **Update** 會把對應安裝方式的安裝包下載到使用者資料夾的 `updates/`（提示文字顯示進度），用 Release 的 `SHA256SUMS.txt` 驗證，再詢問要不要安裝並重新啟動：

  | 安裝方式 | 安裝包 | 安裝做法 |
  |---|---|---|
  | Windows 安裝版（`mc2.exe` 旁邊有 `unins000.exe`） | `-windows-x64-setup.exe` | `/VERYSILENT /DIR=<遊戲資料夾> /MC2RELAUNCH=1`；遊戲結束，安裝程式裝完再開遊戲（`mc2.iss` 的 `IsGameUpdate`；資料夾不能寫入時加 `/ALLUSERS`，會跳 UAC） |
  | Windows 免安裝版（zip） | `-windows-x64.zip` | 直接取代檔案；執行中的 `mc2.exe` 和 DLL 先改名成 `*.mc2old`，下次啟動時刪除 |
  | Linux AppImage（有 `$APPIMAGE`） | `-linux-x86_64.AppImage` | 寫到舊檔旁邊，再改名蓋過去 |
  | Linux 壓縮檔（`<根目錄>/usr/bin/mc2`） | `-linux-x86_64.tar.gz` | 和 zip 一樣直接取代 |
  | macOS | `-macos-arm64.dmg` | 打開磁碟映像，由玩家把 app 拖到「應用程式」 |

- **區塊更新**（Windows 安裝版和免安裝版、Linux 壓縮檔）：Release 有對應安裝方式的 `<安裝包>-manifest.json` 時，遊戲只下載有變動的部分，不再下載整包（約 600 MB）：
  - `scripts/package.py` 把每個安裝包拆成區塊：`-<平台>-program.zip`（執行檔、shader、授權檔，所有不屬於遊戲資料的檔案），以及遊戲資料的 `-data-<名稱>.zip`（`textures`、`models` = `tgl.fst`、`archives` = 其他 `.fst`、`sound`、`movies`、`misc`）。資料區塊只由 Linux job 產生一次，各平台共用（`--write-data-parts`／`--data-parts`；Windows 會檢查自己的資料是否相同）。清單列出每個區塊（檔名、大小、SHA-256、在安裝目錄下的資料夾）和其中每個檔案（路徑、大小、SHA-256、可執行位元）。
  - 遊戲先用 `SHA256SUMS.txt` 驗證清單，再計算已安裝檔案的雜湊（先比大小；`updates/filehash.txt` 依大小和修改時間記住算過的雜湊），只下載含有缺少或不同檔案的區塊，每個區塊都用清單驗證。只解出這些區塊裡有變動的檔案，替換前再驗證一次，和整包安裝一樣「全部成功或完全不動」。跳過好幾個版本也可以，因為比對的是目前安裝的檔案，不是上一版。
  - 只改程式時只下載程式區塊：Linux 約 5 MB（打包時拿掉執行檔的除錯資訊，保留函式名稱），Windows 是 `mc2.exe` 加上 DLL 的大小。資料沒改時，每個 Release 的資料區塊都相同：遊戲資料的建置現在每次逐位元組相同（以前 `aseconv` 會寫出未初始化的位元組，讓 `tgl.fst` 每次建置都不一樣；`mclib/tgl.*`、`msl.cpp` 現在會先清零）。
  - 遊戲資料夾不能寫入時（Windows 裝在 Program Files 給所有使用者）：遊戲用系統管理員權限啟動 `mc2.exe -apply-update <計畫檔>`（跳一次 UAC），等它完成再重新啟動。這個輔助程式負責寫入檔案、把舊檔排定在 Windows 下次重新開機時刪除，並更新「已安裝的應用程式」顯示的版本。
  - 區塊更新新增的檔案不在安裝程式的解除安裝清單裡，解除安裝後會留在遊戲資料夾。
  - macOS 仍然下載整包；沒有清單的 Release 也一樣。
- **區塊更新**（Linux AppImage）：Release 流程用 `scripts/blockmap.py` 產生 `<AppImage>.blockmap`（檔案大小，以及每個 64 KiB 區塊的 rsync 式滾動校驗值和 SHA-256 前 16 位元組；列在 `SHA256SUMS.txt`）。遊戲（`gos_update_delta.cpp`）在正在執行的 AppImage 裡逐位元組比對，找出新檔每個區塊在舊檔的任何位置（先滾動校驗值，再 SHA-256），其餘用 HTTP Range 下載，相近的區段合併成一次請求，每段都對照清單檢查。新檔寫在舊檔旁邊，像整包下載一樣驗證；任何失敗都改下載整包。AppImage 裡 squashfs 的資料區塊在不同版本間逐位元組相同，test.46 到 test.48 只需 621 MB 中的 3.3 MB（掃描約 4 秒、3 次請求）。預計下載量也用同樣的掃描。`blockmap.py --plan <舊檔> <清單>` 可預覽要下載多少。

  連線中斷或卡住（20 秒沒有資料，例如換了網路）的下載會自動重試約 15 分鐘（間隔 2 秒、4 秒……最多 30 秒），從已下載的位置用 HTTP `Range` 接著下載（伺服器回整個檔案時從頭開始）。檔案不存在（HTTP 4xx）不重試。下載完成前，檔案以 `<套件>.part` 放在更新資料夾，旁邊的 `<套件>.part.url` 記下來源網址：取消、重試全部失敗或重開遊戲後，下次下載同一個網址會從斷掉的地方接著下載（啟動時的清理會保留較新版本未完成的下載）。等待重新連線時，主選單提示和選項按鈕顯示「重新連線中」而不是「正在下載」（`downloadReconnecting()`）。

  所有新檔案都先寫成 `*.mc2new`，全部寫完才開始改名，所以下載壞掉時什麼都不會改。只接受 `https://github.com/hyouka0904/mc2/releases/download/` 的下載（或 `MC2_UPDATE_URL` 的測試伺服器）。其他情況（不認得的安裝方式、資料夾唯讀、沒有對應安裝包、失敗）都退回打開 Release 頁面。下載好但還沒安裝的安裝包，下次啟動會直接使用；比較舊的會刪掉。
- 檢查碼只能防下載損壞，防不了 GitHub 帳號被盜；簽章（minisign，工作清單的 U4）還沒做。
- 測試：`unit_update` 另外涵蓋版本清單（頻道、草稿、安裝包名稱）、SHA-256 測試向量、`SHA256SUMS.txt`、挑選安裝包、辨認壓縮檔安裝、解開 zip 和 tar.gz（長檔名、符號連結、`..` 項目、損壞的壓縮檔必須什麼都不改）以及下載（錯誤和取消時會刪掉檔案）；區塊更新方面涵蓋清單（離開遊戲資料夾的路徑、錯誤的雜湊）、找出有變動的檔案和雜湊快取、套用區塊（雜湊錯誤或缺檔時什麼都不改；可執行位元）以及輔助程式的計畫檔。Release workflow 會對壓縮檔版和裝在 Program Files 的 Windows 全使用者安裝各套用一次區塊更新（`scripts/part_plan.py` 產生計畫檔；輔助程式會取代自己正在執行的 exe，並更新「已安裝的應用程式」的版本）。

## 存檔相容性

存檔放在使用者目錄的 `savegame/`，共有兩種，跨版本時的表現差很多。

| | 戰役存檔（`*.fit`，任務之間） | 任務中快速存檔（`testgame.ims`） |
|---|---|---|
| 內容 | C-Bills、駕駛員、機甲設計與庫存、戰役進度 | 整個戰場 |
| 格式 | 文字，`名稱 = 值` | 遊戲的資料結構（`MechData`、`MoverData`…）整塊寫入 |
| 版本 | `VersionNumber`（`code/logisticsdata.cpp` 的 `SaveGameVersionNumber`） | `versionStamp` 加上格式指紋 |
| 跨版本 | 必須一直能讀 | 資料結構改變後可能不能讀；會顯示訊息拒絕 |

**戰役存檔**：`load()` 接受 `OldestSaveGameVersionNumber` 到 `SaveGameVersionNumber` 之間的格式（目前都是 10004），「讀取遊戲」清單也顯示同樣範圍。要改格式時：把 `SaveGameVersionNumber` 加 1，在 `load()` 裡繼續讀舊號碼並轉換改變的部分，`OldestSaveGameVersionNumber` 不動。存檔裡提到、但這個版本沒有的東西不再讓讀檔失敗：找不到底盤的設計、不存在或放不下的零件、用了不存在設計的機甲都會略過，並在 stderr 印一行 `[save]`。讀檔成功會印 `[save] campaign save loaded (format N): ...`。

**快速存檔**：檔頭是 `00.06.01.0614 L<雜湊>`。雜湊（`code/savelayout.cpp`）是快速存檔寫入的每個資料結構大小的 FNV-1a；讀檔時也是靠封包大小分辨物件種類。雜湊不同的檔案會被拒絕，顯示「Cannot load Quick Save. Version does not match game」，任務繼續進行，不會讀進錯誤的資料。加指紋之前的檔案（只有 `00.06.01.0614`）在結構仍和當時相同時照樣能讀：判斷依據是 `SaveLayoutIsLegacy()` 裡凍結的數值。指紋依平台而不同（Windows 的 `long` 是 4 位元組），所以快速存檔也不能在 Windows 和 Linux 之間搬。

存進檔案的結構改變大小時，`unit_savelayout` 會刻意失敗：更新 `tests/unit/test_savelayout.cpp` 的 `kCurrent`（不要改 legacy 數值），並在發佈說明寫明舊的快速存檔不能再讀。

**測試裡的舊存檔**：`tests/saves/<版本>/` 放每個版本的戰役存檔和一份 Linux 快速存檔，CI 的流程測試 `old_campaign_save`、`old_quick_save`、`foreign_quick_save` 會讀它們。存檔格式有改變的版本，就新增一個資料夾。

更新不會動到使用者資料夾，所以存檔和設定在更新後都還在。
