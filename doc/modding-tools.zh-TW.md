# Mod 製作工具

[English](modding-tools.md) ｜ [回到 Mod 說明](modding.zh-TW.md)

命令列工具 `mc2mod`、視覺化工具 Mod Studio（`mc2modstudio`）、格式轉換，以及用 Blender 等外部軟體修改模型和特效的流程。Mod 的結構、載入順序和在遊戲中使用見 [Mod 說明](modding.zh-TW.md)。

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
| `new-from` | 複製一個 Mod（資料夾或 `.mc2mod`）成為有自己代號的新 Mod，例如 [Mod 入門範本](modding.zh-TW.md#mod-入門範本)：`mc2mod new-from mods <遊戲>/mods/starter_kit.mc2mod my_mod "My Mod"` |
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

- **左邊：Mod**。建立（空白，或複製 [Mod 入門範本](modding.zh-TW.md#mod-入門範本)）或選擇 Mod，用表單編輯 `mod.ini`（名稱、版本、需要的 Mod、衝突）。存檔前會檢查代號、版本格式，以及需要的 Mod 是否已安裝、版本是否符合。下方列出 Mod 裡的檔案，按「用這個 Mod 啟動遊戲」會只開這個 Mod（和它需要的 Mod）啟動遊戲。
- **中間：遊戲檔案**。列出遊戲資料夾和 `.fst` 封存檔裡的所有檔案，可以搜尋、依類型篩選。綠色的是 Mod 已經取代或新增的檔案。
- **中間的「遊戲文字」分頁**。依上方選的語言（英文、已安裝的語言包和 Mod 新增的語言），列出遊戲每一條文字的英文原文、遊戲譯文和 Mod 版本，可以搜尋名稱和文字。選一條修改，按「存入 Mod」寫進 `localization/<語言>/strings.txt`；輸入框下方即時顯示遊戲能不能用（佔位符、字型檔名），不能用時不准存。「改回遊戲原文」會移除 Mod 的版本。
- **右邊：選取的檔案**。按「加入 Mod」複製到 `content/` 的正確位置，再依類型修改：

| 類型 | 能做的事 |
|---|---|
| 貼圖、介面圖片（`.tga`、地形 `.txm`、`.bmp`） | 原版和 Mod 版並排預覽、縮放；匯出 PNG，用 GIMP、Photoshop、Krita 修改後匯入（也可以拖進視窗）。會檢查尺寸（原圖是 2 的次方就必須是 2 的次方）、透明度，並沿用原檔的 TGA 格式 |
| 模型（`.tgl`） | 3D 預覽（拖曳旋轉、滾輪縮放、貼圖、線框、節點），列出部位；匯出 glTF 給 Blender，改完匯入。匯入時檢查部位名稱、三角形數量和貼圖，並把修改過的貼圖一起轉回 TGA |
| 文字資料（`.fit`、`.csv`、`.abl`、`strings`） | 直接編輯，存入 Mod。FIT 會指出不像「型別 名稱 = 值」的行；CSV 會比對每行欄數和原檔；ABL 會檢查區塊開頭和結尾數量 |
| 字型（`.glyph`、`.bmp`） | 用遊戲的畫法預覽範例文字；用 TTF/OTF 產生新字型，或把額外的字（例如遊戲字串裡的所有中文）加進原字型 |
| 音效（`.wav`） | 播放原版和 Mod 版；匯入 WAV、OGG、MP3、FLAC，自動轉成和原檔相同聲道、取樣率的 16 位元 WAV |
| 著色器（`shaders/*.vert`、`*.frag`） | 編輯原始碼，按「儲存並編譯著色器」在工具內產生完整的 `shaders/compiled`（SPIR-V、Metal），錯誤顯示在下方。`-renderer gl` 直接用原始碼 |
| 封包（`.pak`） | 拆開成檔案，替換後重包進 Mod |

- **下方：訊息**。檢查結果、錯誤和警告。

選單「Mod」有：檢查、編譯著色器、打包（.mc2mod）、開啟 Mod 資料夾、啟動遊戲。設定（遊戲資料夾、Mod 資料夾、語言）存在使用者資料夾的 `modstudio.json`；預設 Mod 資料夾是使用者資料夾的 `mods/`。介面有繁中和英文（「檢視」選單），中文需要系統有中文字型（Windows 的微軟正黑體、macOS 的蘋方、Linux 的 Noto Sans CJK）。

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
| `mc2mod texture export\|import` | `.tga`、`.txm`、`.bmp` 和 PNG 互轉；`--like <原檔>` 沿用原檔格式並檢查尺寸 |
| `mc2mod texture export-dir\|import-dir` | 整個資料夾一次轉換 |
| `mc2mod model info\|export\|import` | `.tgl` 和 glTF / GLB 互轉；`--game <遊戲> --as data/tgl/<名稱>.tgl` 直接寫進 Mod |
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
- **模型**：`.tgl` 是部位（節點）的清單：每個部位有中心點、上層部位、頂點、三角形和貼圖編號。轉成 glTF 時 Z 軸反向（Blender 裡面向 +Z），每個部位是一個 glTF 節點，名稱不變。glTF 存不下的資料（精確中心點、繪製旗標、面法線、頂點編號）放在 `extras` 和 `_MC2_VERTEX` 屬性，沒修改的模型轉回去和原檔完全相同（全部 2030 個遊戲模型都驗證過）。在 Blender 修改後，這些值會重新計算；匯出時建議勾選「Custom Properties」保留 extras。部位名稱要保留：武器（`weapon_*`）、特效（`smoke_*`、`jumpjet_*`、`dust_*`）、損毀點和動畫（`.agl`）都靠名稱找部位。動畫目前不轉換，維持原檔。
- **`.ase` 檔**：遊戲在磁碟上有 `.ase` 時，每次啟動都會重新解析並試著把 `.tgl` 存進遊戲資料夾，所以 Mod 應該放轉換好的 `.tgl`，不要放 `.ase`（檢查會提醒）。
- **字型**：`.glyph` 是字元尺寸表，`.bmp` 是字元圖，遊戲用紅色通道當遮罩。中文等額外的字放在 `MCU1` 表裡；「加進原字型」會保留原本的字母位置，跟繁中補丁的做法相同。
- **音效**：遊戲播放 PCM 或 MS-ADPCM 的 WAV。轉換後是 16 位元 PCM，聲道和取樣率跟被取代的檔案相同。
- **著色器**：Mod 的 `shaders/compiled` 必須完整（`shaders.txt` 列出所有程式），所以工具會用「Mod 的原始碼優先、其餘用遊戲的」編譯全部程式。不要附 `dxil/`。


## 用外部軟體修改

以下流程在 2026-12-27 實際跑過：改完放進 Mod，用 `-mods` 開任務，遊戲裡看得到改變。

### 模型（Blender）

1. 匯出：
   ```bash
   mc2mod model export data/tgl/bushwacker.tgl out --game <遊戲>
   ```
2. 在 Blender 用「檔案 → 匯入 → glTF 2.0」開 `out/bushwacker.gltf`。部位的名稱不要改（武器、特效、損毀點、動畫都靠名稱找部位），可以移動、縮放、改頂點、換貼圖。
3. 「檔案 → 匯出 → glTF 2.0」，GLB 或 glTF 都可以。建議勾選 Custom Properties 保留 extras；沒勾也能匯回，只是中心點、法線等值會重新計算。
4. 匯回 Mod，檢查：
   ```bash
   mc2mod model import bushwacker.glb mods/my_mod --game <遊戲> --as data/tgl/bushwacker.tgl
   ```
   ```bash
   mc2mod check mods/my_mod
   ```
   改過的貼圖會一起寫進 Mod。
5. 測試：`mc2 -mods mods -mission mc2_01`。

實測：Bushwacker 的軀幹和雙手武器在 Blender 放大 1.6 倍、貼圖染紅，第一關兩台 Bushwacker 都變了，Werewolf 不受影響。

限制：只支援 glTF；新模型的部位名稱必須和原本一樣；動畫（`.agl`）不轉換；Atlas、Bushwacker 等另有一張 `…rgbx.tga`，匯出時不會一起轉出來。更多格式和替換整個模型見 `doc/BACKLOG_ZH.md` F16。

### 武器特效

特效不是 3D 模型，粒子設定在 `data/effects/mc2.fx`（gosFX 二進位檔，目前沒有工具能編輯，見 `doc/BACKLOG_ZH.md` F17）。現在能改的有三種：

| 要改什麼 | 檔案 | 做法 |
|---|---|---|
| 特效貼圖（爆炸、火焰、煙、飛彈尾焰、PPC、雷射光束的圖案） | `data/tgl/128/fx*.tga`（14 張） | `mc2mod texture export data/tgl/128/fx_ppc.tga fx_ppc.png --game <遊戲>` 轉成 PNG，用任何繪圖軟體改，再 `texture import --like <原檔>` 轉回 |
| 雷射光束的顏色和粗細 | `data/objects/object2.pak` 裡的光束設定（`MiddleRGB`、`FrontRGB`、`BackRGB`、`BulgeWidth`、`TextureName` 等） | `mc2mod pak unpack` 拆開，用文字編輯器改，再 `pak pack` 打包回去 |
| 哪個武器用哪個特效 | `data/objects/effects.csv` | 直接編輯 |

實測：14 張特效貼圖改成綠色，摧毀機庫的爆炸變綠；12 種雷射改成綠色、寬度 3 倍，光束變粗變綠。

注意：改雷射要替換整個 `object2.pak`（所有物件的資料都在裡面），兩個都改它的 Mod 會互相蓋掉；它也屬於「遊戲部分」，聯機時雙方必須一樣。
