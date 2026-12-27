# Mod Starter Kit / Mod 入門範本

A sample mod that ships with the game, off by default. Each file in `content/` is one small, visible example of a kind of change. Turn it on in Options > Mods (restart), look for the changes, then open it in Mod Studio and change it into your own mod.

隨遊戲附上的範例 Mod，預設不啟用。`content/` 裡每個檔都是一種修改的小例子，而且看得到效果。在「選項 > Mod 管理」勾選並重啟，找找看哪裡變了；再用 Mod Studio 打開，改成你自己的 Mod。

| # | Example / 例子 | File / 檔案 | Guide / 說明 |
|---|---|---|---|
| 1 | Texture / 貼圖 | `content/data/art/mcl_mm_1.tga` | [01-texture.md](01-texture.md) |
| 2 | Text / 文字 | `content/localization/en/strings.txt`, `zh-TW/strings.txt` | [02-text.md](02-text.md) |
| 3 | Unit stats / 單位數值 | `content/data/objects/compbas.csv` | [03-stats.md](03-stats.md) |
| 4 | Sound / 音效 | `content/data/sound/music27.wav` | [04-sound.md](04-sound.md) |
| 5 | Packet file / 封包 | `content/data/sound/support.pak` | [05-pak.md](05-pak.md) |
| 6 | Font / 字型 | `content/assets/graphics/agencyfb17.bmp`, `.glyph` | [06-font.md](06-font.md) |

Files under `content/` replace the game file with the same path (case does not matter). `mod.ini` names the mod; `enabled = false` keeps it off until the player turns it on. The full rules are in `doc/en/modding.md` of the source (Traditional Chinese: `doc/zh-TW/modding.md`). `scripts/make_starter_kit.py` makes files 1, 3, 4, 5 and 6 from the original game files.

`content/` 底下的檔案會取代遊戲裡相同路徑的檔案（不分大小寫）。`mod.ini` 寫 Mod 的名稱；`enabled = false` 讓它在玩家勾選前不啟用。完整規則在原始碼的 `doc/zh-TW/modding.md`。第 1、3、4、5、6 個檔案由 `scripts/make_starter_kit.py` 從原版遊戲檔產生。
