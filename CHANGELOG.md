# Changelog

## 1.0.0

### Dependency updates
- BENC **v2.1.11** (tag `v2.1.11`, `832b38b`): streaming/file API, container v8, FIPS 203 ML-KEM; public API unchanged from v2.1.2; streaming compression-level validation; Windows fixes; runtime version check enforced.
- libsecnet **v1.1.8** (tag `v1.1.8`, `0b5105c`): ABI 2, 78 public `SECNET_API` functions; STUN literal-host validation, STUN source validation, session-close pending-op fix, HMAC/key wipes; API unchanged from v1.1.7.

## 1.0.0 (base) — 2026-12-21 (Linux x86_64 verified; cross-platform validation pending)

### Dependencies
- Historical: BENC v2.1.2 (`c27d5f0`) and libsecnet v1.1.3 (`8c29cbe`) were previously consumed; both were upgraded as noted above.
- BENC v2.1.11 is the pinned baseline (`find_package(benc 2.1.11 CONFIG)`).
- libsecnet v1.1.7 (tag `v1.1.7`, `0ca28b9`): ABI 2, 78 public `SECNET_API` functions; async file transfer (progress/pause/resume/cancel), IPv4/IPv6 transport, dual-stack discovery, authenticated relay, certificate pinning, STUN binding.
- CMake requires `find_package(benc 2.1.11 CONFIG)` and `find_package(secnet 1.1.8 CONFIG)`; older versions rejected.

### Added
- Encrypted vault (in-memory SQLite + BENC-sealed snapshot, atomic owner-only writes, fail-closed).
- Encrypted workspace (nested folders, sealed file contents, atomic metadata+content transactions, failure-injection rollback tests).
- Encrypted documents and message history in the vault.
- Password and hybrid (password + ML-KEM) file encryption (`.bcb` binary / `.bct` text) with explicit approval dialog and ML-KEM key-file generation.
- Encrypted crash recovery of unsaved editor drafts (in-vault `recovery-draft`, recover/discard banner; no plaintext temp files).
- Secure QR device pairing: `SECURITOR-PAIR|v1|host|port|token|expiry` short-lived one-time token over TLS, vault-persisted paired devices with revocation, OpenCV QR encode/decode with text fallback.
- Messaging envelopes `SECURITOR-MSG|v1|<id>|<body>` with `SECURITOR-ACK|v1|<id>` ACK-based Delivered state, duplicate suppression, retry, interrupted-send recovery.
- Async file transfer UI (progress, pause/resume/cancel) and 100 MiB loopback transfer test.
- SMS `.bct` payload layer (`SC1|` fragments <= 160 chars) with manual-send workflow (no OS SMS sending).
- CLI flags: `--smoke`, `--version`; CPack TGZ/DEB packaging; CI workflow (core/full/sanitizer).

### Security
- Auto-lock (inactivity + lifecycle), Linux Secret Service keyring with manual fallback, Windows Credential Manager and Apple Keychain keyring adapters (source only; not compiled here), clipboard ownership tracking and safe auto-clear, owner-only file permissions, mTLS device identity, revoked-device authorization gate, no secrets in logs.

### Known limitations
- Packaging: Linux TGZ/DEB from the Qt 6.12.1 build prefix. Default build dynamically links Qt 6.12.1 (DEB shlibdeps reflects the build host's system Qt). Optional self-contained bundle (`-DSECURITOR_BUNDLE_QT=ON`) deploys Qt libraries, QML modules, platform plugins and `$ORIGIN/../lib` RUNPATH; DEB/TGZ (~139 MB uncompressed tree) then run without Qt on `LD_LIBRARY_PATH`. BENC v2.1.11 and libsecnet v1.1.8 are statically linked.
- B-006 resolved for File Encryption via BENC v2.1.11 streaming (container v8); workspace files capped at 16 MiB (whole vault sealed snapshot). Legacy v5/v6/v7 containers still decrypt via bounded memory API (64 MiB cap).
- Linux x86_64 runtime-verified only; Windows/Android/macOS/iOS not built/runtime-tested; native secure storage not implemented on those platforms.
- B-007: physical two-device LAN validation pending.
- OS SMS transport bridge not implemented.
