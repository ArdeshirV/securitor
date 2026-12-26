# State

- Version: 1.0.0 (no release tag; Linux x86_64 and Windows x64 MinGW verified; Android/macOS/iOS runtime validation incomplete)
- Branch: main
- Last verified code HEAD: `9625c53` (origin/main synced; later commits are records/docs only; latest CI verified HEAD `fda45b4`)
- Dependencies: BENC **v2.1.11** (tag `v2.1.11`, `832b38b`, container v8 streaming + v7/v6 legacy decrypt); libsecnet **v1.1.8** (tag `v1.1.8`, `0b5105c`, ABI 2, 78 symbols, upstream 31/31). Both read-only exports in `/tmp` (/tmp/benc-2111-inst, /tmp/sn118-inst); CMake pins `find_package(benc 2.1.11 CONFIG)` and `find_package(secnet 1.1.8 CONFIG)`.

## Runtime-verified (Linux x86_64)
- Encrypted vault (in-memory SQLite, BENC-sealed snapshot, atomic owner-only writes, fail-closed), documents, workspace (atomic metadata+content transactions, failure-injection rollback), recovery drafts (in-vault sealed, lifecycle-hardened), settings persistence, communication metadata/messages (persist-before-send, ACK-delivered state, dedupe, bounded IDs, revocation gate).
- BENC v2.1.11: password + hybrid ML-KEM file encryption through streaming file API (container v8, bounded memory, atomic temp+rename); legacy v5/v6/v7 decrypt via bounded memory API (64 MiB legacy cap); 100 MiB roundtrip verified (max RSS ~79 MB); BENC CLI v2.1.11 interop both directions.
- libsecnet v1.1.8: TLS loopback messaging/files/discovery/relay/pinning, async transfer progress/pause/resume/cancel/resume, failure-to-complete negative test, IPv6 transport, live two-controller loopback with ACK.
- Async file ops on worker thread with GUI-thread polling, progress, cancel, lock cancellation; clipboard ownership; auto-lock; Linux Secret Service keyring; QR pairing; SMS `.bct`/SC1 payload layer.
- Tests: Config A 3/3, B 3/3, C 4/4 (core 48+1 skip, controller 41, secnet 14, gui_smoke); ASan/UBSan 4/4; CPack TGZ/DEB 1.0.0 + installed smoke; remote CI green 4/4 (run 51287951329 at HEAD fda45b4; earlier green 51286288245, 51259125563, 51263349100, 51249375661, 51238627824).
- Native Windows x64 local run (2026-12-26): CTest 4/4 (core 48+1 skip OpenCV, controller 40+1 skip symlink shortcut, secnet 14/14, gui_smoke).

## Runtime-verified (Windows x64, MinGW GCC 15.1.0, Qt 6.12.1)
- Config C build: BENC v2.1.11 + libsecnet v1.1.8 (both built from read-only tag exports), SQLite 3.49.1, OpenSSL 3.4.1. Core/vault/BENC/ML-KEM, controller/keyring (Windows Credential Manager)/loopback transport, secnet 14/14, offscreen GUI smoke. Test certs require `openssl` CLI on PATH.

## Cross-compiled only (not runtime-validated)
- Android: x86_64 APK (`android-build/securitor.apk`, Qt Android 6.12, NDK r30, SQLite 3.45, BENC v2.1.11 static, Keystore keyring branch compiled); arm64 executable. Emulator blocked (incomplete emulator package, no kvm).
- macOS x86_64: `securitor` Mach-O (osxcross + ld64.lld, MacOSX15.1 SDK, Qt 6.10.2 macOS, SQLite 3.45, BENC static; OpenCV QR off; no libsecnet). No macOS runtime.
- Earlier Windows x64 cross-build (Qt 6.10.2, BENC static, Config B, no libsecnet) and Wine runs are historical only; superseded by native Windows run above.
- Secure storage: Linux Secret Service and Windows Credential Manager runtime-tested (`keyringVaultUnlock`); Apple Keychain source (not runtime-tested); Android Keystore source (compiled for Android, not runtime-tested).
- SMS capability response honest (`smsTransportAvailable=false`); no OS SMS bridge.

## Blockers
- B-007 physical two-device LAN validation (no second device/network).
- Cross-platform runtime validation remaining: Android emulator incomplete/no kvm, no macOS runner, no iOS SDK; iOS not built.
- Cross-platform libsecnet/OpenSSL artifacts; workspace 16 MiB architectural cap (documented in `docs/WORKSPACE_POLICY.md`); OS SMS bridge deferred.
