# U 線：版本檢查與自動更新

[路線圖總覽](../ROADMAP_MULTIPLAYER_ZH.md) ｜ 暫定數值見[可調整設定](../ROADMAP_MULTIPLAYER_ZH.md#可調整設定暫定)

和聯機玩法無關，但聯機要求雙方版本一致，越早做越好。U1–U3、U5、U6 已完成（使用者決定提前到 M1 實測前），另外加了測試版頻道和區塊更新。只剩 U4（簽章）和 U7 的簽章測試（U7 其餘部分已完成）。細節見[版本檢查與存檔](../dev/updates-saves.zh-TW.md)和[安裝包與發佈](../dev/releases.zh-TW.md)。

| 編號 | 任務 | 規模 | 依賴 |
|---|---|---|---|
| U1 | 查詢最新版本 ✅ | M | — |
| U2 | 主選單通知與設定 ✅ | S | U1 |
| U3 | 聯機版本不符的提示 ✅ | S | U1 |
| U4 | 發佈簽章（release 流程） | S | — |
| U5 | 下載與驗證 ✅ | M | U1、U4 |
| U6 | 各平台自動安裝與重啟 ✅ | L | U5 |
| U7 | 測試與文件 | M | 全部 |

## U1–U3、U5、U6 已完成

- U1：背景查詢 GitHub releases，24 小時一次，結果存在 `update.ini`。HTTPS 用 WinHTTP，Linux、macOS 在執行時才載入 libcurl。開發版不查；`-noupdatecheck`、`MC2_NO_UPDATE_CHECK=1` 可以關掉。
- U2：主選單通知；對話框有 Update、Release 頁面、Later（隱藏到下次啟動）；選項畫面另有常駐更新按鈕。
- U3：房間列表顯示版本；版本不符時列出雙方的版本。能不能連線仍以協定 stamp 判斷。
- U5、U6：依安裝方式下載對應的 Asset，用 `SHA256SUMS.txt` 驗證。
  - 區塊更新：只下載有變動的程式區塊或資料區塊。
  - Windows 裝在 Program Files 時，用 UAC 提權執行 `mc2.exe -apply-update`。
  - AppImage 用原子取代；macOS 下載後打開 dmg。
  - 更新前先備份存檔。
- 測試版頻道：手動執行 Release workflow 會發佈 `v<下一版>-test.<編號>`，在選項裡勾選 Receive test versions 才會收到。

## U4 發佈簽章

- 安裝包沒有數位簽章，`SHA256SUMS.txt` 和安裝包放在同一個 Release，只能防下載損壞，防不了帳號被盜後換檔。
- 改用 minisign（Ed25519）：release 流程用私鑰簽 `SHA256SUMS.txt`，多上傳 `SHA256SUMS.txt.minisig`；公鑰編進遊戲。驗證程式用 monocypher 這類單檔函式庫，放進 `thirdparty/`。
- **需要你做一次**：在本機產生金鑰（指令會附上），把私鑰存成 repository 的 Actions secret `MINISIGN_KEY`。私鑰不進 repository。

## U7 測試與文件

- 單元測試：版本比較、Asset 選擇、SHA-256 與 minisign 驗證（含竄改過的檔案和簽章）、`update.ini` 快取。
- 測試用 `MC2_UPDATE_URL` 指向本機假伺服器（只有設了這個變數才允許 http），回傳假的 Release JSON 和測試金鑰簽的檔案。
- CI（Linux、Windows）：裝舊版 → 假伺服器提供新版 → 自動更新 → 檢查 `mc2 -version` 和存檔還在。
- 文件：`packaging/README.txt`、README 的下載段落、開發說明的發佈流程（簽章步驟）。
- **已完成（2026-12-25，簽章以外）**：`unit_update` 測版本比較、Asset 選擇、SHA-256、`update.ini` 快取，並對 127.0.0.1 的假伺服器跑完整檢查；`MC2_UPDATE_URL` 指向測試伺服器（只有它允許 http）；流程測試 `update_install` 在 tar.gz 安裝裡從假伺服器下載、比對 `SHA256SUMS.txt`、安裝新版，並確認使用者資料夾的戰役存檔還在，`update_bad_package` 確認校驗不符時什麼都不改；Release 流程對 tar.gz 和全體使用者的 Windows 安裝套用區塊更新。文件在[版本檢查與存檔](../dev/updates-saves.zh-TW.md)和[安裝包與發佈](../dev/releases.zh-TW.md)。**剩**：minisign 驗證的測試（含竄改的檔案和簽章）和發佈流程的簽章步驟，跟 U4 一起做。
