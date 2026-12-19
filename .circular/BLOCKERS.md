# Blockers

## B-001 — RESOLVED: BENC public API now available (v1.10.0)
- Affected dependency: BENC (`ArdeshirV/benc`), libbenc VERSION 1.10.0, HEAD `a5af239`, re-inspected 2026-12-19.
- Previous state: Public headers untracked/ignored; library exported no public API symbols.
- Current state: All public headers tracked in git (`libbenc/include/benc/benc.h`, `benc_crypto.h`, `benc_export.h`, `benc_kem.h`, `benc_platform.h`, `benc_tar.h`, `benc_version.h`, `benc_codecs.h`).
- Verified exported symbols: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_opts_init`, `benc_decrypt_opts_init`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free`, `benc_buf_free_secure`, `benc_strerror`, `benc_selftest`, `benc_encrypt_bound`, `benc_encrypt_into`, `benc_decrypt_into`, `benc_container_verify`.
- Evidence command: `nm -g libbenc/dist/native/libbenc.a | grep -E " benc_(encrypt|decrypt|buf_free|container_info|selftest|strerror|encrypt_opts_init|decrypt_opts_init|encrypt_string|decrypt_string)"` → all symbols present.
- Impact: BENC integration (Milestone 4) is now UNBLOCKED. Encrypted workspace, file encryption, SMS/communication payload encryption can proceed.
- Securitor action: Implement `src/infrastructure/benc_adapter.cpp` to wrap BENC public API behind Securitor-owned interface.

## B-002 — PARTIALLY RESOLVED: libsecnet now has TLS and peer support
- Affected dependency: libsecnet (`ArdeshirV/secnet`), HEAD `298d968` (Stage 2: Peer Identity and Session Management), re-inspected 2026-12-19.
- Previous state: Only core context API, framing codec, POSIX TCP listen/connect/send/recv.
- Now available:
  - TLS 1.3: `secnet_tls_context_t`, `secnet_tls_config_t`, `secnet_tls_config_init`, `secnet_tls_context_create`, `secnet_tls_context_destroy`, `secnet_connection_start_tls`, `secnet_connection_shutdown_tls`, `secnet_connection_tls_established` (via OpenSSL 3)
  - Peer identity: `secnet_peer_t`, `secnet_peer_create`, `secnet_peer_destroy`, `secnet_peer_get_info`, `secnet_peer_set_connection`, `secnet_peer_set_tls_context`, `secnet_peer_get_connection`
  - Session: `secnet_session_t` type defined
  - TCP: listen, connect, send, recv, send_frame, recv_frame, send_async
  - Event loop: `secnet_context_poll`, `secnet_set_event_callback`, `secnet_operation_cancel`
- Still missing:
  - LAN peer discovery: No discovery API in public header
  - File/message transfer: `src/core/transfer.c` exists (untracked) but not in public header
  - Relay/NAT traversal: Not in public header
  - Cross-platform execution: Not yet verified (Linux only)
- Impact: TLS/session integration (T-022) is now UNBLOCKED. P2P discovery, file transfer, relay remain blocked.
- Securitor action: Update `src/infrastructure/secnet_adapter.cpp` to expose TLS and peer capabilities. Discovery/transfer remain blocked pending dependency updates.
