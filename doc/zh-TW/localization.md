# 語言包與繁體中文

[English](../en/localization.md) ｜ [開發說明](DEVELOPMENT.md)

目前涵蓋主選單、設定、存讀檔、任務選擇、戰前部署、戰鬥指令、結算、百科介面、多人房間及更新提示。涵蓋原版戰役、訓練及多人地圖的簡報與目標，也收錄百科歷史、人物、機甲、載具、裝備與建築內文，以及戰場物件名稱。

## 語言包

語言是資料，不寫在程式裡。英文內建在遊戲裡（資源庫的字串表、原版字型），其他語言各是原始碼樹裡的一個資料夾 `localization/<語言代碼>/`：

| 檔案 | 內容 |
|---|---|
| `language.ini` | `[language]`：`code`（必須和資料夾同名，只能有英數和 `-`）、`name`（用該語言寫的名稱）、`english_name`。`[ui]`：這個語言專用的版面設定，例如 `main_menu_help_font`（主選單右側說明改用的字型）。`[build]`：產生字型用的 `font`（字型檔名）和 `font_index`（字型集合裡的第幾個） |
| `strings.txt` | 每行「資源 ID、Tab、UTF-8 譯文」，只列有翻譯的條目，沒列的顯示英文 |
| `glossary.md` | 選用：譯名表 |

遊戲啟動時列出遊戲目錄裡所有含 `language.ini` 和 `strings.tsv` 的語言包（`GameOS/include/gos_language.h`），「Options → Gameplay」的語言按鈕在它們之間切換。程式裡沒有任何語言代碼，所以新增語言不必改程式、工具、測試或 CI。

### 新增一種語言

1. 建立 `localization/<代碼>/language.ini`（照 `zh-TW` 的寫法）和 `strings.txt`。
2. `python3 scripts/check_translations.py <代碼>` 檢查（ctest 的 `translations` 會檢查所有語言）。
3. 在 `[build]` 寫上涵蓋這個語言文字的字型檔名；CI 要先安裝那個字型的套件。
4. `python3 scripts/build_language_pack.py game --all` 產生遊戲用的語言包。

自動測試會把遊戲目錄裡的語言包輪流分給需要翻譯的測試項目（`scripts/run_e2e.py`），所以語言變多，測試項目和時間不會跟著變多；每個語言包的靜態檢查在 ctest 裡，不需要執行遊戲。

## 準備

從 `dev` 建置的測試版已附譯文與字型，可直接啟用。從原始碼本機建置時，依下列步驟產生補丁。

1. 建置遊戲並準備獨立的遊戲目錄，步驟見[開發說明](DEVELOPMENT.md)。使用既有 Windows 測試版當作資料來源時，請在測試版的獨立副本中換上本機編譯的 `mc2.exe` 與 `mc2res_64.dll`。
2. 安裝 Python 的 Pillow，並準備 Noto Sans TC 的 OTF 或 TTF 字型。Noto Sans TC 採 SIL Open Font License 1.1。預覽由使用者提供字型檔。
3. 在原始碼目錄執行下列指令。工具讀取遊戲目錄內的原版點陣字型，在遊戲目錄的 `localization/zh-TW/` 產生 `language.ini`、翻譯（`strings.tsv`）及字型。每個字型另有一份兩倍大的 `<字型>.x2.glyph`／`.bmp`（8 位元灰階）：視窗是 800×600 的 1.5 倍以上時，遊戲改用它畫字，版面不變、字比較細緻（log 印 `[font] big glyphs: <字型>`）。

```sh
python3 -m pip install Pillow
python3 scripts/build_language_pack.py game zh-TW /path/to/NotoSansTC-Regular.otf
```

裝了 Linux 的 Noto Sans CJK（`fonts-noto-cjk`）時，`--all` 依各語言 `language.ini` 的 `[build]` 找字型，一次產生全部語言包：

```sh
python3 scripts/build_language_pack.py game --all
```

## 檢查譯文

修改任何語言的 `strings.txt` 後，可先執行 `python3 scripts/check_translations.py`（不需字型或 Pillow，預設檢查所有語言包）。它檢查 `language.ini`、名稱是否存在、有沒有重複、`%d`、`%s` 等佔位符是否和英文一致，以及原文是檔名的字串是否仍是 ASCII 檔名。ctest 的 `translations` 跑的也是它，所以 CI 每次推送都會檢查。

其他自動檢查（CI 每次都跑，見[測試說明](dev/testing.md)）：

- **字型涵蓋**：`build_language_pack.py` 產生字型時，翻譯用到的每一個字都要在來源字型裡，缺字就停下來並列出那個字（`Missing glyph ...`），語言包不會產生。
- **文字溢出**：翻譯版的流程、聯機測試裡，翻譯文字放不進它的文字區域（一個字比區域寬，或換行後的行數超過區域高度）時，遊戲記 `[l10n] text overflow: "<文字>" needs <寬>x<高>, region <寬>x<高>`，測試失敗。改短譯文或在適當的地方換行即可。英文和還沒翻譯的文字維持原版排版，不檢查。
- **截圖**：主選單、整備、任務簡報、任務中 HUD 等 11 個畫面和 `tests/golden/l10n/<代碼>/` 的基準圖比對。改了這些畫面上的譯文後，用 `scripts/run_screenshot_tests.py game shots --language <代碼> --update` 更新基準圖，看過新圖再提交。

## 切換語言

開啟主選單的「Options → Gameplay」，按「LANGUAGE: English」切換到想要的語言後按「Accept」，選擇立即重新啟動。按鈕上目前使用的語言顯示它自己的名稱，其他語言顯示英文名稱（目前的字型不一定有那個語言的字）。設定會存在存檔目錄的 `language.cfg`（內容是語言代碼）。

尚未儲存語言選擇時，也可以用環境變數 `MC2_LANGUAGE=<語言代碼>` 啟動。

Linux，從遊戲目錄啟動。

```sh
cd game
MC2_LANGUAGE=zh-TW timeout 120 ./mc2
```

Windows PowerShell，從含有 `mc2.exe` 的遊戲目錄啟動。

```powershell
$env:MC2_LANGUAGE = 'zh-TW'
.\mc2.exe
```

尚未儲存遊戲內的語言選擇時，移除 `MC2_LANGUAGE` 並重啟即可回到英文。PowerShell 可用 `Remove-Item Env:MC2_LANGUAGE`。

## 編輯翻譯

`localization/zh-TW/strings.txt` 每行使用資源 ID、Tab 和 UTF-8 譯文。用 `\n` 表示換行。保留原文的格式參數（如 `%s` 和 `%ld`）及排列順序，產生工具會比對這些參數。修改後重新執行產生工具，讓字型包含新增的字。用詞參考[繁中譯名](../../localization/zh-TW/glossary.md)。

補丁的字型使用單頁貼圖，字數上限由工具依字型尺寸檢查。機甲與載具型號、駕駛員呼號、玩家輸入、影片配音及原版圖片內的文字沿用原文。第三方地圖或 MOD 的文字使用各自的資源。輸入框（名稱、聯機聊天）可以用系統的輸入法打中文。
