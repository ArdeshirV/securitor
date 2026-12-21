# Priorities

P0 — Critical (security/data integrity)
- RESOLVED: B-001..B-005 (BENC 2.0.0, ML-KEM, v7; libsecnet 0.2.26; ChaCha20 fix).
- Open: B-006 BENC streaming/file API (upstream; bounded-memory large files).

P1 — High (core workflows)
- Large-file workflow within public API limits (done: 20 MiB FileEncryption, 100 MiB network transfer); unbounded workspace files blocked B-006.
- Real two-device LAN validation (blocked B-007).

P2 — Medium
- Platform adapters Windows/Android/macOS/iOS; secure storage per platform.
- Fuzzing/formal threat review; SMS bridge; automatic crash recovery.

P3 — Low
- UI polish, packaging for non-Linux platforms.
