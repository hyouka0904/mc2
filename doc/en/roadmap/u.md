# U line: version check and automatic updates

[中文版](../../zh-TW/roadmap/u.md) ｜ [Roadmap overview](../roadmap.md) ｜ Provisional values: [adjustable settings](../roadmap.md#adjustable-settings-provisional)

Unrelated to LAN play, but LAN games need both sides on the same version, so the earlier the better. U1–U3, U5 and U6 are done (the user moved them ahead of the M1 real-machine test), plus a test channel and block updates. Only U4 (signing) and U7's signing tests are left (the rest of U7 is done). Details in [Updates and saves](../dev/updates-saves.md) and [Packages and releases](../dev/releases.md).

| No. | Task | Size | Depends on |
|---|---|---|---|
| U1 | Query the latest version ✅ | M | — |
| U2 | Main menu notice and settings ✅ | S | U1 |
| U3 | LAN version mismatch notice ✅ | S | U1 |
| U4 | Release signing (release workflow) | S | — |
| U5 | Download and verification ✅ | M | U1, U4 |
| U6 | Automatic install and restart per platform ✅ | L | U5 |
| U7 | Tests and docs | M | all |

## U1–U3, U5, U6 done

- U1: queries GitHub releases in the background once per 24 hours and stores the result in `update.ini`. HTTPS uses WinHTTP; Linux and macOS load libcurl at run time. Development builds do not check; `-noupdatecheck` and `MC2_NO_UPDATE_CHECK=1` turn it off.
- U2: main menu notice; the dialog has Update, Release page and Later (hidden until the next start); the options screen also has a standing update button.
- U3: the room list shows versions; on a mismatch both versions are listed. Whether a connection works is still decided by the protocol stamp.
- U5, U6: downloads the asset for the install type and verifies it against `SHA256SUMS.txt`.
  - Block updates: only changed program or data blocks are downloaded.
  - On Windows in Program Files, `mc2.exe -apply-update` runs elevated through UAC.
  - The AppImage is replaced atomically; on macOS the downloaded dmg is opened.
  - Saves are backed up before updating.
- Test channel: running the Release workflow by hand publishes `v<next version>-test.<number>`, received only with Receive test versions ticked in Options.

## U4 release signing

- The packages carry no digital signature; `SHA256SUMS.txt` sits in the same Release as the packages, so it guards against broken downloads but not against files swapped after an account theft.
- Plan: minisign (Ed25519): the release workflow signs `SHA256SUMS.txt` with the private key and also uploads `SHA256SUMS.txt.minisig`; the public key is built into the game. Verification uses a single-file library such as monocypher in `thirdparty/`.
- **Needs you once**: generate the key locally (commands will be given) and store the private key as the repository's Actions secret `MINISIGN_KEY`. The private key never enters the repository.

## U7 tests and docs

- Unit tests: version comparison, asset choice, SHA-256 and minisign verification (including tampered files and signatures), the `update.ini` cache.
- Tests point `MC2_UPDATE_URL` at a local fake server (http is allowed only with this variable set) that returns fake Release JSON and files signed with a test key.
- CI (Linux, Windows): install an old version → the fake server offers a new one → automatic update → check `mc2 -version` and that saves remain.
- Docs: `packaging/README.txt`, the README's download section, the development guide's release steps (signing).
- **Done (2026-12-25, except signing)**: `unit_update` tests version comparison, asset choice, SHA-256 and the `update.ini` cache, and runs the full check against a fake server on 127.0.0.1; `MC2_UPDATE_URL` points at the test server (the only case that allows http); the flow test `update_install` downloads from the fake server into a tar.gz install, checks `SHA256SUMS.txt`, installs the new version and confirms the campaign saves in the user folder remain, and `update_bad_package` confirms nothing changes on a checksum mismatch; the Release workflow applies block updates to tar.gz and all-users Windows installs. Docs in [Updates and saves](../dev/updates-saves.md) and [Packages and releases](../dev/releases.md). **Left**: minisign verification tests (with tampered files and signatures) and the release workflow's signing step, together with U4.
