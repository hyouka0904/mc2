# 3. Unit stats / 單位數值

**Changed / 改了什麼**: in `data/objects/compbas.csv` (the component table) the ER Laser (row 143) does 9.9 damage instead of 2.5. 元件表 `data/objects/compbas.csv` 裡 ER Laser（第 143 列）的傷害從 2.5 改成 9.9。

**How / 怎麼改**: Mod Studio: Game files, search `compbas`, Add to mod, edit the text and Save into the mod. The game reads the columns by position: keep the number of commas on every line (the studio warns when a line differs). Column 8 is Damage, 6 is Heat, 10 is the price (RP). 在 Mod Studio 搜尋 `compbas`，加入 Mod 後直接編輯文字再存入。遊戲依位置讀欄位，每行的逗號數量不能變（工具會提醒）。第 8 欄是傷害、第 6 欄是熱量、第 10 欄是價格（RP）。

Other tables: one CSV per 'Mech (`atlas.csv`, `madcat.csv`, ...), `pilots.csv`, `variants.csv`. 其他表：每台機甲一個 CSV（`atlas.csv`、`madcat.csv`⋯）、`pilots.csv`、`variants.csv`。

The help line under the 'Mech lab is a game text, not read from the table: the kit changes `IDS_HELP_COMP143` too (see 02-text.md). 機甲實驗室下方的說明是遊戲文字，不從表格讀：範本也改了 `IDS_HELP_COMP143`（見 02-text.md）。

**Check / 怎麼測**: start a campaign, open the 'Mech lab and click an ER Laser: the damage bar and the help line show 9.9. 開始戰役，進機甲實驗室點一個 ER Laser，傷害條和下方說明都顯示 9.9。

Stats change the game itself: in a LAN game every player needs the same change. 數值會改變遊戲本身：區網對戰時每個玩家都要有相同的修改。
