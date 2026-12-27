# Mod 製作工具

[English](../en/modding-tools.md) ｜ [回到 Mod 說明](modding.md)

命令列工具 `mc2mod`、視覺化工具 Mod Studio（`mc2modstudio`）、格式轉換，以及用 Blender 等外部軟體修改模型和特效的流程。Mod 的結構、載入順序和在遊戲中使用見 [Mod 說明](modding.md)。

## 製作工具 mc2mod

建置後位於 `build/out/tools/mc2mod/mc2mod`：

```bash
mc2mod new mods laser_rebalance "Laser Rebalance"
```

```bash
mc2mod validate mods/laser_rebalance
```

```bash
mc2mod list mods
```

```bash
mc2mod resolve mods --pack packs/hardcore/modpack.ini
```

```bash
mc2mod which mods data/objects/pilots.csv
```

```bash
mc2mod new-pack packs/hardcore/modpack.ini hardcore laser_rebalance=^1.2 core_tweaks
```

| 指令 | 說明 |
|---|---|
| `new` | 建立 Mod 骨架（`mod.ini`、`content/data/...`、README） |
| `new-from` | 複製一個 Mod（資料夾或 `.mc2mod`）成為有自己代號的新 Mod，例如 [Mod 入門範本](modding.md#mod-入門範本)：`mc2mod new-from mods <遊戲>/mods/starter_kit.mc2mod my_mod "My Mod"` |
| `validate` | 檢查 manifest、`content/` 是否為空、是否有只差大小寫的檔名 |
| `list` | 列出已安裝的 Mod |
| `resolve` | 顯示載入順序、被多個 Mod 提供的檔案與所有錯誤（有錯誤時結束碼為 1） |
| `which` | 查詢某個遊戲檔案最終由哪個 Mod 提供、覆蓋了誰 |
| `new-pack` | 產生 Modpack manifest |

## 視覺化製作工具 mc2modstudio

`mc2modstudio`（Mod Studio）和遊戲一起安裝：Windows 安裝程式勾選「Mod Studio」，zip、Linux 壓縮檔和 macOS 都直接附上。不用命令列就能建立、修改和打包 Mod。

| 平台 | 怎麼開 |
|---|---|
| Windows | 開始選單「MechCommander 2 Mod Studio」，或遊戲資料夾的 `mc2modstudio.exe` |
| Linux 壓縮檔 | 解壓後的 `./mc2modstudio` |
| Linux AppImage | `MechCommander2-…AppImage --modstudio` |
| macOS | dmg 裡的「MechCommander 2 Mod Studio」，放在 `MechCommander 2.app` 旁邊或「應用程式」 |
| 自己建置 | `build/out/tools/mc2modstudio/mc2modstudio --game <遊戲資料夾>` |

畫面分成四塊：

- **左邊：Mod**。建立（空白，或複製 [Mod 入門範本](modding.md#mod-入門範本)）或選擇 Mod，用表單編輯 `mod.ini`（名稱、版本、需要的 Mod、衝突）。存檔前會檢查代號、版本格式，以及需要的 Mod 是否已安裝、版本是否符合。下方列出 Mod 裡的檔案，按「用這個 Mod 啟動遊戲」會只開這個 Mod（和它需要的 Mod）啟動遊戲。
- **中間：遊戲檔案**。列出遊戲資料夾和 `.fst` 封存檔裡的所有檔案，可以搜尋、依類型篩選。綠色的是 Mod 已經取代或新增的檔案。
- **中間的「遊戲文字」分頁**。依上方選的語言（英文、已安裝的語言包和 Mod 新增的語言），列出遊戲每一條文字的英文原文、遊戲譯文和 Mod 版本，可以搜尋名稱和文字。選一條修改，按「存入 Mod」寫進 `localization/<語言>/strings.txt`；輸入框下方即時顯示遊戲能不能用（佔位符、字型檔名），不能用時不准存。「改回遊戲原文」會移除 Mod 的版本。
- **中間的「特效」分頁**。列出所有武器和爆炸特效以及使用它的武器，右邊播放預覽（暫停、時間、背景、飛行速度）。可以匯出成資料夾修改（預覽會跟著更新）、用連續圖片製作新特效，以及設定每種武器的特效、光束和彈體（見[武器特效](#武器特效)）。
- **右邊：選取的檔案**。按「加入 Mod」複製到 `content/` 的正確位置，再依類型修改：

| 類型 | 能做的事 |
|---|---|
| 貼圖、介面圖片（`.tga`、地形 `.txm`、`.bmp`） | 原版和 Mod 版並排預覽、縮放；匯出 PNG、TGA、PSD 或 BMP，用 GIMP、Photoshop、Krita 修改後匯入 PNG、PSD、TGA、JPEG、WebP、DDS、GIF 或 BMP（也可以拖進視窗）。遊戲不能用的尺寸會自動調整並提示，會檢查透明度，並沿用原檔的 TGA 格式 |
| 模型（`.tgl`） | 3D 預覽（拖曳旋轉、滾輪縮放、貼圖、線框、節點），可直接播放它的動畫，列出部位；可匯出 glTF、GLB、FBX、OBJ、Collada，匯入以上格式和 3DS、X、PLY、STL。部位名稱不同或有疑慮時，會先顯示匯入結果：列出原模型的部位讓你從檔案裡選對應的部位，並可一鍵調整大小、轉向、補上缺少的部位 |
| 動畫（`.agl`） | 在對應的模型上播放，可拖格數；連同模型匯出 glTF、GLB 或 FBX，改完匯入 |
| 文字資料（`.fit`、`.csv`、`.abl`、`strings`） | 直接編輯，存入 Mod。FIT 會指出不像「型別 名稱 = 值」的行；CSV 會比對每行欄數和原檔；ABL 會檢查區塊開頭和結尾數量 |
| 字型（`.glyph`、`.bmp`） | 用遊戲的畫法預覽範例文字；用 TTF/OTF 產生新字型，或把額外的字（例如遊戲字串裡的所有中文）加進原字型 |
| 音效（`.wav`） | 播放原版和 Mod 版；匯入 WAV、OGG、MP3、FLAC，自動轉成和原檔相同聲道、取樣率的 16 位元 WAV |
| 著色器（`shaders/*.vert`、`*.frag`） | 編輯原始碼，按「儲存並編譯著色器」在工具內產生完整的 `shaders/compiled`（SPIR-V、Metal），錯誤顯示在下方。`-renderer gl` 直接用原始碼 |
| 封包（`.pak`） | 拆開成檔案，替換後重包進 Mod |

- **下方：訊息**。檢查結果、錯誤和警告。

選單「Mod」有：檢查、編譯著色器、打包（.mc2mod）、開啟 Mod 資料夾、啟動遊戲。設定（遊戲資料夾、Mod 資料夾、語言）存在使用者資料夾的 `modstudio.json`；預設 Mod 資料夾是使用者資料夾的 `mods/`。介面有繁中和英文，跟著系統的第一個語言：中文顯示繁中，其他語言一律英文。選單「Language / 語言」可以固定用其中一種，或選「跟隨系統」；`--lang auto|en|zh-TW` 只影響這一次啟動。中文需要系統有中文字型（Windows 的微軟正黑體、macOS 的蘋方、Linux 的 Noto Sans CJK）。

### 版本和更新

工具和遊戲用同一份程式碼建置，版本號相同。工具開啟時：

- 比對遊戲資料夾裡的遊戲版本，不同時在上方提醒（讀檔和檢查結果可能和遊戲實際行為不同）。
- 用和遊戲相同的設定（包括「接收測試版」）檢查 GitHub 有沒有新版。有新版時顯示通知，按「開啟遊戲」在遊戲主選單更新，遊戲和工具會一起更新。
- 分塊更新時，工具是一個「選用部分」：只有已經裝了工具的安裝才會更新它，沒裝的不會被加上。

### 授權

原版遊戲的資料使用 Microsoft 的共享原始碼授權（`EULA.txt`）：可以修改和散布衍生作品，但美術素材只能用於非商業用途，也不包含商標權。打包時，工具會自動附上遊戲的 `EULA.txt`。分享含原版素材（或由原版素材修改而來）的 Mod 時，請保留這份授權，不要用於商業用途。

## 格式轉換指令

`mc2mod` 也提供和工具相同的轉換功能，適合批次處理或自動化：

| 指令 | 說明 |
|---|---|
| `mc2mod check <mod> [mods]` | 檢查 manifest、檔案和需要的 Mod |
| `mc2mod add <遊戲> <mod> <遊戲路徑>...` | 把遊戲檔案（包括封存檔裡的）複製進 Mod |
| `mc2mod package <mod> <out.mc2mod> --game <遊戲>` | 打包成 Mod 打包檔，附上 EULA |
| `mc2mod install <檔案.mc2mod> <mods>` | 檢查打包檔並複製到 mods 資料夾 |
| `mc2mod fst list\|extract` | 列出或取出遊戲檔案 |
| `mc2mod texture export\|import` | `.tga`、`.txm`、`.bmp` 轉成 PNG、TGA、PSD、BMP，常見圖片格式都能轉回；`--like <原檔>` 沿用原檔格式，尺寸會自動調整（`--keep-size` 則直接拒絕） |
| `mc2mod texture export-dir\|import-dir` | 整個資料夾一次轉換 |
| `mc2mod model info\|formats\|export\|import` | `.tgl` 和 glTF、GLB、FBX、OBJ、DAE 互轉（另可匯入 3DS、X、PLY、STL）；`--game <遊戲> --as data/tgl/<名稱>.tgl` 直接寫進 Mod |
| `mc2mod anim info\|export\|import` | `.agl` 和帶動畫的 glTF、GLB、FBX（含對應模型）互轉 |
| `mc2mod fx list\|export\|import\|curves\|sequence\|weapons\|weapon\|unpack\|pack` | 武器特效和爆炸，見[武器特效](#武器特效) |
| `mc2mod font bake\|extend\|preview` | 用 TTF/OTF 產生字型、把字加進原字型、輸出預覽圖 |
| `mc2mod sound convert\|info` | 轉成遊戲用的 WAV；`--like <原檔>` 沿用原檔的聲道和取樣率 |
| `mc2mod pak unpack\|pack` | 拆開、重包 `.pak` |
| `mc2mod shaders build <mod> --game <遊戲>` | 編譯 Mod 的 `shaders/compiled` |

```bash
mc2mod model export data/tgl/atlas.tgl out --game ~/MechCommander2
```

```bash
mc2mod model import out/atlas.glb mods/my_atlas --game ~/MechCommander2 --as data/tgl/atlas.tgl
```

### 格式說明

- **貼圖**：遊戲的 TGA 是未壓縮的 24 位元、32 位元或 8 位元灰階，左下或左上起點。轉換會保留原檔的這些設定和附加欄位，所以沒修改的圖轉回去會和原檔完全相同。`.txm` 是 zlib 壓縮的 64×64 BGRA 地形方塊，尺寸不能改。
- **模型**：`.tgl` 是部位（節點）的清單：每個部位有中心點、上層部位、頂點、三角形和貼圖編號。轉成 glTF 時 Z 軸反向（Blender 裡面向 +Z），每個部位是一個 glTF 節點，名稱不變。glTF 存不下的資料（精確中心點、繪製旗標、面法線、頂點編號）放在 `extras` 和 `_MC2_VERTEX` 屬性，沒修改的模型轉回去和原檔完全相同（全部 2030 個遊戲模型都驗證過）。部位的角點和原模型相同時，匯入會補回格式或軟體弄丟的資料，所以沒修改的模型經過 FBX、OBJ、Collada 或 Blender 轉回來也完全相同；修改過的部位則重新計算。部位名稱要保留：武器（`weapon_*`）、特效（`smoke_*`、`jumpjet_*`、`dust_*`）、損毀點和動畫（`.agl`）都靠名稱找部位；名稱不同的模型在匯入時對應。
- **動畫**：`.agl` 記錄每個會動的部位每一格的旋轉（部分部位還有位置），每秒 30 格，遊戲只顯示整格。匯入時用這個速度取樣，沒改的地方保留原值（697 個有內容的遊戲動畫都驗證過）。
- **`.ase` 檔**：遊戲在磁碟上有 `.ase` 時，每次啟動都會重新解析並試著把 `.tgl` 存進遊戲資料夾，所以 Mod 應該放轉換好的 `.tgl`，不要放 `.ase`（檢查會提醒）。
- **字型**：`.glyph` 是字元尺寸表，`.bmp` 是字元圖，遊戲用紅色通道當遮罩。中文等額外的字放在 `MCU1` 表裡；「加進原字型」會保留原本的字母位置，跟繁中補丁的做法相同。
- **音效**：遊戲播放 PCM 或 MS-ADPCM 的 WAV。轉換後是 16 位元 PCM，聲道和取樣率跟被取代的檔案相同。
- **著色器**：Mod 的 `shaders/compiled` 必須完整（`shaders.txt` 列出所有程式），所以工具會用「Mod 的原始碼優先、其餘用遊戲的」編譯全部程式。不要附 `dxil/`。


## 用外部軟體修改

以下流程都實際跑過：改完放進 Mod，用 `-mods` 開任務，遊戲裡看得到改變。

### 模型

1. 匯出（這裡給 Blender 用；`mc2mod model formats` 會列出格式）：
   ```bash
   mc2mod model export data/tgl/bushwacker.tgl out --format glb --game <遊戲>
   ```
2. 修改：移動、縮放、改形狀、換貼圖都可以。部位名稱不要改（武器、特效、損毀點、動畫都靠名稱找部位），也不要加動畫。
3. 從軟體匯出（設定見下表），匯入 Mod：
   ```bash
   mc2mod model import bushwacker.glb mods/my_mod --game <遊戲> --as data/tgl/bushwacker.tgl
   ```
   ```bash
   mc2mod check mods/my_mod
   ```
   改過的貼圖會一起寫進 Mod。遊戲在遠處改畫較簡單的模型（`bushwackerl1.tgl`），影子也另有一個模型；匯入時會一起替換，否則只有拉近才看得到改變（`--only-this` 不替換；你自己改過的會保留）。
4. 測試：`mc2 -mods mods -mission mc2_01`。

| 軟體 | 格式 | 設定 |
|---|---|---|
| Blender | GLB 或 FBX | glTF：檔案 → 匯出 → glTF 2.0，用預設值。FBX：用預設值 |
| Maya、3ds Max、Cinema 4D、Houdini | FBX | 二進位 FBX，開啟「Embed Media」或把圖片放在旁邊，Y 軸朝上；不能讀 `.ma`、`.mb`、`.max` |
| SketchUp、較舊的軟體 | DAE、OBJ 或 3DS | OBJ、STL、PLY 沒有部位階層：關節和定位點沿用原模型；請用 Y 軸朝上匯出（Blender 的 STL、PLY 預設是 Z） |
| Substance、Photoshop、Krita、GIMP | 貼圖 | PNG、PSD、TGA、JPEG、WebP、DDS；遊戲只讀顏色貼圖（沒有法線、粗糙度貼圖） |

### 用新模型替換原版

新模型的部位可以用任何名稱。在 Mod Studio 選取原模型，按「匯入模型...」：會列出原模型需要的每個部位和用途，自動猜測相似的名稱，其餘由你選。命令列：

```bash
mc2mod model import mymech.fbx mods/my_mod --game <遊戲> --as data/tgl/bushwacker.tgl --map Torso_low=bw_torso --map map.txt --fill-missing --fit --turn 180 --parts
```

- `--map 新名稱=原名稱`（或一行一組的文字檔）指定對應；`--parts` 列出結果。名稱相似的會自動配對（`--no-auto-map` 關閉）。
- `--fill-missing`：檔案裡沒有的武器點、特效點，放在原模型的位置。
- `--fit` 縮放並移到原模型的高度和位置；`--turn` 轉向（遊戲模型在 glTF 面向 +Z，在 Blender 面向 -Y）。用公分做的檔案會自動辨識，不必加。
- `--pivots original` 沿用原模型的關節位置；新部位的中心點不同時，原動畫仍然能用。

### 動畫

```bash
mc2mod anim export data/tgl/bushwackerwalk.agl out --format glb --game <遊戲>
```
```bash
mc2mod anim import bushwackerwalk.glb mods/my_mod --game <遊戲> --as data/tgl/bushwackerwalk.agl
```

檔案裡有模型和動畫。請把場景設成每秒 30 格（Blender：輸出屬性 → 影格率），直接動部位（不要用骨架），並保持長度：腳步聲等事件依格數觸發。檔案裡有多段動畫時用 `--name` 選一段。`--map`、`--fit`、`--turn` 和模型相同；OBJ、Collada 不能帶動畫匯出。

測試：`scripts/run_modkit_test.py`（e2e `modkit`）匯入部位改名、改形狀、不同單位的 Bushwacker、JPEG 貼圖和改過的走路動畫，比對任務截圖；沒改的模型和動畫經 Blender 的 glTF、FBX 轉回來都完全相同。

限制：遊戲沒有蒙皮（每個部位是硬的）；殘骸和斷臂是另外的模型（`…dam.tgl`、`…leftarm.tgl`）；有些模型列了遊戲沒有的第二張貼圖（`bushwackerrgbx.tga`），屬正常。

### 武器特效

特效不是 3D 模型，而是粒子設定（gosFX），全部放在遊戲的 `data/effects/mc2.fx`。Mod 只放自己改的特效，一個特效一個檔案（`data/effects/<名稱>.fx`），遊戲載入時用它取代原本的特效；用新名稱就是新增特效。Mod Studio 的「特效」分頁可以做下面所有事，而且能播放預覽；命令列：

| 要做什麼 | 指令 |
|---|---|
| 找特效 | `mc2mod fx list ppc --game <遊戲>`；`mc2mod fx weapon mods/my_mod PPC --game <遊戲>` 列出武器用的特效 |
| 修改特效 | `fx export PPC_Hit work --game <遊戲>`，修改後 `fx import work mods/my_mod --game <遊戲>` |
| 用試算表改曲線 | `fx curves export work curves.csv`，修改後 `fx curves import curves.csv work` |
| 使用其他軟體做的爆炸 | `fx sequence frames/ mods/my_mod --name My_Boom --fps 30 --height 40 --game <遊戲> --weapon PPC --as hit` |
| 武器的光束、彈體外觀和使用的特效 | `fx weapon mods/my_mod "Medium Laser" MiddleRGB=0x00ff00 BulgeWidth=6 Hit=My_Boom --game <遊戲>` |
| 一次處理全部特效 | `fx unpack all --game <遊戲>`、`fx pack all mc2.fx`（沒修改時和原檔相同） |

**匯出的特效**是一個資料夾：`effect.txt` 裡每個 `[區段]` 是一個部分（第一個是特效本身，其後是閃光、煙、火花等），圖片是 PNG，形狀是 `.glb`。數值可以是數字（`5`）、從頭到尾（`1>0`）、壽命中的幾個點（`keys 0:1 0.5:2 end:0`，時間 0 到 1）或 `poly a b c d`；後面加 `rand 0.5>1.5` 表示每個粒子再乘上一個隨機數。檔案開頭有說明。改過的圖片會變成這個特效專用的新貼圖；加 `--replace-textures` 則連其他使用同一張貼圖的特效一起改。Mod Studio 正在預覽這個資料夾時，存檔後立刻看得到結果。

**連續圖片**（EmberGen、Blender、Houdini、After Effects、Photoshop）：資料夾裡的編號圖片（PNG、TGA、WebP 等），或一張圖集加 `--grid 8x8`。最多 256 張；會合成一張最大 1024 像素的貼圖，所以 64 張時每張剩 128 像素，建議 16 到 64 張。輸出時用透明背景；黑底的火焰加 `--additive`。圖片永遠面向鏡頭，中心在命中點，所以地面爆炸要用 `--up` 往上移（約高度的一半）。當作飛行特效時會跟著彈體轉向。

**武器外觀**是 `data/effects/weapon_<列號>.fit`，只寫改過的設定，所以改中型雷射的 Mod 和改 PPC 的 Mod 可以一起用。顏色是 0xRRGGBB。傷害、速度、射程不在這裡。整張表（`data/objects/effects.csv`）和 `object2.pak` 仍然可以整個替換，但兩個都改它們的 Mod 會互相蓋掉。

限制：每個部分最多 256 張卡片、341 個碎片、128 條尾跡（匯入時會說明）；`mc2mod check` 會擋下遊戲會略過的特效（日誌裡有原因，`[mods] effect file skipped`）。預覽沒有光照和地形，有一種混色（`addkeep`）是近似的。打在地面的特效要在遊戲選項開啟「非武器特效」才看得到。沒有節點式編輯器，也不能讀 Unreal、Unity、PopcornFX、Effekseer 的專案檔：請輸出成圖片。

測試：`scripts/run_fx_test.py`（e2e `fx`）改雷射顏色、改一個特效的顏色和粒子數、在飛彈落點播放連續圖片，分開和三個一起執行，並比對任務截圖。
