# Update check and save compatibility

[中文版](../../zh-TW/dev/updates-saves.md) ｜ [Development guide](../DEVELOPMENT.md)

## Update check

`GameOS/gameos/update/gos_update.{h,cpp}` (check) and `gos_update_install.cpp` (download and install), started from `gameosmain.cpp` after the engine initialises, shown by `code/mainmenu.cpp`.

- A background thread asks `https://api.github.com/repos/hyouka0904/mc2/releases/latest` (5 s timeout). That endpoint only returns published releases, never drafts or pre-releases. The tag is compared with `MC2_VERSION` (SemVer, pre-releases sort first).
- The answer is kept in `update.ini` in the user directory; the network is asked **at most once every 24 hours**. The request carries only a generic `User-Agent`.
- HTTPS: WinHTTP on Windows; on Linux and macOS the system libcurl is loaded with `dlopen` (no build dependency; the AppImage uses the system's certificates). Without libcurl the check is skipped.
- No check for development builds: versions that do not parse, `0.0.0*` (local and CI test builds) and `git describe` versions past a tag (`1.2.0-14-gabc1234`).
- Main menu: a pulsing line in the bottom left, "NEW VERSION x.y.z AVAILABLE - CLICK HERE", only on the real main menu. The dialog offers **Download** (opens the GitHub release page; the notice comes back on the next start until the new version runs) and **Later** (hides the notice until the game is started again). Options > Gameplay has an update button under "Receive test versions" while that box is ticked or a newer version is known: check again, download and install (with the download size), or the download progress.
- Turned off by `-noupdatecheck`, `MC2_NO_UPDATE_CHECK=1` (set in CI), `check=0` in `update.ini`, and in deterministic or scripted runs (`-fixedstep`, `-input-script`).
- `MC2_UPDATE_URL=<url>` points the check at a test server (plain http allowed); with it development builds and scripted runs check too.
- Tests: `unit_update` (CTest) covers version parsing and ordering, the release JSON (drafts, pre-releases, malformed input, non-GitHub page URLs), `update.ini`, the notify rule, size formatting, and full background checks against a small HTTP server on 127.0.0.1 (caching, server errors, `check=0`, development builds).
- **Test channel**: Options > Gameplay > "Receive test versions" (`channel=test` in `update.ini`). The check then asks `releases?per_page=20` at every start (no 24-hour cache) and takes the newest release, pre-releases included; turning the option on or off checks again at once. Test builds come from running the Release workflow by hand (see [Publishing a release](releases.md#publishing-a-release)).
- **Download and install**: the dialog's **Update** downloads the package that matches the installation into `updates/` in the user directory (the notice shows the progress), checks it against the release's `SHA256SUMS.txt`, then asks to install and restart:

  | Installed as | Package | Install |
  |---|---|---|
  | Windows installer (`unins000.exe` next to `mc2.exe`) | `-windows-x64-setup.exe` | `/VERYSILENT /DIR=<game folder> /MC2RELAUNCH=1`; the game quits, the installer starts it again (`IsGameUpdate` in `mc2.iss`; `/ALLUSERS` and a UAC prompt when the folder is not writable) |
  | Windows zip | `-windows-x64.zip` | files replaced in place; the running `mc2.exe` and DLLs are renamed to `*.mc2old` first and removed at the next start |
  | Linux AppImage (`$APPIMAGE`) | `-linux-x86_64.AppImage` | written next to the old file and renamed over it |
  | Linux tarball (`<root>/usr/bin/mc2`) | `-linux-x86_64.tar.gz` | files replaced in place like the zip |
  | macOS | `-macos-arm64.dmg` | the disk image is opened; the player drags the app to Applications |

- **Part updates** (Windows installer and zip, Linux tarball): when the release has `<package>-manifest.json` for the installation, the game downloads only what changed instead of the whole package (about 600 MB):
  - `scripts/package.py` splits each package into parts: `-<platform>-program.zip` (executables, shaders, licenses, everything not in the game data) and `-data-<name>.zip` for the game data (`textures`, `models` = `tgl.fst`, `archives` = the other `.fst`, `sound`, `movies`, `misc`). The data parts are written once by the Linux job and shared by every platform (`--write-data-parts` / `--data-parts`; the Windows run checks that its data is the same). The manifest lists every part (asset name, size, SHA-256, folder below the install root) and every file in it (path, size, SHA-256, executable bit).
  - The game checks the manifest against `SHA256SUMS.txt`, hashes the installed files (sizes first; `updates/filehash.txt` remembers hashes by size and modification time), and downloads only the parts that hold a missing or different file, each checked against the manifest. Only the changed files of those parts are unpacked and checked again before anything is replaced, all or nothing like the full install. Skipping versions works: it compares with what is installed, not with the previous version.
  - A code-only change downloads the program part: about 5 MB on Linux (the executables lose their debug information when packaged, function names stay) and the size of `mc2.exe` plus DLLs on Windows. The data parts are the same in every release as long as the data does not change: the data build is byte-for-byte reproducible (`tgl.fst` used to differ in every build because `aseconv` wrote uninitialised bytes; `mclib/tgl.*`, `msl.cpp` now zero them).
  - A folder the game cannot write (Windows, all-users install in Program Files): the game starts `mc2.exe -apply-update <plan>` with administrator rights (one UAC prompt), waits for it and restarts. The helper writes the files, schedules the old ones for removal at the next restart of Windows and sets the version shown in "Installed apps".
  - Files that a part update adds are not in the installer's uninstall list, so uninstalling leaves them in the game folder.
  - macOS keeps downloading the whole package; releases without a manifest too.
- **Block updates** (Linux AppImage): the Release workflow writes `<AppImage>.blockmap` (`scripts/blockmap.py`: the file's size and, per 64 KiB block, an rsync-style rolling checksum and the first 16 bytes of its SHA-256; listed in `SHA256SUMS.txt`). The game (`gos_update_delta.cpp`) slides over the AppImage it runs from, finds every block of the new file at any offset (rolling checksum, then SHA-256), and downloads the rest with HTTP range requests, small gaps merged (each range checked against the map). The new file is written next to the old one and checked like a full download; any failure falls back to the whole AppImage. Data blocks inside the AppImage's squashfs stay byte for byte the same between releases, so test.46 to test.48 needed 3.3 MB of 621 MB (scan about 4 s, 3 requests). The size estimate runs the same scan. `blockmap.py --plan <old> <map>` shows what an update would download.

  A download whose connection drops or stalls (no data for 20 s, e.g. after switching networks) is tried again for about 15 minutes (2 s, 4 s, ... up to 30 s apart) and goes on from the bytes it already has (HTTP `Range`; a server that answers with the whole file starts it over). A missing file (HTTP 4xx) is not retried. Until it is complete the file sits in the updates folder as `<package>.part` with `<package>.part.url` naming its source: after a cancel, the last failed try or a restart of the game, the next download of the same URL goes on from there (the startup cleanup keeps unfinished downloads of newer versions). While a download waits to reconnect, the notice and the Options button say RECONNECTING instead of DOWNLOADING (`downloadReconnecting()`).

  Every new file is written (`*.mc2new`) before anything is renamed, so a broken download changes nothing. Downloads are only taken from `https://github.com/hyouka0904/mc2/releases/download/` (or the `MC2_UPDATE_URL` test server). Anything else (other installs, a read-only folder, no package, a failure) falls back to opening the release page. A downloaded but not installed package is used again on the next start; older ones are removed.
- The checksum guards against broken downloads, not against a compromised GitHub account; signing (minisign, U4 in the roadmap) is still to do.
- Tests: `unit_update` also covers the release list (channels, drafts, asset names), SHA-256 test vectors, `SHA256SUMS.txt`, picking the package, finding a tarball install, unpacking zip and tar.gz (long names, symlinks, `..` entries, damaged archives that must change nothing) and downloads (errors and cancelling remove the file); for part updates the manifest (paths that leave the game folder, bad hashes), finding the changed files and the hash cache, applying parts (a wrong hash or a missing file changes nothing; executable bits) and the helper's plan file. The Release workflow applies a part update to the tarball and to an all-users Windows install in Program Files (`scripts/part_plan.py` writes the plan; the helper replaces its own running exe and the "Installed apps" version).

## Save game compatibility

Saves live in `savegame/` in the user directory. There are two kinds, and they age very differently.

| | Campaign save (`*.fit`, between missions) | In-mission quick save (`testgame.ims`) |
|---|---|---|
| Content | C-Bills, pilots, 'mech designs and inventory, campaign progress | The whole battlefield |
| Format | Text, `name = value` | Game structures (`MechData`, `MoverData`, ...) written byte for byte |
| Version | `VersionNumber` (`SaveGameVersionNumber` in `code/logisticsdata.cpp`) | `versionStamp` plus a layout fingerprint |
| Across versions | Must keep loading | May stop loading after a change to the structures; refused with a message |

**Campaign saves.** `load()` accepts every format from `OldestSaveGameVersionNumber` to `SaveGameVersionNumber` (both 10004 today); the Load Game list shows the same range. To change the format: raise `SaveGameVersionNumber`, keep reading the older number in `load()` and convert what changed, and leave `OldestSaveGameVersionNumber` alone. Things a save names that this version lacks no longer stop the load: a design whose chassis is missing, a component that does not exist or fit, and a 'mech built on a missing design are left out, each with a `[save]` line on stderr. A successful load prints `[save] campaign save loaded (format N): ...`.

**Quick saves.** The file starts with `00.06.01.0614 L<hash>`; the hash (`code/savelayout.cpp`) is FNV-1a over the sizes of every structure the quick save stores, and the loader also tells objects apart by packet size. A file with another hash is refused with "Cannot load Quick Save. Version does not match game" and the mission goes on, instead of loading garbage. Files from before the fingerprint (`00.06.01.0614` alone) load while the layout is still the one those builds had: the frozen values in `SaveLayoutIsLegacy()`. The fingerprint is per platform (Windows has 4-byte `long`), so a quick save does not move between Windows and Linux either.

When a saved structure changes size, `unit_savelayout` fails on purpose: update `kCurrent` in `tests/unit/test_savelayout.cpp` (never the legacy values), and say in the release notes that older quick saves no longer load.

**Old saves in the tests.** `tests/saves/<version>/` holds a campaign save and a Linux quick save of each release. The flows `old_campaign_save`, `old_quick_save` and `foreign_quick_save` load them in CI. Add a directory for each release whose save format changed.

Updates never touch the user directory, so saves and settings survive an update.
