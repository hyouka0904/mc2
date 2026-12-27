# 開發說明

[English](DEVELOPMENT.md) ｜ [回到 README](../README.zh-TW.md)

給想自己編譯、修改程式或參與開發的人。只想玩遊戲的話，到 [README](../README.zh-TW.md) 下載安裝包即可。每個主題各自一個檔案，只讀需要的那份：

| 主題 | 檔案 |
|---|---|
| 分層、目錄、遊戲資料流程 | [dev/architecture.zh-TW.md](dev/architecture.zh-TW.md) |
| 在 Linux、Windows、macOS 上建置；遊戲資料；執行 | [dev/building.zh-TW.md](dev/building.zh-TW.md) |
| 遊戲的命令列參數 | [dev/cmdline.zh-TW.md](dev/cmdline.zh-TW.md) |
| 區網聯機的實作、除錯變數與測試 | [dev/multiplayer.zh-TW.md](dev/multiplayer.zh-TW.md) |
| 新聯機模式（合作、闖關、對戰）：設定檔、手工與生成地圖、測試 | [dev/modes.zh-TW.md](dev/modes.zh-TW.md) |
| Bot：固定步長、無畫面執行、bot 協定、`mc2gym`、重播、由 bot 玩的測試 | [dev/bot.zh-TW.md](dev/bot.zh-TW.md) |
| 版本檢查、存檔相容性 | [dev/updates-saves.zh-TW.md](dev/updates-saves.zh-TW.md) |
| 自動化測試：CTest、一次跑全部端對端測試、環境變數、CI、記憶體與未定義行為檢查 | [dev/testing.zh-TW.md](dev/testing.zh-TW.md) |
| 實際執行遊戲的測試：冒煙、截圖比對、UI 流程 | [dev/testing-game.zh-TW.md](dev/testing-game.zh-TW.md) |
| 安裝包與發佈 | [dev/releases.zh-TW.md](dev/releases.zh-TW.md) |
| 繪圖後端、著色器、效能基準、決策紀錄、音效、待辦事項 | [dev/notes.zh-TW.md](dev/notes.zh-TW.md) |

其他文件：

- 各功能在程式碼的位置：[code-map.md](code-map.md)
- 按鍵表（鍵盤、滑鼠、手把、除錯鍵）：[KEYS_ZH.md](KEYS_ZH.md)
- Mod 格式與程式介面：[modding.zh-TW.md](modding.zh-TW.md)；製作工具（`mc2mod`、Mod Studio、格式轉換、Blender 與特效）：[modding-tools.zh-TW.md](modding-tools.zh-TW.md)
- 各聯機模式的玩家說明書：[doc/manual/](manual/)（README 有列表）
- 實機驗證清單：[VERIFY_ZH.md](VERIFY_ZH.md)；等使用者挑選的新功能：[BACKLOG_ZH.md](BACKLOG_ZH.md)
- 語言包與翻譯：[localization.zh-TW.md](localization.zh-TW.md)
- 聯機模式與中文補丁的工作清單：[ROADMAP_MULTIPLAYER_ZH.md](ROADMAP_MULTIPLAYER_ZH.md)
