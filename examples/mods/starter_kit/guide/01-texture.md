# 1. Texture / 貼圖

**Changed / 改了什麼**: `data/art/mcl_mm_1.tga`, one piece of the main menu art, now carries a "MOD STARTER KIT" stamp. 主選單背景的一塊 `data/art/mcl_mm_1.tga` 加上「MOD STARTER KIT」字樣。

**How / 怎麼改**
1. Mod Studio: Game files, search `mcl_mm_1`, Add to mod, Export PNG. 在 Mod Studio 的「遊戲檔案」搜尋 `mcl_mm_1`，按「加入 Mod」，再「匯出 PNG」。
2. Edit the PNG in GIMP, Krita or Photoshop; keep the size (256 x 256) and the transparency. 用繪圖軟體修改，尺寸（256 x 256）和透明度不要變。
3. Import it back (or drop it on the window). 匯入回來（或拖到視窗上）。The studio converts it to the original TGA layout. 工具會轉回原本的 TGA 格式。

Command line / 命令列: `mc2mod fst extract <game> data/art/mcl_mm_1.tga orig.tga`, `mc2mod texture export orig.tga a.png`, edit, `mc2mod texture import a.png content/data/art/mcl_mm_1.tga --like orig.tga`.

**Check / 怎麼測**: turn the mod on and restart; the stamp is at the bottom of the top-left part of the main menu. 啟用 Mod 並重啟，主選單左上那一塊的下方有字樣。
