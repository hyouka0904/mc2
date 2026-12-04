# 5. Packet file / 封包（.pak）

**Changed / 改了什麼**: `data/sound/support.pak` holds the support sounds (air strikes, repair, ...); its packet 0 is now a two-tone beep. 支援音效封包 `data/sound/support.pak`（空襲、修理⋯）的第 0 個封包換成兩聲嗶聲。

**How / 怎麼改**: a `.pak` keeps several files in one; a mod replaces the whole `.pak`, so unpack it, change some packets and pack it again. Mod Studio: select the `.pak`, Unpack, replace the files, Pack into the mod. Command line: 一個 `.pak` 裡有好幾個檔，Mod 要整個取代，所以先拆開、換掉其中幾個再打包回去。

```
mc2mod pak unpack <game>/data/sound/support.pak support
copy my_sound.wav support/packet_0.wav
mc2mod pak pack support content/data/sound/support.pak
```

Keep `pak.txt` and the packet numbers: the game asks for packets by number. Sounds in a `.pak` should keep the original format (here 11025 Hz mono 16-bit; `mc2mod sound convert ... --like support/packet_0.wav`). 保留 `pak.txt` 和封包編號：遊戲依編號讀封包。`.pak` 裡的音效最好維持原格式（這裡是 11025 Hz 單聲道 16 位元）。

**Check / 怎麼測**: call an air strike or a repair truck in a mission. 在任務中呼叫空襲或修理車。
