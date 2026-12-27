# Mod / Modding / Modpack

[English](../en/modding.md) ｜ [回到 README](../../README.zh-TW.md)

| 名詞 | 在本專案中的意義 |
|---|---|
| **Mod**（遊戲模組） | 一個資料夾：`mod.ini`（描述）＋ `content/`（內容）。`content/` 的目錄結構與遊戲目錄相同，裡面的檔案會**取代**遊戲原本的檔案（包括打包在 `.fst` 裡的檔案）或**新增**檔案。 |
| **Modding**（製作模組） | 用 `mc2mod` 工具建立、檢查、除錯 Mod；或在程式中使用 `mods/mod_system.h` 的 API。 |
| **Modpack**（模組包） | 一個 `modpack.ini`：列出要啟用的 Mod 與版本要求，可覆寫優先序，也可以在旁邊的 `mods/` 資料夾自帶 Mod。 |

## 能改什麼

《MechCommander 2》的遊戲內容幾乎都是資料檔，所以 Mod 可以修改或新增：

| 內容 | 路徑（`content/` 底下） |
|---|---|
| 機甲、載具、武器、駕駛員等數值（物品） | `data/objects/*.csv`、`*.fit` |
| 任務與地圖（新增任務後可用 `-mission <名稱>` 直接啟動） | `data/missions/`、`data/terrain/` |
| 遊戲邏輯與 AI（ABL 腳本） | `data/missions/*.abl`、`data/missions/warriors/` 等 |
| 介面版面與圖片 | `data/art/*.fit`、`*.tga` |
| 3D 模型（機甲、載具、建築；匯出成 glTF、FBX、OBJ 或 Collada 在 Blender 等軟體修改，見[製作工具](modding-tools.md#用外部軟體修改)） | `data/tgl/*.tgl` |
| 模型的動作（走、跑、倒下、開門、砲塔；見[製作工具](modding-tools.md#動畫)） | `data/tgl/*.agl` |
| 武器特效和爆炸（一個特效一個檔案），以及每種武器的光束、彈體外觀（見[製作工具](modding-tools.md#武器特效)） | `data/effects/<名稱>.fx`、`data/effects/weapon_<列號>.fit`；特效貼圖 `data/tgl/128/fx*.tga` |
| 音效、串流音樂與語音 | `data/sound/` |
| 字型（`.glyph` 字距表＋`.bmp` 字圖，兩個一起換） | `assets/graphics/`；繁中字型在 `localization/zh-TW/fonts/` |
| 著色器（預設 GPU 繪圖） | `shaders/compiled/`：改 `shaders/` 的 GLSL 原始碼後，用 `scripts/build_shaders.py <原始碼資料夾> <輸出資料夾>` 編譯，把輸出的 `shaders.txt`、`spirv/`（Windows、Linux）和 `msl/`（macOS）放進來；不要放 `dxil/`（發行版不用 D3D12） |
| 著色器（`-renderer gl`） | `shaders/*.vert`、`*.frag`、`shaders/include/`（執行時編譯，直接放原始碼） |
| 遊戲文字：按鈕、任務簡報、單位名稱（見[遊戲文字](#遊戲文字)） | `localization/<語言>/strings.txt` |
| 新增一種語言 | `localization/<代碼>/language.ini`、`strings.txt`、`fonts/` |

檔名不分大小寫（遊戲開檔前一律轉小寫），`\` 與 `/` 視為相同。

## Mod 的結構

```
mods/
└── laser_rebalance/
    ├── mod.ini
    └── content/
        └── data/objects/...
```

```ini
[mod]
id = laser_rebalance          ; 小寫英數與 _ . -，必須唯一
name = Laser Rebalance
name.zh-TW = 雷射平衡          ; 選填：該語言顯示的名稱（說明用 description.<代碼>）
version = 1.2.0
author = 你的名字
description = 調整雷射武器數值
priority = 0                  ; 數字越大越晚載入，同名檔案以晚載入者為準
enabled = true                ; 未使用 Modpack 時是否啟用

[dependencies]                ; 必須存在的 Mod 與版本要求
core_tweaks = ^1.0

[optional]                    ; 存在時才影響載入順序
fancy_ui = >=2.0

[conflicts]                   ; 不能同時使用的 Mod（與版本）
old_lasers = *
```

版本要求語法：`*`、`1.2.3`（完全相同）、`>=1.0`、`>1.0`、`<=2`、`<2`、`^1.2`（≥1.2.0 且 <2.0.0）、
`~1.2`（≥1.2.0 且 <1.3.0），多個條件以逗號連接表示「且」：`>=1.0, <1.5`。

## 遊戲文字

Mod 用 `content/localization/<語言>/strings.txt` 修改遊戲裡的任何文字，每條要改的文字寫一行：

```
IDS_MM_EXIT	離開基地
IDS_MM_LOAD_HELP	載入已儲存的任務。\n或繼續作戰。
```

- 名稱（`IDS_...`）和文字之間用一個 Tab 分開；`\n` 是換行。`#` 開頭的行是註解。只列 Mod 要改的文字。
- `<語言>` 是 `en`（英文）或語言包的代碼（`zh-TW`）。每種語言分開改：Mod 的英文只有在其他語言沒有自己的譯文時，才會顯示在那個語言裡。
- 多個 Mod 時，較晚載入的勝出，以單條文字為單位（見[載入順序規則](#載入順序規則)）；兩個 Mod 可以分別改同一種語言的不同文字。
- 遊戲會拿每一行和英文原文比對，會讓遊戲出錯的行直接略過，並寫進 log（`[mods] text skipped:`）：不存在的名稱、printf 佔位符（`%d`、`%s`⋯）和原文不同或順序不同、字型檔名（`AgencyFB11.d3f`）被改成不是檔名的文字。文字永遠不當檔名用：遊戲的檔名是英文。
- 名稱和英文原文在原始碼的 `res/strings/strings.res.cpp`，或 Mod Studio 的「遊戲文字」分頁。`mc2mod check` 和 `mc2mod validate` 做同樣的檢查。

新增一整種語言：把 `localization/<代碼>/language.ini`（`[language]` 的 `code`、`name`、`english_name`，見 `GameOS/include/gos_language.h`）、含所有文字的 `strings.txt`，以及含這種語言字元的遊戲字型 `fonts/`（用 `scripts/build_language_pack.py` 產生）放進 Mod。選項裡就會出現這種語言；沒翻譯的文字維持英文。

## 載入順序規則

1. 一個 Mod 一定在它所依賴的 Mod **之後**載入（依賴未被選取但已安裝時會自動加入）。
2. 其餘依 `priority` 由小到大，相同時依 id 字母順序。
3. 多個 Mod 提供同一個檔案時，**最後載入者勝出**。
4. 找不到依賴、版本不符、互相衝突、循環依賴時，遊戲會列出原因並以結束碼 3 結束，不會帶著錯誤設定執行。

## Modpack

```ini
[modpack]
id = hardcore
name = Hardcore Pack
version = 1.0.0

[mods]                        ; 要啟用的 Mod = 版本要求（只啟用這些）
laser_rebalance = ^1.2
core_tweaks = *

[priority]                    ; 選用：覆寫個別 Mod 的優先序
laser_rebalance = 50
```

Modpack 資料夾中若有 `mods/` 子資料夾，裡面的 Mod 會優先於全域 Mod 目錄中同 id 的版本。

## 在遊戲中使用

| 方式 | 效果 |
|---|---|
| 把 Mod 放進使用者資料夾的 `mods/` | 下次啟動時，開啟的 Mod 就會使用：下載來的 `.mc2mod` 打包檔直接放進去即可，也可以放 Mod 資料夾 |
| 遊戲目錄下的 `mods/` 資料夾 | 也會讀；和使用者資料夾的 Mod 同 id 時，以使用者資料夾的為準 |
| `./mc2 -mods <資料夾>` | 只使用指定資料夾中啟用的 Mod（資料夾和打包檔都可以） |
| `./mc2 -mods <資料夾> -modpack <modpack.ini>` | 只啟用 Modpack 列出的 Mod |

使用者資料夾就是存檔所在的資料夾：Windows 是 `%APPDATA%\MechCommander2`，Linux 是 `~/.local/share/MechCommander2`，macOS 是 `~/Library/Application Support/MechCommander2`。遊戲啟動時會在裡面建立 `mods/`。

**選項 > Mod 管理**列出已安裝的 Mod，每個都有勾選框（名稱、版本、作者、說明，不能用的會寫出原因）。勾選需要其他 Mod 的 Mod 時，會一起勾選它需要的；取消勾選時，需要它的 Mod 也會一起取消。按「套用」會詢問是否重新啟動遊戲：選「是」就儲存並重啟，選「否」回到分頁，勾選保持不變。勾選和已儲存的設定不同時離開選項（「接受」或「取消」），會先詢問：「返回」，或「放棄變更」。用 `-mods`／`-modpack` 指定的 Mod 不能在這裡修改；任務中也不能使用這個分頁。聯機的規則見下一節。

哪些 Mod 開啟記在同一處的 `mods.cfg`（`id = on` / `off`）；沒有記錄的 Mod 依它 `mod.ini` 的 `enabled`。不能使用的 Mod（打包檔損壞或不安全、缺少依賴、互相衝突）會列出原因並略過，遊戲照常啟動。用 `-mods` 或 `-modpack` 時完全照指定的使用，有問題就停止。

啟用時，遊戲啟動會在 stderr 印出 `MODS:` 開頭的載入順序與檔案覆蓋清單。

### 聯機：客端部分和權威部分

Mod 的檔案依遊戲路徑自動分成兩部分（`mod.ini` 不用設定）：

- **客端部分**：只影響玩家看到、聽到的東西——貼圖和介面圖（`data/art` 的圖片和版面、`data/textures`）、模型和動畫（`data/tgl` 的 `.tgl/.ase/.agl` 和貼圖）、音效和音樂（`data/sound`，包含裡面的 `.pak`）、影片、字型（`assets/`、`data/fonts`）、著色器、特效、鏡頭、徽章和 `localization/` 文字。
- **權威部分**：會改變遊戲結果——`data/objects`（單位和武器資料）、任務、地圖和地形、戰役、任何位置的 ABL 腳本、`data/art` 裡的資料表（`buildings.csv`）、模型設定（`data/tgl/*.ini`），以及規則認不出的所有檔案（寧可嚴格）。`.fst` 封包依裡面的檔案判斷，`.pak` 依它本身的路徑。

聯機時只有權威部分必須一致。主機權威部分不同的房間在列表標示「（遊戲 Mod 不同）」；仍然可以加入，聊天欄會寫出主機和你的遊戲 Mod，所有玩家都會看到誰不同，在大家一致前主機不能開始遊戲（按「開始」會說明原因）。只有客端部分的 Mod 完全不受影響，每個玩家用自己的。`mc2mod validate` 列出每個檔案的分類和原因，`mc2mod list` 顯示數量，Mod Studio 在每個檔案前標示 [客端] 或 [權威]。單機不受影響。

### Mod 打包檔（.mc2mod）

打包檔是只裝一個 Mod 的 zip：`<id>/mod.ini` 和 `<id>/content/...`（`mc2mod package` 和 Mod Studio 都這樣打包），或 `mod.ini`、`content/` 直接放在最上層。遊戲不會把它解壓到 mods 資料夾：先檢查，再解到使用者資料夾的 `mods-cache/`，檔案有變才重解。下列情況會拒絕使用並列出原因：不是能讀的 zip、有加密的檔案、檔名會跑出 Mod 資料夾（`..`、絕對路徑、磁碟代號、反斜線）、檔名只差大小寫、有多個 `mod.ini`、解出來比標示的大小還大、總大小超過 2 GB。同一個資料夾裡，Mod 資料夾和打包檔同 id 時用資料夾的，方便製作者在已安裝打包檔的情況下測試自己的資料夾。

## 製作工具

建立、檢查、打包 Mod 的命令列工具 `mc2mod`、視覺化工具 Mod Studio、貼圖／模型／字型／音效／著色器的格式轉換，以及用 Blender 等外部軟體修改的實測流程，見 [Mod 製作工具](modding-tools.md)。

## 程式介面

- `GameOS/gameos/mods/mod_system.h`（命名空間 `mc2mod`）：`Version` / `VersionReq`、`ModManifest`、`ModpackManifest`、
  `ModRegistry`、`resolveLoadOrder()`、`Overlay`（虛擬檔案系統）、`describe()`、`createModSkeleton()`、`validateMod()`。
  不依賴遊戲其他部分，可給工具或其他程式使用。
- `GameOS/gameos/mods/gos_mods.h`：遊戲端介面 `gos_ModsInit()`、`gos_ModResolvePath()`、`gos_ModsShutdown()`。
  `mclib/file.cpp` 的 `File::open()` 與 `fileExists()` 在讀檔前會先問覆蓋層，因此所有透過遊戲檔案層讀取的資料都能被 Mod 取代。

## 範例

`examples/mods/` 有兩個範例 Mod，都替換主選單的背景貼圖 `data/art/mcl_mm_1.tga`（原檔在 `art.fst` 內）：
`red_main_menu`（紅）與 `blue_main_menu`（藍，`priority = 5`）。兩者同時啟用時藍色勝出；
`examples/modpacks/red_menu_pack` 以 `[priority]` 覆寫，讓紅色勝出。

```bash
./mc2 -mods ../examples/mods
```

```bash
./mc2 -mods ../examples/mods -modpack ../examples/modpacks/red_menu_pack/modpack.ini
```

## Mod 入門範本

遊戲附了一個範例 Mod「**Mod 入門範本**」（英文 Mod Starter Kit；遊戲資料夾的 `mods/starter_kit.mc2mod`，代號 `starter_kit`，預設不啟用）。每一類修改各有一個小而明顯的例子，`guide/` 資料夾逐項說明改了哪個檔、怎麼改、怎麼看效果：

| 例子 | 檔案 | 看到什麼 |
|---|---|---|
| 貼圖 | `data/art/mcl_mm_1.tga` | 主選單下方出現「MOD STARTER KIT」字樣 |
| 文字 | `localization/en`、`zh-TW/strings.txt` | 百科全書按鈕顯示 "ENCYCLOPEDIA (MOD)"／「百科全書（Mod）」 |
| 單位數值 | `data/objects/compbas.csv` | 機甲實驗室裡 ER Laser 傷害 2.5 → 9.9（下方說明是文字，也一起改） |
| 音樂 | `data/sound/music27.wav` | 主選單音樂換成一段短旋律 |
| 封包檔 | `data/sound/support.pak` | 第 0 個封包（支援音效）換成嗶聲 |
| 字型 | `assets/graphics/agencyfb17.*` | 主選單按鈕變粗體（英文；繁中用語言包的字型） |

試玩：選項 → Mod 分頁 → 勾選「Mod Starter Kit」→ 套用並重啟。拿來學：在 Mod Studio 選「新增 Mod」→「複製『Mod 入門範本』」，得到一個屬於自己的 Mod（新代號、已啟用）可以直接改。原始檔在 `examples/mods/starter_kit/`；`scripts/make_starter_kit.py <遊戲資料夾>` 從原版遊戲檔重新做出它改過的檔案，`scripts/prepare_game_dir.sh` 把它打包進遊戲資料夾。因為改了數值，它屬於會影響遊戲的 Mod：區網對戰時每個玩家都要有。

## 測試

| 測試 | 內容 |
|---|---|
| `unit_mods` | 18 個案例：版本與版本要求、INI 解析、manifest 錯誤回報、Modpack、依賴排序、自動帶入依賴、缺少依賴 / 版本不符 / 循環 / 衝突、選用依賴、覆蓋層與大小寫、骨架與檢查、遊戲端掛勾 |
| `tool_mc2mod` | 以 `mc2mod` 走完整個製作流程（建立 → 加內容 → 檢查 → 加依賴 → 解析 → 查詢 → 錯誤的 Modpack），並檢查範例 |
| `tool_mc2mod`、`tool_modstudio`（入門範本） | 範本有效、每個例子都在；`new-from` 和 Mod Studio 的 `--new-from-kit` 做出可用的複本 |
| 流程 `starter_kit`、`starter_kit_stats`、`starter_kit_off` | 啟用範本（`mods.cfg`）時六個檔案都被開啟（`MC2_TEST_MOD_FILES`）、兩種語言都顯示它的文字、機甲實驗室顯示 9.9；裝了但未啟用時完全不使用 |
| 截圖比對 `main_menu_mods` / `main_menu_modpack` | 實際啟動遊戲載入範例 Mod 與 Modpack，確認畫面上的貼圖分別被換成藍色與紅色 |
