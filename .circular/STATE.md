# State

- Version: 1.0.0 (no tag yet — Linux x86_64 verified, production validation incomplete)
- Branch: main
- Last verified code HEAD: `d55aea3` (origin/main synced)
- Platform: Linux x86_64 (Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`); other platforms not built/runtime-tested.

## Dependencies (current)
- BENC **v2.0.0** (tag `v2.0.0`, commit `bc7f688`) — FIPS 203 ML-KEM-512/768/1024, container v7. Built from read-only `git archive HEAD` export to `/tmp/benc-200-inst`; CMake `find_package(benc 2.0.0 CONFIG)` via `BENC_PREFIX`. Legacy Kyber v5/v6 rejected as unsupported. B-004/B-005 RESOLVED.
- libsecnet **v1.0.3** (tag `v1.0.3` -> `f98b2ba`) — installed `/tmp/sn103-inst`, `secnet::secnet` package (ABI 2, 77 symbols); upstream 27/27 tests; 13/13 Securitor transport tests (async transfer progress/pause/resume/cancel/resume, IPv6 transport, dual-stack discovery), controller live loopback with envelope/ACK. CMake requires >= 1.0.3 and rejects older versions. v1.0.3 carries 1.0.1 security fixes (TLS server_name overread, blocking cancel from last chunk, META length parity, relay accounting, Windows SO_EXCLUSIVEADDRUSE).

## Implemented and verified (Linux)
- Encrypted vault: in-memory SQLite (`:memory:`, no disk WAL/SHM/journal), BENC-sealed v7 snapshot written atomically with owner-only permissions; wrong password/tamper fail closed. Holds settings, recent files, comm metadata + message bodies, workspace hierarchy + sealed file content, vault documents.
- BENC adapter: password memory API + functional v7 probe, `mlkemAvailable`, ML-KEM keygen/hybrid encrypt-decrypt, key file parse/encode (raw binary + base64), containerInfo (version/mode/mlkemParamSet), legacy-format error mapping. No crypto implemented in Securitor.
- File encryption: `.bcb`/`.bct` workflows with approval dialog, overwrite refusal, symlink refusal, 64 MiB cap, atomic writes; whole-file in-memory (BENC public API has no streaming/file API — B-006).
- Workspace: hierarchy + sealed content in vault, atomic metadata+content transactions, failure-injection rollback tests (persist/seal/unseal/SQLite mid-transaction/delete rollback), honest failure reporting; 16 MiB workspace file cap.
- Editor: TXT/MD/RTF, multi-tab, Markdown preview, search/replace, go-to-line, encoding detection/save (UTF-8/UTF-16LE/BE/Latin-1), line endings, binary rejection, 16 MiB cap, modified-tab close decision, external-change guard.
- Communication: identities/contacts/conversations/messages in vault; `commSendMessage` via libsecnet when Connected (Queued offline, Failed on error), inbound frames persisted to active conversation, `commRetryMessage` (no duplicate resend, honest refusals), state labels + Retry UI; live two-controller TLS loopback test.
- Transport: worker-thread libsecnet TLS 1.3 loopback (message/file/discovery/relay auth/pin mismatch/wrong-secret rejection), certificate fingerprint display + verify + pinned connect + reconnect.
- Security: auto-lock (inactivity + lifecycle), keyring (Linux Secret Service), clipboard ownership tracking (Qt clipboard change releases ownership and cancels auto-clear; editor Ctrl+C/X via `copySecureText`; `ClipboardGuard`), owner-only file permissions for vault/containers/settings/logs, no secrets in logs.
- SMS payload: fragmentation/reassembly/CRC/duplicate/missing/corruption detection; encrypted `.bct` production and OS SMS bridge NOT_IMPLEMENTED.
- Packaging: Linux desktop entry/icon + CPack TGZ/DEB; CI workflow config exists (GitHub Actions NOT run remotely).

## Verification (current HEAD with BENC 2.0.0 + secnet 0.2.26)
- Config A (no deps): build PASS 0 warnings; CTest 3/3.
- Config B (BENC 2.0.0): build PASS 0 warnings; CTest 3/3.
- Config C (BENC 2.0.0 + secnet 1.0.3 + OpenCV 4.10): build PASS 0 warnings; CTest 4/4 (core_unit 48, controller_unit 40, secnet_transport 13, gui_smoke); remote CI green 4/4 (run 50987705733); ASan/UBSan 4/4 (re-verify after 1.0.3); CPack TGZ/DEB + installed smoke PASS.
- CI: GitHub Actions verified 4/4 jobs (run 50929565613).
- Run notes: exports `LD_LIBRARY_PATH=<Qt>/lib`; tests use `QT_QPA_PLATFORM=offscreen`.

## Blockers / not done
- B-006: no public BENC streaming/file API → large files (>16 MiB workspace, whole-file FileEncryption) cannot be bounded-memory; no progress/cancellation via memory API progress callback (not invoked upstream).
- B-007: real two-device LAN validation pending (no second device/network).
- QR pairing, user-facing PQ key-file UX, Windows/Android/macOS/iOS adapters/packaging, real GitHub Actions run, formal threat model/fuzzing: NOT DONE.
- B-001/B-002/B-003/B-004/B-005 RESOLVED (see BLOCKERS.md).
