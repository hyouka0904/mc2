# Packages and releases

[中文版](../../zh-TW/dev/releases.md) ｜ [Development guide](../DEVELOPMENT.md)

## Packages and releases

### The packages

| Platform | File | Contents |
|---|---|---|
| Windows 10+ (x64) | `MechCommander2-<version>-windows-x64-setup.exe` | Inno Setup installer: installs per user by default without administrator rights, or for all users into Program Files. Creates a Start menu shortcut (desktop shortcut optional), adds the LAN firewall rule (optional, on by default) and provides an uninstaller. |
| | `MechCommander2-<version>-windows-x64.zip` | Portable version: extract and run `mc2.exe` |
| macOS 13+ (Apple Silicon) | `MechCommander2-<version>-macos-arm64.dmg` | `MechCommander 2.app` with the game data in `Contents/Resources/`; drag it to Applications |
| Linux x86_64 | `MechCommander2-<version>-linux-x86_64.AppImage` | Single executable bundling GLEW and other libraries that may be missing (OpenGL, Vulkan and X11 come from the system). Needs FUSE 2 |
| | `MechCommander2-<version>-linux-x86_64.tar.gz` | The same contents; extract and run `./mc2` |

Every package includes the complete game data (about 480 MB), so no data build is needed after downloading, plus the licenses (`licenses/`) and a player `README.txt` (English and Chinese: how to start, where saves are, common options).

The mod studio (`mc2modstudio`, `mc2mod`, about 8 MB) is in every package, next to the game so it always has the game's version: an optional component of the Windows installer (off by default), always in the zip and the tarball (`./mc2modstudio`), started with `--modstudio` from the AppImage, and on macOS inside the game's bundle with a small "MechCommander 2 Mod Studio.app" launcher in the dmg. In the part updates it is its own optional part (`<platform>-modstudio.zip`, `"optional": true` in the manifest): the updater refreshes it only where its files exist, so installs without the studio do not get it.

**Not code-signed**: Windows SmartScreen warns about an "unknown publisher", and macOS refuses the first start until you click "Open Anyway" in System Settings > Privacy & Security. Avoiding these warnings needs a code-signing certificate on Windows and an Apple developer account (USD 99 per year) plus notarization on macOS; the macOS signing in `scripts/package.py` is currently ad-hoc (the minimum Apple Silicon requires to run a program).

### Publishing a release

```bash
git tag v0.1.0
```

```bash
git push origin v0.1.0
```

`.github/workflows/release.yml` then:

1. **Linux**: builds, runs the unit tests, builds the game data from mc2srcdata (the real Git LFS videos are required; no test patterns), and produces the AppImage and tar.gz. It then runs the read-only AppImage from another folder with a fresh user folder, plays `mc2_01` for 300 frames with OpenGL and with SDL3 GPU, and checks that the screenshots are not black.
2. **Windows**: builds with MSVC and produces the installer and zip (the Visual C++ runtime DLLs sit next to `mc2.exe`). Tests a silent install, checks the files, runs `mc2.exe -version`, uninstalls.
3. **macOS** (`release-macos.yml`, a separate workflow because GitHub's macOS runners are often unavailable): builds and produces the dmg (re-signed ad-hoc, icon generated). Mounts it and checks the signature, the files and `mc2 -version`. Tags call it from `release.yml` and wait for it; a test pre-release is published without it and then starts it, and it adds the dmg and its checksum to that release when it gets a runner. A run that never gets one shows only in "Release macOS", not in "Release". GitHub starts a workflow by hand only when its file is on the default branch, so until `release-macos.yml` reaches `master` a test pre-release gets no dmg and "Release" only warns.
4. When all three pass, creates a **draft** GitHub Release with every package and `SHA256SUMS.txt`, using `doc/RELEASE_NOTES.md` as the text. Check it, then press "Publish" on GitHub.

The game data and the compiled shaders (SPIR-V / MSL / HLSL) are platform-independent, so they are built once on Linux and handed to Windows and macOS.
**Test versions.** Running the workflow by hand (Actions > Release > Run workflow, pick the branch) publishes a **pre-release** `v<next patch>-test.<run number>` (for example `v0.1.1-test.42` after `v0.1.0`) with the packages and `SHA256SUMS.txt`, tagged at the branch's commit. Games with "Receive test versions" on offer it as an update; everyone else never sees it (`releases/latest` skips pre-releases, and `0.1.1-test.42` sorts before `0.1.1`). Only the 5 newest test pre-releases and their tags are kept. Options: `version` sets the version by hand, unticking `publish` only keeps workflow artifacts, unticking `macos` does not start "Release macOS" afterwards. Changing `packaging/` or `scripts/package.py` builds and tests the packages as `0.0.0-test` without publishing; each package is kept as a separate workflow artifact (not zipped again). Releases also carry the parts and manifests for part updates (see [Update check](updates-saves.md#update-check)).

After publishing a new test build from `dev`, update the version and direct download link in both `README.md` and `README.zh-TW.md`.

The Windows and macOS CI machines have no usable GPU, so on those platforms only installation and startup are tested, not actual play.

Bugs the package tests caught (all fixed):

- **AppImage quit after about 8 seconds**: at startup the game checked free space in the current directory; the AppImage's read-only mount reports 0, so a "not enough disk space" dialog appeared. It now checks the user folder where saves are written.
- **Black screen and crash on Windows right after starting** (v0.1.0 draft, reported by a player): SDL3 GPU was told the game supports SPIR-V, MSL and DXIL, so on Windows SDL preferred D3D12, but the packages have no DXIL (on hold by decision); every shader failed to load, a null pointer was dereferenced, and there was no fallback to OpenGL. Now only the formats actually shipped are declared (so Windows uses Vulkan), and initialization creates a test shader first and falls back to OpenGL if that fails. CI's Windows machine has no GPU, so it cannot exercise this path.
- **`mc2 -version` did nothing on macOS; the game started and crashed**: `gameos.hpp` did `#pragma pack(push,4)` before including the standard library, which on macOS (libc++) changed the alignment of `std::string` and `std::vector` to 4, so different source files saw different struct layouts and the program read command-line options from the wrong place. `gameos.hpp` now includes the standard headers it needs before setting the packing, and `run_options.h` has `static_assert`s so a changed alignment fails to compile. In new code, include standard headers before `gameos.hpp`.

### Packaging locally

```bash
python3 scripts/package.py --platform linux --build build --game game --version 0.1.0 --out dist
```

`--game` is the game directory assembled by `scripts/prepare_game_dir.sh`; only its data is used. On Linux add `--linuxdeploy <linuxdeploy executable>` to produce an AppImage; on Windows [Inno Setup 6](https://jrsoftware.org/isinfo.php) is needed for the installer (otherwise only the zip is made); macOS uses the built-in `sips`, `iconutil`, `codesign` and `hdiutil`.

Everything else is in `packaging/`: the icon (`icon.png` / `icon.ico`, a simple original design that uses no trademarks of the original game), the Linux `.desktop` file, the Windows installer script `mc2.iss` and version resource `mc2.rc`, the player README, the third-party license list and the release notes.
