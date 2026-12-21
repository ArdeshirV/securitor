# Blockers

## B-001 — RESOLVED: BENC public API now available (v1.10.0)
- Affected dependency: BENC (`ArdeshirV/benc`), libbenc VERSION 1.10.0, HEAD `a5af239`, re-inspected 2026-12-19.
- Previous state: Public headers untracked/ignored; library exported no public API symbols.
- Current state: All public headers tracked in git (`libbenc/include/benc/benc.h`, `benc_crypto.h`, `benc_export.h`, `benc_kem.h`, `benc_platform.h`, `benc_tar.h`, `benc_version.h`, `benc_codecs.h`).
- Verified exported symbols: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_opts_init`, `benc_decrypt_opts_init`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free`, `benc_buf_free_secure`, `benc_strerror`, `benc_selftest`, `benc_encrypt_bound`, `benc_encrypt_into`, `benc_decrypt_into`, `benc_container_verify`.
- Evidence command: `nm -g libbenc/dist/native/libbenc.a | grep -E " benc_(encrypt|decrypt|buf_free|container_info|selftest|strerror|encrypt_opts_init|decrypt_opts_init|encrypt_string|decrypt_string)"` → all symbols present.
- Impact: BENC integration (Milestone 4) is now UNBLOCKED. Encrypted workspace, file encryption, SMS/communication payload encryption can proceed.
- Securitor action: Implement `src/infrastructure/benc_adapter.cpp` to wrap BENC public API behind Securitor-owned interface.

## B-002 — RESOLVED: libsecnet HEAD builds and is integrated
- Affected dependency: libsecnet (`ArdeshirV/secnet`), HEAD `7a07d98` (v0.2.3), verified 2026-12-20 in read-only temp exports `/tmp/sn6` (and `/tmp/sn5` at `f284a9f`).
- Upstream verification (v0.2.4 `8ff1905`): clean configure+build PASS; CTest 15/15 PASS. Securitor built against v0.2.4: 0 warnings, CTest 4/4 PASS incl. `secnet_transport` 8 cases (TLS loopback message/file with SHA-256, discovery, authenticated relay, wrong-secret rejection, pinned fingerprint mismatch rejection).
- Public API used by Securitor (real calls, no stubs): `secnet_create/start/stop/destroy`, `secnet_listen`, `secnet_listener_accept`, `secnet_connect`, `secnet_peer_create/set_connection/set_tls_context/get_info`, `secnet_session_create/establish/destroy`, `secnet_tls_config_init/tls_context_create/tls_context_destroy`, `secnet_connection_send_frame/recv_frame`, `secnet_file_config_init/file_create/file_run/get_info/destroy`, `secnet_context_poll`, `secnet_connection_close`, `secnet_status_string`, `secnet_version`.
- Securitor integration: `SecnetTransport` (worker thread owns one `secnet_context_t`, blocking I/O off the UI thread, event queue drained on the UI thread via `QTimer`). TLS 1.3 loopback verified: connect/listen, session establish, fingerprint capture (client verifies server), framed message exchange, framed file transfer byte-for-byte, clean disconnect/stop. LAN discovery wired and loopback-verified (broadcast SNPD).
- Verified limits: loopback only (not real LAN/WAN); discovery and relay APIs exist upstream but are not wired into Securitor (no UI); callbacks execute in worker thread, bridged via queue; single-thread-per-context contract respected.
- CMake: `SECNET_ROOT`/`SECNET_LIBRARY` opt-in; links `OpenSSL::SSL OpenSSL::Crypto` (required by secnet TLS build); default no-secnet build remains valid.

## B-003 — RESOLVED: BENC v1.11.0 fixed ChaCha20 partial-block defect
- Dependency: BENC (`ArdeshirV/benc`), tag `v1.11.0` (commit `ed56487`), HEAD `d511433`, verified 2026-12-20 via read-only `git archive HEAD` export (`/tmp/benc-111`).
- Upstream verification: clean build PASS; `make test` 109/109 PASS; deterministic differential probe (64 vs 63 zero bytes) diff=0; `benc_selftest` = 0 "all checks passed"; `benc_version()` = "1.11.0".
- Securitor integration: `BENC_PREFIX` CMake package (`find_package(benc CONFIG)` → `benc::benc`, v1.11.0) preferred, fallback `BENC_ROOT`/`BENC_LIBRARY_FILE`. Integrity probe passes; `bencEncryptDecryptRoundTrip`, `encryptDecryptFileWorkflow` run (no skip); string round-trip verified incl. Unicode.
- Compatibility note: BENC v1.10.0 private memory-format containers are not recoverable by v1.11.0 (upstream report). Securitor never shipped encrypted data (fail-closed), so no legacy migration required — documented in `DATA_PROTECTION.md`.
- Remaining upstream limits (honest): memory API has no PQ/hybrid, no custom allocators, no random-access/page encryption.



## B-004 — BENC FIPS 203 ML-KEM not released (upstream)
- Dependency: BENC (`ArdeshirV/benc`), HEAD `fb956f9` (v1.11.1), inspected 2026-12-20.
- Finding: `vendor/kyber/` is legacy Kyber round-3 (README: "not the final FIPS 203 KDF, so keys are not interchangeable"). No ML-KEM-512/768/1024 API; header still uses `BENC_KEM_*` with Kyber round-3 sizes (1184/2400/1088); `kem_alg` numeric field only. No ML-KEM naming in API/CLI.
- Consequence: Securitor cannot migrate to FIPS 203 ML-KEM; current integration uses password-based BENC containers only, does not use or advertise Kyber as ML-KEM. BencAdapter is the isolation point.
- Required upstream: FIPS 203 ML-KEM-512/768/1024 public API named ML-KEM, container formats, tests (KATs), package.
- Independent work continues: auto-lock, clipboard guard, libsecnet upgrades, UI completion.

## B-005 — BENC working tree inconsistent (read-only observation)
- `/home/asohishn/Documents/Projects/C-C++/Plain C++/benc` has uncommitted ML-KEM work (benc_mlkem.h/c, vendor/mlkem-native) and its rebuilt `libbenc/dist/native/libbenc.a` returns `BENC_E_INVALID_ARG` (-3) for `benc_encrypt` on all sizes.
- Released tag `v1.11.1` (`fb956f9`) exported read-only to `/tmp/benc-111` works (`benc_encrypt` returns 0 for >=1 byte). Securitor verification uses that export; no BENC file modified.
- Upstream needed: commit/publish consistent BENC tree; released FIPS 203 ML-KEM remains absent (B-004 open).
