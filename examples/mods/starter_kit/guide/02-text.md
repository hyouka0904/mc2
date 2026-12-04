# 2. Text / 文字

**Changed / 改了什麼**: the main menu button ENCYCLOPEDIA reads "ENCYCLOPEDIA (MOD)" in English and 「百科全書（Mod）」 in Traditional Chinese. 主選單的「百科全書」按鈕，英文顯示 "ENCYCLOPEDIA (MOD)"，繁中顯示「百科全書（Mod）」。

**How / 怎麼改**: `content/localization/<language>/strings.txt` lists only the texts the mod changes, one per line: the name, one tab, the text (`\n` is a line break, `#` starts a comment). `en` is English; other languages use their code (`zh-TW`) and are changed on their own. 每行一條要改的文字：名稱、一個 Tab、文字（`\n` 換行，`#` 開頭是註解）。`en` 是英文，其他語言用代碼（`zh-TW`），各語言分開改。

```
IDS_MM_ENCYCLOPEDIA	ENCYCLOPEDIA (MOD)
```

Find names in Mod Studio's Game text tab: search the shown text, pick it, change it, Save into the mod. 在 Mod Studio 的「遊戲文字」分頁搜尋畫面上的字，選它、修改、「存入 Mod」。

**Rules / 規則**: keep printf placeholders (`%d`, `%s`) the same and in the same order, and never turn a font name such as `AgencyFB17.d3f` into other text; the game skips such lines and writes `[mods] text skipped:` to its log. `mc2mod check` reports them too. printf 佔位符要和原文相同、順序相同，字型檔名不能改成別的文字；遊戲會略過這種行並在 log 寫 `[mods] text skipped:`，`mc2mod check` 也會列出。

**Check / 怎麼測**: turn the mod on and restart; look at the button in English and in 繁體中文 (Options, language). 啟用 Mod 並重啟，分別在英文和繁中（選項的語言）看這個按鈕。
