# Dependencies

Securitor consumes only published public APIs of independent dependency repositories.
Dependency repositories are never modified, built into, or cleaned from this repository.
Build dependency artifacts from a read-only `git archive HEAD` export into a temporary directory.

## BENC (`ArdeshirV/benc`)
- Local checkout: path to a read-only `ArdeshirV/benc` clone (never modified or built in place)
- Consumed version: **v2.1.11** (release tag `v2.1.11`, commit `832b38b`; clean-origin `git archive HEAD` export, local working tree had only README edits which are not part of the build)
- Public API used (`<benc/benc.h>`, `<benc/benc_mlkem.h>`, `<benc/benc_crypto.h>`):
  - `benc_encrypt`, `benc_decrypt`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`
  - `benc_encrypt_opts_init`, `benc_decrypt_opts_init`, `benc_buf_free`, `benc_buf_free_secure`
  - `benc_version`, `benc_abi_version`, `benc_strerror`
  - `benc_mlkem_is_valid`, `benc_mlkem_check_public_key`, `benc_mlkem_check_secret_key`, `benc_mlkem_keygen`, `benc_mlkem_name`, `benc_mlkem_public_key_len`, `benc_mlkem_secret_key_len`
- Container format: v8 streaming (binary `.bcb`), v7/v6 legacy decryption. v5/v6 (legacy Kyber round-3) containers are rejected by BENC 2.1.11 with `BENC_E_UNSUPPORTED`; Securitor maps this to a clear unsupported-format error ("re-encrypt with BENC 2.1.11") and never reinterprets legacy containers as ML-KEM.
- FIPS 203 ML-KEM: ML-KEM-512/768/1024 via vendored mlkem-native v2.1.0. Securitor integrates keygen + hybrid mode (password + ML-KEM) in `BencAdapter`, verified by `bencMlkemHybridRoundTrip`. No FIPS 140/NIST validation claim is made.
- Securitor build: `find_package(benc 2.1.11 CONFIG)` via `BENC_PREFIX` (official package `benc::benc`, verified install `/tmp/benc-2111-inst` built from the v2.1.11 release export). Fallback `BENC_ROOT` requires `BENC_VERSION_MAJOR == 2` and patch >= 11. Without BENC, `BencAdapter` reports `Unavailable` and no substitute crypto is used.
- Verification evidence: export build/install PASS; `core_unit` 45/45 (incl. `bencEncryptDecryptRoundTrip` with container version 7 and `bencMlkemHybridRoundTrip` for all three parameter sets, key encode/parse, wrong password/wrong key rejection, mismatched public key rejection, legacy v5 rejection); Config A 3/3, B 3/3, C 4/4.
- Known upstream limits: BENC v2.1.11 exposes the streaming/file API (`benc_encrypt_file`/`benc_decrypt_file`/`benc_*_stream`, container v8) which Securitor FileEncryption uses with bounded memory; the memory API (`benc_encrypt`/`benc_decrypt`) still takes whole buffers and is used only for legacy v5/v6/v7 decrypt (64 MiB cap); custom allocators remain unsupported; `benc_mlkem_fingerprint` exists but is not yet surfaced in Securitor UI.
- Previous versions: v1.11.1 (`fb956f9`) was verified earlier (legacy Kyber round-3, container v6); replaced by v2.1.11. B-003 (v1.10.0 ChaCha20 partial-block defect) is resolved upstream and the obsolete probe was removed.

## libsecnet (`ArdeshirV/secnet`)
- Local checkout: path to a read-only `ArdeshirV/secnet` clone (never modified or built in place)
- Consumed version: **v1.1.8** (annotated tag `v1.1.8` -> commit `0b5105c`); installed prefix used for verification `/tmp/sn118-inst` (`secnet::secnet` CMake package, ABI 2, 78 exported `SECNET_API` symbols, static + shared; upstream 31/31 tests PASS from read-only `v1.1.8` export).
- v1.1.8 changes relevant to Securitor: hardened async transfer state machine (one bounded step per poll, partial-frame retention, cancel in all non-terminal states, pause/resume restoring exact state, malformed META rejection, stale `.part` cleanup, publish-once guard, lost final ACK after verified publication no longer rolls back COMPLETED), 64-bit overflow-safe offset/total arithmetic, zero-length async transfer, IPv6 discovery malformed-packet sweep/multi-peer dedupe/repeated start-stop, Windows publication security; API/ABI unchanged (77 symbols, ABI 2).
- Async transfer / IPv6 APIs introduced in v0.3.2 and carried in v1.1.8: async file transfer (`secnet_file_start_async/poll_async/pause_async/resume_async/async_state_of`) driven on the worker thread with progress callback and pause/resume/cancel; IPv6 UDP transport + dual-stack discovery (`::1` / `ff02::1` multicast, link-local zone suffix preserved via `getaddrinfo`).
- CMake pins `find_package(secnet 1.1.8 CONFIG)`; fallback `SECNET_ROOT` rejects headers older than 1.1.8 (major 1, minor 1, patch >= 8). Runtime test in `test_secnet_transport` asserts `secnet_version() == "1.1.8"` and `secnet_abi_version() == 2`.
- Public API used by `SecnetTransport`: `secnet_create/start/stop/destroy`, `secnet_listen`, `secnet_listener_accept`, `secnet_connect`, `secnet_peer_create/set_connection/set_tls_context/get_info`, `secnet_session_create/establish/destroy`, `secnet_tls_config_init/tls_context_create/tls_context_destroy`, `secnet_connection_send_frame/recv_frame`, `secnet_file_config_init/file_create/file_run/get_info/destroy`, `secnet_context_poll`, `secnet_connection_close`, `secnet_status_string`, `secnet_version`, discovery and authenticated relay APIs.
- Verification: Securitor `secnet_transport` 14/14 (availability, TLS message+file round trip, LAN discovery loopback, relay TLS message round trip, relay wrong-secret rejection, pinned fingerprint mismatch rejection, async transfer progress/pause/resume/cancel and failure-does-not-report-completion, IPv6 transport) plus controller live two-controller loopback test. Linux x86_64 loopback only; real LAN/WAN and physical device validation pending.

## Qt
- Qt 6.12.1 (tested with Qt 6.12.1 at a local install prefix, e.g. `$QT_ROOT`); `LD_LIBRARY_PATH=$QT_ROOT/lib` required for `rcc` and test binaries; `QT_QPA_PLATFORM=offscreen` for headless tests/smoke.

## SQLite
- System SQLite via `SQLite::SQLite3`; in-memory databases (`:memory:`, `temp_store=MEMORY`, `journal_mode=MEMORY`) for the encrypted vault.

## Update process
When a dependency version is updated: inspect the published public interface from a clean export (never modify the dependency repository), update only Securitor's adapter/build configuration/tests/docs, record exact version/commit/evidence in `.circular/TESTS.md` and `.circular/context.json`, and commit/push.
