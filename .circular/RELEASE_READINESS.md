# Release Readiness

Status: **IMPLEMENTATION COMPLETE — PRODUCTION VALIDATION INCOMPLETE** (no release tag).
- Linux x86_64: implementation and automated verification complete against BENC v2.1.2 and libsecnet v1.1.3 — Config A 3/3, B 3/3, C 4/4 (core 49, controller 41, secnet 13, gui_smoke), ASan/UBSan 4/4, CPack TGZ/DEB 1.0.0 + installed smoke, 100 MiB streaming roundtrip (max RSS ~79 MB), remote CI green 4/4 (run 51204732526).
- Cross-compiled but NOT runtime-validated: Windows x64 (`securitor.exe`), Android x86_64 APK + arm64 executable, macOS x86_64 Mach-O. No cross-platform libsecnet/OpenSSL artifacts.
- Secure storage: Linux Secret Service runtime-tested; Windows Credential Manager, Apple Keychain and Android Keystore adapters exist in source (compiled for Windows syntax / Android build; not runtime-tested); no plaintext fallback.
- Open validation: B-007 physical two-device LAN validation; Windows/Android/macOS runtime; iOS SDK absent; OS SMS bridge deferred; workspace 16 MiB architectural cap documented (`docs/WORKSPACE_POLICY.md`).
- Resolved: B-006 for file encryption (BENC v2.1.2 streaming); B-001..B-005.
- A release tag is withheld until cross-platform and physical-device validation are available.
