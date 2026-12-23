# Platform Support Matrix

Status terms: source-compatible / configured / compiled / cross-compiled / packaged / installed / native-runtime-tested / device-tested / externally validated.

| Area | Linux x86_64 | Windows | Android | macOS | iOS |
|---|---|---|---|---|---|
| Core C++17 (`securitor_core`) | compiled + native-runtime-tested | partial cross-compile: 14/22 `.cpp` compiled with x86_64-w64-mingw32-g++ (8 SQLite-backed files need mingw sqlite3 headers); no link/runtime | source-compatible | source-compatible | source-compatible |
| Qt 6 / QML app | compiled + native-runtime-tested (Qt 6.12.1, offscreen smoke + interactive build via controller tests) | configured only (Qt 6.5+ CMake path; no native toolchain run) | configured only (`ANDROID` package dir referenced; no Qt Android build run) | configured only | configured only |
| Encrypted vault (SQLite in-memory + BENC snapshot) | native-runtime-tested | source-compatible | source-compatible | source-compatible | source-compatible |
| BENC v2.1.1 (ML-KEM + container v7) | compiled + native-runtime-tested (`bencMlkemHybridRoundTrip`, controller hybrid file workflow) | dependency cross-build not run | not run | not run | not run |
| libsecnet v1.0.3 (TLS 1.3, discovery, relay, file) | compiled + native-runtime-tested (loopback tests incl. 100 MiB transfer) | dependency cross-build not run | not run | not run | not run |
| Secure storage / keyring | Linux Secret Service (D-Bus) native-runtime-tested; fallback manual password | Windows Credential Manager adapter implemented in `keyring.cpp` (CredWrite/CredRead/CredDelete, advapi32 linked); syntax-checked with x86_64-w64-mingw32-g++ (not linked/runtime-tested) | Android Keystore adapter implemented in `keyring.cpp` via Qt JNI (`KeyGenParameterSpec` AES-256-GCM, `AndroidKeyStore`, IV+ciphertext in app SharedPreferences; no plaintext fallback); syntax-checked with NDK clang, not linked/runtime-tested | Apple Keychain adapter implemented (SecItemAdd/CopyMatching/Delete, Security+CoreFoundation linked); not compiled/runtime-tested here | Apple Keychain adapter implemented (same source path); not compiled/runtime-tested here |
| Filesystem permissions (owner-only) | native-runtime-tested (`atomicWriteAndLogPermissions`) | POSIX-only enforcement compiled out (`_WIN32`); ACL handling pending | POSIX perms apply to app-private storage; runtime not tested | POSIX perms; runtime not tested | POSIX perms; runtime not tested |
| Clipboard ownership / auto-clear | native-runtime-tested (`clipboardOwnershipTracking`, offscreen Qt) | source-compatible (Qt clipboard) | source-compatible (Qt clipboard; lifecycle pending) | source-compatible | source-compatible |
| Auto-lock / lifecycle lock | native-runtime-tested (`autoLockTimeoutLocksVault`) | source-compatible | applicationStateChanged path; runtime not tested | source-compatible | source-compatible |
| QR pairing | native-runtime-tested via controller tests + OpenCV QR round-trip (loopback, not physical devices) | not run | not run | not run | not run |
| File dialogs | Qt Quick Dialogs (compiled); interactive dialog flow not automated | Qt Quick Dialogs | Qt Quick Dialogs | Qt Quick Dialogs | Qt Quick Dialogs |
| Packaging | Default CPack TGZ + DEB (securitor-1.0.0): DEB extracted and `--version`/`--smoke` PASS with Qt 6.12.1 on LD_LIBRARY_PATH; DEB `Depends` reflects host system Qt (6.10.2) so target needs matching Qt 6.12 runtime. Optional self-contained bundle (`-DSECURITOR_BUNDLE_QT=ON`): ~139 MB DEB/TGZ including Qt libs, QML modules/plugins, platform plugins and `$ORIGIN/../lib` RUNPATH; extracted DEB runs `--version`/`--smoke` with **no Qt on LD_LIBRARY_PATH**; DEB Depends = libc6, libstdc++6, libsqlite3-0, libssl3, libgl1. BENC/libsecnet statically linked. | NOT_DONE | NOT_DONE | NOT_DONE | NOT_DONE |
| CI | GitHub Actions verified green: linux-core, linux-full (BENC v2.1.1 + libsecnet v1.0.3 + install smoke + CPack), linux-sanitizers (ASan/UBSan), linux-tsan (core tests) — run 50929565613 | none | none | none | none |

## Platform adapter status (source)

- Keyring: `src/app/keyring.cpp` is compiled only on Linux/Unix (non-Apple, non-Android); elsewhere all operations return false with `"system keyring (Linux Secret Service) not available on this platform"`. `keyring.hpp` no longer includes DBus headers; CMake links `Qt6::DBus` only on Unix non-Apple non-Android.
- Paths: `QStandardPaths` / `SECURITOR_CONFIG_DIR`; no hardcoded developer paths in product code.
- Clipboard: Qt `QClipboard` change notifications; no platform-specific code.
- Notifications: NOT_IMPLEMENTED.
- Background operations: libsecnet worker thread; file encryption runs on the UI thread (whole-file synchronous; see B-006). Encrypted crash recovery keeps drafts in the vault snapshot only (no platform temp files).

## Honest classification summary

- Native runtime verified: Linux x86_64 only.
- Cross-compiled (linked executable, no runtime): Windows x64 (mingw, Config B), Android x86_64 APK + arm64 executable, macOS x86_64 Mach-O (osxcross + ld64.lld).
- Not attempted: Linux ARM64 (no aarch64-linux-gnu-g++/qemu), iOS (no iPhoneOS SDK).
- Physical two-device validated: none (B-007).
- Externally validated: none.
