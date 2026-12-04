# 6. Font / 字型

**Changed / 改了什麼**: `assets/graphics/agencyfb17.bmp` (the main menu buttons' font) has bold glyphs: every glyph pixel also covers the pixel to its right, so the button text looks heavier. `agencyfb17.glyph` (the metrics) stays as it is. 主選單按鈕的字型 `assets/graphics/agencyfb17.bmp` 改成粗體字圖（每個字的筆畫往右多一個像素），按鈕文字變粗；字距表 `agencyfb17.glyph` 不變。

**How / 怎麼改**: a font is two files with the same name: `.glyph` (where each character is and how wide it is) and `.bmp` (the character pictures). Replace both together. Mod Studio: select the font, then make a new one from a TTF/OTF file or add characters to the original. Command line: `mc2mod font bake`, `mc2mod font extend`, `mc2mod font preview`. 字型是兩個同名檔：`.glyph`（每個字在哪、多寬）和 `.bmp`（字圖），要一起換。在 Mod Studio 選字型，可以用 TTF/OTF 做新字型或在原字型加字。

In Traditional Chinese the game uses the language pack's fonts (`localization/zh-TW/fonts/`); a mod changes them at that path. 繁中版使用語言包的字型（`localization/zh-TW/fonts/`），Mod 要改的是那個路徑的檔案。

**Check / 怎麼測**: turn the mod on and restart in English; the main menu button text is bold. 啟用 Mod 並用英文重啟，主選單按鈕文字是粗體。
