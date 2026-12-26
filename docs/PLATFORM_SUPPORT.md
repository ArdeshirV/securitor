# Platform Support Matrix

Status terms: source-compatible / configured / compiled / cross-compiled / packaged / installed / native-runtime-tested / device-tested / externally validated.

| Area | Linux x86_64 | Windows | Android | macOS | iOS |
|---|---|---|---|---|---|
| Core C++17 (`securitor_core`) | compiled + native-runtime-tested | compiled + native-runtime-tested (MinGW GCC 15.1.0, Qt 6.12.1; core tests 48 pass / 1 skip) | cross-compiled (APK x86_64 + arm64 executable; not device-tested) | cross-compiled (Mach-O x86_64; not runtime-tested) | not run (no SDK) |
| Qt 6 / QML app | compiled + native-runtime-tested (Qt 6.12.1, offscreen smoke + controller tests) | compiled + native-runtime-tested (Qt 6.12.1 MinGW, Config C with libsecnet, offscreen smoke + controller tests 40 pass / 1 skip) | cross-compiled (Qt 6.12 Android, NDK r30; emulator blocked) | cross-compiled (Qt 6.10.2 macOS; no runtime) | not run |
| Encrypted vault (SQLite in-memory + BENC snapshot) | native-runtime-tested | native-runtime-tested | compiled (not runtime-tested) | compiled (not runtime-tested) | source-compatible |
| BENC v2.1.11 (FIPS 203 ML-KEM, v8 streaming + legacy v7/v6 decrypt) | compiled + native-runtime-tested (`bencMlkemHybridRoundTrip`, streaming file API, 100 MiB roundtrip, CLI interop) | compiled + native-runtime-tested (MinGW build from read-only tag export; core tests incl. ML-KEM/streaming pass) | compiled (v2.1.11 static); not runtime-tested | compiled (v2.1.11 static); not runtime-tested | not run |
| libsecnet v1.1.8 (ABI 2; TLS 1.3, discovery, relay, file) | compiled + native-runtime-tested (loopback tests incl. 100 MiB transfer) | compiled + native-runtime-tested (MinGW build from read-only tag export + OpenSSL 3.4.1; secnet tests 14/14 with `openssl` CLI on PATH for cert generation) | not built (OpenSSL not built) | not built (OpenSSL not built) | not run |
| Secure storage / keyring | Linux Secret Service (D-Bus) native-runtime-tested; fallback manual password | Windows Credential Manager adapter native-runtime-tested (`keyringVaultUnlock`: store/lookup/clear/forget/fallback) | Android Keystore adapter (Qt JNI, AES-256-GCM) compiled in APK; not runtime-tested | Apple Keychain adapter in source; not compiled/runtime-tested here | Apple Keychain adapter in source; not compiled/runtime-tested here |
| Filesystem permissions (owner-only) | native-runtime-tested (`atomicWriteAndLogPermissions`) | POSIX-only enforcement compiled out (`_WIN32`); ACL handling pending | POSIX perms apply to app-private storage; runtime not tested | POSIX perms; runtime not tested | POSIX perms; runtime not tested |
| Clipboard ownership / auto-clear | native-runtime-tested (`clipboardOwnershipTracking`, offscreen Qt) | compiled; `clipboardOwnershipTracking` passed on native Windows (offscreen clipboard) | source-compatible (Qt clipboard; lifecycle pending) | source-compatible | source-compatible |
| Auto-lock / lifecycle lock | native-runtime-tested (`autoLockTimeoutLocksVault`) | compiled; `autoLockTimeoutLocksVault` passed on native Windows | applicationStateChanged path; runtime not tested | source-compatible | source-compatible |
| QR pairing | native-runtime-tested via controller tests + OpenCV QR round-trip (loopback, not physical devices) | native-runtime-tested pairing workflow without OpenCV QR (QR round-trip skipped: OpenCV not built) | not run | not run | not run |
| File dialogs | Qt Quick Dialogs (compiled); interactive dialog flow not automated | Qt Quick Dialogs | Qt Quick Dialogs | Qt Quick Dialogs | Qt Quick Dialogs |
| Packaging | Default CPack TGZ + DEB (securitor-1.0.0) verified on Linux; optional self-contained Qt bundle (`-DSECURITOR_BUNDLE_QT=ON`) built/installed/smoked in CI; BENC/libsecnet statically linked | NOT_DONE | NOT_DONE | NOT_DONE | NOT_DONE |
| CI | GitHub Actions green 4/4 jobs: linux-core, linux-full (BENC v2.1.11 + libsecnet v1.1.8 + install smoke + CPack + bundle), linux-sanitizers (ASan/UBSan), linux-tsan (core tests) — run 51287951329 (HEAD fda45b4) | local native run only (2026-12-26, CTest 4/4); no CI job | none | none | none |

## Platform adapter status (source)

- Keyring: Linux Secret Service and Windows Credential Manager are runtime-verified; Apple Keychain and Android Keystore adapters exist in source and are reported honestly when unavailable.
- Paths: `QStandardPaths` / `SECURITOR_CONFIG_DIR`; no hardcoded developer paths in product code.
- Clipboard: Qt `QClipboard` change notifications; no platform-specific code.
- Notifications: NOT_IMPLEMENTED.
- Background operations: libsecnet worker thread; file encryption/decryption runs on an async worker thread with progress, cancel and lock cancellation (BENC v2.1.11 streaming). Encrypted crash recovery keeps drafts in the vault snapshot only (no platform temp files).

## Honest classification summary

- Native runtime verified: Linux x86_64 and Windows x64 (MinGW GCC 15.1.0, Qt 6.12.1, Config C).
- Cross-compiled (linked executable, no runtime): Android x86_64 APK + arm64 executable, macOS x86_64 Mach-O (osxcross + ld64.lld).
- Not attempted: Linux ARM64 (no aarch64-linux-gnu-g++/qemu), iOS (no iPhoneOS SDK).
- Physical two-device validated: none (B-007).
- Externally validated: none.
