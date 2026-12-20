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

## B-003 — BENC ChaCha20 partial-block keystream defect (blocking T-013/T-015 file encryption)
- Affected dependency: BENC (`ArdeshirV/benc`), committed HEAD `a5af239` (v1.10.0), re-inspected 2026-12-20. Working tree contains **uncommitted WIP** touching `benc_crypto.c` (fixes `benc_chacha20_xor` partial block) and other files; not a release, not usable as dependency. Committed HEAD remains defective and is what Securitor tests against (`git archive HEAD` → probe fails deterministically).
- Defect: `benc_chacha20_init()` sets `c->pos = 64` without generating a keystream block. `benc_chacha20_xor()` only calls `chacha20_block()` in the `n >= 64` loop; its tail loop `while (n) { *d++ ^= c->ks[c->pos++]; ... }` reads uninitialized `ks` bytes for the final partial block.
- Observed effects (raw BENC API, independent of Securitor):
  - Payloads < 64 bytes are encrypted with uninitialized keystream → corrupted ciphertext that still decrypts (XOR with same garbage) → round-trip "succeeds" on the same heap state but decrypted bytes are corrupted when heap state differs.
  - Deterministic repro: 14-byte payload encrypt→decrypt returns `1 2 3 4 5 6 7 8 201 11 11 12 13 14` instead of `1..14`; adapter ciphertext differs from raw ciphertext and fails cross-decryption.
  - `benc_encrypt_string` ciphertext (text format) fails to decrypt (`BENC_E_AUTH`/error).
  - `benc_selftest()` returns `BENC_E_UNSUPPORTED` (-7), so the library's own selftest cannot catch it.
- Verification of root cause (read-only, temp copies only; dependency untouched):
  - `benc-chacha20` patched copy in `/tmp/benc-patched` (adds block generation before tail loop) → 20/20 round-trips OK; original → failures on every non-64-multiple size.
- Securitor mitigation: `BencAdapter::capabilities()` runs an integrity probe (`integrityProbe()`: encrypt/decrypt 14/31/63/65-byte payloads, verify ciphertext does not contain plaintext, exact round-trip). When it fails, memory/file APIs report `Unavailable` with the exact reason, and encryption/decryption return explicit errors. No substitute crypto.
- Required upstream fix: in `benc_chacha20_xor()`, generate and store a block (`chacha20_block`, increment counter, fill `ks`, set `pos = 0`) before the tail loop (and set `pos` consistently). Also make `benc_selftest()` exercise round-trip.
- Impact: T-013/T-014/T-015 (file encryption UI added but disabled at runtime by probe), T-025 payload encryption, and any encrypted workspace work remain blocked until BENC fixes the defect.
