# Changelog

## 1.0.0

### Dependency updates
- BENC **v2.1.11** (tag `v2.1.11`, `832b38b`): public API unchanged from v2.1.2 (streaming/file API, container v8, ML-KEM), Windows analyzer/platform fixes; compression-level validation for streaming; runtime version check enforced.

## 1.0.0 (base) — 2026-12-21 (Linux x86_64 verified; cross-platform validation pending)

### Dependencies
- BENC v2.1.2 (`v2.1.2`, `c27d5f0`): container format v7, FIPS 203 ML-KEM-512/768/1024, hybrid password + ML-KEM mode; legacy Kyber v5/v6 rejected with a clear unsupported-format error.
- BENC v2.1.11 is the pinned baseline (`find_package(benc 2.1.11 CONFIG)`).
- libsecnet v1.1.7 (annotated tag `v1.1.7` -> `4636918`; release records `37d3183`): ABI 2, 77 public `SECNET_API` functions; async file transfer (progress/pause/resume/cancel), IPv4/IPv6 transport, dual-stack discovery (IPv4 broadcast + IPv6 loopback/link-local multicast), authenticated relay, certificate pinning.
- CMake requires `find_package(benc 2.1.11 CONFIG)` and `find_package(secnet 1.1.7 CONFIG)`; older versions rejected.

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
- Packaging: Linux TGZ/DEB from the Qt 6.12.1 build prefix. Default build dynamically links Qt 6.12.1 (DEB shlibdeps reflects the build host's system Qt). Optional self-contained bundle (`-DSECURITOR_BUNDLE_QT=ON`) deploys Qt libraries, QML modules, platform plugins and `$ORIGIN/../lib` RUNPATH; DEB/TGZ (~139 MB uncompressed tree) then run without Qt on `LD_LIBRARY_PATH`. BENC v2.1.11 and libsecnet v1.1.7 are statically linked.
- B-006 resolved for File Encryption via BENC v2.1.2 streaming (container v8); workspace files capped at 16 MiB (whole vault sealed snapshot). Legacy v5/v6/v7 containers still decrypt via bounded memory API (64 MiB cap).
- Linux x86_64 runtime-verified only; Windows/Android/macOS/iOS not built/runtime-tested; native secure storage not implemented on those platforms.
- B-007: physical two-device LAN validation pending.
- OS SMS transport bridge not implemented.
