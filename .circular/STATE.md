# State

- Version: 1.0.0 (no release tag; Linux x86_64 verified, cross-platform runtime validation incomplete)
- Branch: main
- Last verified code HEAD: `fc9ae03` (origin/main synced; later commits are records/docs only)
- Dependencies: BENC **v2.1.11** (tag `v2.1.11`, `832b38b`, container v8 streaming + v7/v6 legacy decrypt); libsecnet **v1.1.8** (tag `v1.1.8`, `0b5105c`, ABI 2, 78 symbols). Both read-only exports in `/tmp` (/tmp/benc-2111-inst, /tmp/sn118-inst); CMake pins `find_package(benc 2.1.11 CONFIG)` and `find_package(secnet 1.1.8 CONFIG)`.

## Runtime-verified (Linux x86_64)
- Encrypted vault (in-memory SQLite, BENC-sealed snapshot, atomic owner-only writes, fail-closed), documents, workspace (atomic metadata+content transactions, failure-injection rollback), recovery drafts (in-vault sealed, lifecycle-hardened), settings persistence, communication metadata/messages (persist-before-send, ACK-delivered state, dedupe, bounded IDs, revocation gate).
- BENC v2.1.11: password + hybrid ML-KEM file encryption through streaming file API (container v8, bounded memory, atomic temp+rename); legacy v5/v6/v7 decrypt via bounded memory API (64 MiB legacy cap); 100 MiB roundtrip verified (max RSS ~79 MB); BENC CLI v2.1.11 interop both directions.
- libsecnet v1.1.3: TLS loopback messaging/files/discovery/relay/pinning, async transfer progress/pause/resume/cancel/resume, IPv6 transport, live two-controller loopback with ACK.
- Async file ops on worker thread with GUI-thread polling, progress, cancel, lock cancellation; clipboard ownership; auto-lock; Linux Secret Service keyring; QR pairing; SMS `.bct`/SC1 payload layer.
- Tests: Config A 3/3, B 3/3, C 4/4 (core 49, controller 41, secnet 13, gui_smoke); ASan/UBSan 4/4; CPack TGZ/DEB 1.0.0 + installed smoke; remote CI green 4/4 (run 51204732526).

## Cross-compiled only (not runtime-validated)
- Windows x64: `securitor.exe` (mingw-w64, Qt 6.10.2 mingw_64, SQLite 3.45 amalgamation, BENC v2.1.11 static; no libsecnet; Config B mode). Wine runtime hangs.
- Android: x86_64 APK (`android-build/securitor.apk`, Qt Android 6.12, NDK r30, SQLite 3.45, BENC v2.1.11 static, Keystore keyring branch compiled); arm64 executable. Emulator blocked (incomplete emulator package, no kvm).
- macOS x86_64: `securitor` Mach-O (osxcross + ld64.lld, MacOSX15.1 SDK, Qt 6.10.2 macOS, SQLite 3.45, BENC static; OpenCV QR off; no libsecnet). No macOS runtime.
- Secure storage: Linux Secret Service runtime-tested; Windows Credential Manager and Apple Keychain source (syntax-checked for Windows); Android Keystore source (compiled for Android, not runtime-tested).
- SMS capability response honest (`smsTransportAvailable=false`); no OS SMS bridge.

## Blockers
- B-007 physical two-device LAN validation (no second device/network).
- Cross-platform runtime validation (Windows Wine hang, Android emulator incomplete/no kvm, no macOS runner, no iOS SDK).
- Cross-platform libsecnet/OpenSSL artifacts; workspace 16 MiB architectural cap (documented in `docs/WORKSPACE_POLICY.md`); OS SMS bridge deferred.
