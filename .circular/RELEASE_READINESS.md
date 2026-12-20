# Release Readiness

Status: **BLOCKED** (upstream P0) — NOT RELEASABLE.
- P0: B-003 upstream BENC ChaCha20 partial-block keystream defect; all content encryption fail-closed.
- Blocked workflows: encrypted workspace persistence, file encrypt/decrypt activation, clipboard encryption, SMS `.bct` payload, encrypted recovery.
- Verified on Linux only: Qt Quick app builds/runs, editor (TXT/MD/RTF), search/replace, recent files, SQLite settings/recent, in-memory workspace, libsecnet TLS 1.3 loopback messaging/file transfer/discovery/relay (loopback).
- Not verified: LAN/WAN networking, Windows/macOS/Android/iOS builds/runtime, packaging, platform secure storage.
