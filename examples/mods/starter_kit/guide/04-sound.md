# 4. Sound / 音效

**Changed / 改了什麼**: the main menu music `data/sound/music27.wav` is replaced by a short looping tune. 主選單音樂 `data/sound/music27.wav` 換成一段循環的短旋律。

**How / 怎麼改**: Mod Studio: Game files, search `music27`, Add to mod, then import a WAV, OGG, MP3 or FLAC (or drop it on the window); the studio converts it to 16-bit WAV. Command line: `mc2mod sound convert my.ogg content/data/sound/music27.wav`. 在 Mod Studio 搜尋 `music27`，加入 Mod 後匯入 WAV、OGG、MP3 或 FLAC（或拖到視窗上），工具會轉成 16 位元 WAV。

Music and voice are loose files in `data/sound/` (`musicNN.wav`, mission voice `mc2_*.wav`); short effects are packed in `.pak` files (see [05-pak.md](05-pak.md)). 音樂和語音是 `data/sound/` 裡的獨立檔案；短音效打包在 `.pak` 裡（見 05-pak.md）。

**Check / 怎麼測**: turn the mod on and restart with music on (Options, music volume); the main menu plays the tune. 啟用 Mod 並在音樂開著時重啟，主選單會播這段旋律。
