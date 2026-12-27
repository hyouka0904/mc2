# 安裝包與發佈

[English](../../en/dev/releases.md) ｜ [開發說明](../DEVELOPMENT.md)

## 安裝包與發佈

### 下載的安裝包

| 平台 | 檔案 | 內容 |
|---|---|---|
| Windows 10 以上（x64） | `MechCommander2-<版本>-windows-x64-setup.exe` | Inno Setup 安裝程式：預設裝在使用者自己的目錄，不需要系統管理員權限，也可選擇替所有使用者安裝到 Program Files。會建立開始選單捷徑（桌面捷徑可選），加入區網聯機的防火牆規則（可取消，預設勾選），並提供解除安裝。 |
| | `MechCommander2-<版本>-windows-x64.zip` | 免安裝版，解壓後執行 `mc2.exe` |
| macOS 13 以上（Apple Silicon） | `MechCommander2-<版本>-macos-arm64.dmg` | `MechCommander 2.app`，遊戲資料放在 `Contents/Resources/`，拖到「應用程式」即可 |
| Linux x86_64 | `MechCommander2-<版本>-linux-x86_64.AppImage` | 單一執行檔，內含 GLEW 等不一定有安裝的函式庫（OpenGL、Vulkan、X11 用系統的）。需要 FUSE 2 |
| | `MechCommander2-<版本>-linux-x86_64.tar.gz` | 同樣的內容，解壓後執行 `./mc2` |

每個安裝包都包含完整的遊戲資料（約 480 MB），下載後不需要另外建置資料。另外附有授權條款（`licenses/`）和給玩家的說明 `README.txt`（中英對照，內容包括啟動方式、存檔位置、常用參數）。

Mod Studio（`mc2modstudio`、`mc2mod`，約 8 MB）附在每個安裝包裡、和遊戲放在一起，版本永遠和遊戲相同：Windows 安裝程式裡是可選元件（預設不勾），zip 和 tar.gz 一定有（`./mc2modstudio`），AppImage 用 `--modstudio` 啟動，macOS 放在遊戲的 bundle 裡，dmg 另附一個小的「MechCommander 2 Mod Studio.app」啟動器。區塊更新裡它是獨立的可選區塊（`<平台>-modstudio.zip`，清單裡標 `"optional": true`）：只有已經裝了它的地方才會更新，沒裝的不會被裝上。

**沒有程式碼簽章**：Windows SmartScreen 會警告「未知的發行者」，macOS 第一次會拒絕開啟，需要到「系統設定 > 隱私權與安全性」按「強制打開」。若要免除這些警告，Windows 需要購買程式碼簽章憑證，macOS 需要 Apple 開發者帳號（每年 99 美元）並做公證；`scripts/package.py` 裡的 macOS 簽章目前是 ad-hoc（Apple Silicon 執行程式的最低要求）。

### 發佈新版本

```bash
git tag v0.1.0
```

```bash
git push origin v0.1.0
```

`.github/workflows/release.yml` 會：

1. **Linux**：建置、跑單元測試、從 mc2srcdata 建置遊戲資料（必須拿到 Git LFS 的真正影片，不使用測試畫面），產出 AppImage 與 tar.gz。接著從別的目錄、用全新的使用者目錄執行唯讀的 AppImage，以 OpenGL 與 SDL3 GPU 各玩 `mc2_01` 300 幀並檢查截圖不是全黑。
2. **Windows**：以 MSVC 建置，產出安裝程式與 zip（Visual C++ 執行階段 DLL 一起放在 `mc2.exe` 旁邊）。測試靜默安裝、檢查檔案、執行 `mc2.exe -version`、解除安裝。
3. **macOS**（`release-macos.yml`，獨立的工作流程，因為 GitHub 的 macOS runner 常常排不到）：建置、產出 dmg（重新 ad-hoc 簽章並產生圖示）。掛載後檢查簽章、檔案與 `mc2 -version`。標籤由 `release.yml` 呼叫它並等它完成；測試版先發佈、再啟動它，排到 runner 後把 dmg 和它的校驗碼加進同一個 release。排不到 runner 只會讓「Release macOS」失敗，不影響「Release」。
4. 三個平台都通過後，建立一個**草稿** GitHub Release，附上所有安裝包與 `SHA256SUMS.txt`，說明取自 `doc/RELEASE_NOTES.md`。確認無誤後再到 GitHub 上按「Publish」。

遊戲資料和編譯好的著色器（SPIR-V / MSL / HLSL）與平台無關，只在 Linux 建置一次，再交給 Windows 和 macOS 使用。
**測試版**：在 Actions 頁面手動執行（Actions > Release > Run workflow，選分支），會發佈一個**預發布版** `v<下一個修訂號>-test.<執行編號>`（例如 `v0.1.0` 之後是 `v0.1.1-test.42`），附上安裝包和 `SHA256SUMS.txt`，tag 打在該分支的 commit 上。打開「Receive test versions」的遊戲會提示更新到它；其他人看不到（`releases/latest` 不回傳預發布版，而且 `0.1.1-test.42` 排在 `0.1.1` 之前）。只保留最新 5 個測試版和它們的 tag。選項：`version` 手動指定版本；取消 `publish` 只保留 workflow artifact；取消 `macos` 之後不啟動「Release macOS」。修改 `packaging/`、`scripts/package.py` 時，會以 `0.0.0-test` 建置並測試安裝包但不發佈，每個安裝包各自保留為一個 workflow artifact（不再另外壓縮）。Release 另外附上區塊更新用的區塊和清單（見[版本檢查](updates-saves.md#版本檢查)）。

從 `dev` 發佈新的測試版後，一併更新 `README.md`、`README.zh-TW.md` 的測試版版本號與直達連結。

Windows 與 macOS 的 CI 機器沒有可用的 GPU，所以那兩個平台只測安裝流程與程式能否啟動，沒有實際進入遊戲。

安裝包測試曾經抓到的問題（都已修正）：

- **AppImage 啟動約 8 秒就結束**：遊戲啟動時檢查「目前目錄」的剩餘空間，AppImage 掛載的唯讀映像檔回報 0，於是跳出「硬碟空間不足」對話框。現在改為檢查存檔所在的使用者目錄。
- **Windows 上一進遊戲就黑屏閃退**（v0.1.0 草稿，玩家回報）：SDL3 GPU 建立裝置時宣告支援 SPIR-V、MSL、DXIL 三種著色器，SDL 在 Windows 上因此優先選了 D3D12，但安裝包沒有 DXIL（依決策暫緩），所有著色器都載入失敗，之後存取空指標當掉，也沒有退回 OpenGL。現在只宣告實際附上的格式（Windows 上因此使用 Vulkan），並在初始化時先建立一個著色器測試，失敗就改用 OpenGL。CI 的 Windows 機器沒有 GPU，所以測不到這條路徑。
- **macOS 上 `mc2 -version` 沒有作用，遊戲照常啟動後當掉**：`gameos.hpp` 先 `#pragma pack(push,4)` 才引入標準函式庫，在 macOS（libc++）上讓 `std::string`、`std::vector` 的對齊變成 4，不同原始檔看到的結構配置不一樣，主程式讀錯了命令列選項的位置。現在 `gameos.hpp` 在設定對齊之前先引入會用到的標準標頭，`run_options.h` 也加上 `static_assert`，對齊再被改到時會直接編譯失敗。新增程式碼時，標準標頭請在 `gameos.hpp` 之前引入。

### 在本機打包

```bash
python3 scripts/package.py --platform linux --build build --game game --version 0.1.0 --out dist
```

`--game` 是 `scripts/prepare_game_dir.sh` 組出的遊戲目錄，只取其中的資料。Linux 加上 `--linuxdeploy <linuxdeploy 執行檔>` 才會產出 AppImage；Windows 需要安裝 [Inno Setup 6](https://jrsoftware.org/isinfo.php) 才會產出安裝程式（沒有則只產出 zip）；macOS 用系統內建的 `sips`、`iconutil`、`codesign`、`hdiutil`。

相關檔案都在 `packaging/`：圖示（`icon.png` / `icon.ico`，原創的簡單圖樣，未使用原作商標）、Linux 的 `.desktop`、Windows 的安裝程式腳本 `mc2.iss` 與版本資源 `mc2.rc`、玩家說明、第三方授權清單與 Release 說明。
