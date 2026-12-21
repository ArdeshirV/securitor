# Release Readiness

Status: **NOT READY for release candidate** — core implementation and Linux verification are largely complete, but several acceptance criteria remain unverified or externally blocked.
- Ready (Linux): BENC v2.0.0 integration (ML-KEM API + container v7, legacy rejection), encrypted vault, encrypted workspace with atomic transactions + failure injection, editor workflows, messaging transport integration + retry + live loopback, clipboard ownership/auto-clear, auto-lock, keyring, owner-only permissions, TLS loopback/relay/pinning tests, packaging (TGZ/DEB) locally.
- Open acceptance gaps: B-006 large-file streaming (no BENC public streaming/file API), QR pairing not implemented, user-facing PQ key-file UX not wired, Windows/Android/macOS/iOS adapters and packaging not implemented, real two-device LAN validation pending (B-007), GitHub Actions not run remotely, formal threat model/fuzzing/sanitizer matrix incomplete.
- Not verified: physical-device validation, real LAN/WAN, cross-platform native runtime.
- Verified: Config A 3/3, B 3/3, C 4/4; core_unit 47, controller_unit 34, secnet_transport 9; full Config C ASan/UBSan 4/4; QML smoke clean (built + installed); CPack TGZ/DEB + install smoke PASS; `pairingStateMachine`, `qrCodeRoundTrip`, `pairingControllerWorkflow`, `liveTransportMessagingLoopback`, `largeFileTransferLoopback`, `fileEncryptionOver16MiB`, `mlkemKeyFileHybridWorkflow`, `bencMlkemHybridRoundTrip`.
- Resolved blockers: B-001..B-005. Open: B-006 (BENC streaming API), B-007 (two-device physical validation). See `.circular/BLOCKERS.md`.
