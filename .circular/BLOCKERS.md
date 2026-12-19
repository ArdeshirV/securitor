# Blockers

## B-001 — RESOLVED: BENC public API now available (v1.10.0)
- Affected dependency: BENC (`ArdeshirV/benc`), libbenc VERSION 1.10.0, HEAD `a5af239`, re-inspected 2026-12-19.
- Previous state: Public headers untracked/ignored; library exported no public API symbols.
- Current state: All public headers tracked in git (`libbenc/include/benc/benc.h`, `benc_crypto.h`, `benc_export.h`, `benc_kem.h`, `benc_platform.h`, `benc_tar.h`, `benc_version.h`, `benc_codecs.h`).
- Verified exported symbols: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_opts_init`, `benc_decrypt_opts_init`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free`, `benc_buf_free_secure`, `benc_strerror`, `benc_selftest`, `benc_encrypt_bound`, `benc_encrypt_into`, `benc_decrypt_into`, `benc_container_verify`.
- Evidence command: `nm -g libbenc/dist/native/libbenc.a | grep -E " benc_(encrypt|decrypt|buf_free|container_info|selftest|strerror|encrypt_opts_init|decrypt_opts_init|encrypt_string|decrypt_string)"` → all symbols present.
- Impact: BENC integration (Milestone 4) is now UNBLOCKED. Encrypted workspace, file encryption, SMS/communication payload encryption can proceed.
- Securitor action: Implement `src/infrastructure/benc_adapter.cpp` to wrap BENC public API behind Securitor-owned interface.

## B-002 — PARTIALLY RESOLVED: libsecnet APIs have advanced, but committed HEAD fails to build
- Affected dependency: libsecnet (`ArdeshirV/secnet`), committed HEAD `6541402` (Stage 4: File Transfer), re-inspected 2026-12-19.
- Public API present at HEAD (read-only `git show HEAD:include/secnet/secnet.h`):
  - TLS 1.3, peer identity, sessions (`secnet_session_create/establish/close`)
  - Transfer (`secnet_transfer_create/destroy/send/recv/pause/resume/cancel`, `secnet_file_run`, `secnet_file_*`)
  - LAN discovery (`secnet_discovery_config_init`, `secnet_discovery_start`)
- Build verification (out-of-tree export of committed HEAD in `/tmp/secnet-head2`, never modifying the dependency):
  - `cmake` configure OK; build FAILS: `src/core/peer.c:170,174` `-Werror=stringop-truncation` (dependency uses `-Werror`; overriding C flags does not remove it). All 9 tests Not Run.
- Consequence: cannot yet verify libsecnet end-to-end from Securitor. This is a dependency-side build defect; do not modify secnet. Record for upstream.
- Securitor status: `SecnetAdapter::status()` reports link state/version only; no runtime networking integration (T-021/T-022 still pending).
