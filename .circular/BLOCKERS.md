# Blockers

## B-001 — RESOLVED: BENC public API now available (v1.10.0)
- Affected dependency: BENC (`ArdeshirV/benc`), libbenc VERSION 1.10.0, HEAD `a5af239`, re-inspected 2026-12-19.
- Previous state: Public headers untracked/ignored; library exported no public API symbols.
- Current state: All public headers tracked in git (`libbenc/include/benc/benc.h`, `benc_crypto.h`, `benc_export.h`, `benc_kem.h`, `benc_platform.h`, `benc_tar.h`, `benc_version.h`, `benc_codecs.h`).
- Verified exported symbols: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_opts_init`, `benc_decrypt_opts_init`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free`, `benc_buf_free_secure`, `benc_strerror`, `benc_selftest`, `benc_encrypt_bound`, `benc_encrypt_into`, `benc_decrypt_into`, `benc_container_verify`.
- Evidence command: `nm -g libbenc/dist/native/libbenc.a | grep -E " benc_(encrypt|decrypt|buf_free|container_info|selftest|strerror|encrypt_opts_init|decrypt_opts_init|encrypt_string|decrypt_string)"` → all symbols present.
- Impact: BENC integration (Milestone 4) is now UNBLOCKED. Encrypted workspace, file encryption, SMS/communication payload encryption can proceed.
- Securitor action: Implement `src/infrastructure/benc_adapter.cpp` to wrap BENC public API behind Securitor-owned interface.

## B-002 — PARTIALLY RESOLVED: libsecnet APIs advanced; committed HEAD not green on this host
- Affected dependency: libsecnet (`ArdeshirV/secnet`), committed HEAD `e6f86e4`, re-inspected 2026-12-20. (Earlier: `6541402`, `298d968`, `27496ff`.)
- Public API present at HEAD (read-only `git show HEAD:include/secnet/secnet.h`; 48 exported session/transfer/file/discovery/relay/peer/TLS symbols):
  - TLS 1.3 / mTLS, peer identity, sessions (`secnet_session_create/establish/close`)
  - Transfer (`secnet_transfer_*`), file transfer (`secnet_file_run`, `secnet_file_*`)
  - LAN discovery (`secnet_discovery_*`), relay (`secnet_relay_*`)
- Verification (out-of-tree `git archive HEAD` export in `/tmp/secnet-head3`; dependency never modified):
  - Default build FAILS: `src/core/peer.c:197,201` `-Werror=stringop-truncation`. Dependency hard-codes `-Werror` for all targets.
  - With `-Werror` stripped via wrapper compiler, build PASSES; library exports 48 expected symbols.
  - Tests: `core_unit`, `peer_session_tests`, `discovery_tests`, `file_tests`, `relay_tests`, `mtls_tests`, `session_close_tests` PASS; `tcp_integration`, `async_framing`, `tls_integration`, `transfer_tests` produce no output and exceed 15 s (hang/timeout on this host).
- Consequence: end-to-end libsecnet verification from Securitor not yet possible. Dependency-side defects; do not modify secnet. Report upstream.
- Securitor status: `SecnetAdapter::status()` reports link state/version and honest "not wired" detail; runtime networking not enabled (T-021/T-022 blocked).


## B-003 — BENC ChaCha20 partial-block keystream defect (blocking T-013/T-015 file encryption)
- Affected dependency: BENC (`ArdeshirV/benc`), committed HEAD `a5af239` (v1.10.0), inspected 2026-12-19.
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
