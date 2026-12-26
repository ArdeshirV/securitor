# Release Readiness

Status: **IMPLEMENTATION COMPLETE — PRODUCTION VALIDATION INCOMPLETE** (no release tag).

## Verified state (2026-12-23, Linux x86_64, Qt 6.12.1)
- Dependencies: **BENC v2.1.11** (release tag `v2.1.11`, `832b38b`, read-only export `/tmp/benc-2111-inst`);
  **libsecnet v1.1.8** (tag `v1.1.8`, `0b5105c`, ABI 2, 78 symbols, `/tmp/sn118-inst`). CMake pins 2.1.11 / 1.1.8.
- Config A (no deps): 3/3.
- Config B (BENC 2.1.11): 3/3.
- Config C (BENC 2.1.11 + libsecnet 1.1.8): 4/4 — core 48+1 skip, controller 41, secnet 14, gui_smoke.
- ASan + UBSan: 4/4.
- CI green 4/4 at BENC v2.1.11 + libsecnet v1.1.8 (run 51287951329 at `fda45b4`; earlier 51249375661, 51286288245, 51259125563, 51263349100, 51238627824).
- CPack TGZ/DEB 1.0.0 + installed smoke previously verified; self-contained Qt bundle built/installed/smoked in CI;
  100 MiB streaming roundtrip (max RSS ~79 MB); BENC CLI interop both directions.

## Cross-platform (built, NOT runtime-validated)
- Windows x64 MinGW `securitor.exe`; Windows Qt-free core tests under Wine (47 pass, 2 skip);
  Windows controller tests under Wine (36 pass, 5 skip) — static build only, not native Windows.
- Android x86_64 APK + arm64 executable (emulator blocked: no KVM/incomplete emulator package).
- macOS x86_64 Mach-O cross-build only.
- Secure storage: Linux Secret Service runtime-tested; Windows Credential Manager, Apple Keychain,
  Android Keystore adapters exist in source only (compiled where applicable, not runtime-tested).

## Open validation (external infrastructure)
- B-007: physical two-device LAN validation (no second device/network); procedure in
  `docs/TWO_DEVICE_VALIDATION.md`.
- Native Windows/Android/macOS/iOS runtime; iOS SDK absent.
- OS SMS bridge deferred (BENC `.bct` payload + `SC1|` fragmentation layer implemented).
- Workspace 16 MiB architectural cap (`docs/WORKSPACE_POLICY.md`).

## Resolved
- B-001..B-006 (BENC streaming file API in v2.1.11; v8 container; legacy v5/v6/v7 bounded-memory
  decrypt 64 MiB cap).
- Message retry bound (5 attempts) with persisted retry count + schema migration.
- Password copies wiped after use; keyring-held password zeroed; async worker and relay secret temporaries wiped.

A release tag is withheld until cross-platform and physical-device validation are available.
