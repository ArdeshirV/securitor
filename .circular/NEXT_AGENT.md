# Next Agent Instructions

## Current Status
- Branch: `main`, clean tree, `origin/main == HEAD` (fetch-verified).
- Build configs verified:
  - Default (no external deps): build PASS 0 warnings, CTest 3/3.
  - BENC_ROOT linked: build PASS 0 warnings, CTest 3/3 (BENC tests skip: probe detects B-003).
  - SECNET (package `secnet::secnet` 0.1.1 with `-DSECNET_PREFIX=...` or fallback `-DSECNET_ROOT`/`-DSECNET_LIBRARY`): build PASS 0 warnings, CTest 4/4 incl. `secnet_transport` 6 cases (loopback TLS 1.3 message+file, LAN discovery, TLS-over-relay).
  - ASan/UBSan (secnet config): all tests PASS, no sanitizer reports.
- Build command (Linux): `cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64` (append `;-DSECNET_PREFIX=...` or `-DSECNET_ROOT/-DSECNET_LIBRARY`; `-DBENC_ROOT=...`).
- Test command: `ctest --test-dir build --output-on-failure`.

## Implemented (latest)
- Real libsecnet transport `SecnetTransport`: worker thread owns `secnet_context_t`; commands for listen/connect/relay/discovery/sendMessage/receiveMessage/sendFile/receiveFile/disconnect/stop; TLS 1.3 config (CA/cert/key/SNI/pin), session establish polling, fingerprint capture, event queue drained via `QTimer`.
- Communication model `CommunicationModel` wired to controller + `CommunicationsPage` (identities, contacts, conversation, messages). Peer form: connect/listen, discovery, relay, message/file transfer, fingerprint display.
- Workspace (in-memory) controller + `WorkspacePage` (create folder/file, rename, delete, search, sort, breadcrumb, size).
- Editor: multi-tab, TXT/MD/RTF open/save (RTF convert only for disk), markdown preview, search/replace with wrap + match highlight, go-to-line, line numbers, cursor Ln/Col, undo/redo buttons, Ctrl+S/Ctrl+F, binary-file rejection, 16 MiB doc cap.
- Encryption: `BencAdapter` real API + deterministic integrity probe; `FileEncryption` 64 MiB cap, overwrite approval, symlink refusal, atomic ciphertext, direct plaintext write; FilesPage approval dialog — ALL fail-closed while B-003 open.
- SQLite: settings + recent files stores, TSV migration; fail-closed encryption workflows.
- Security: `FileEncryption` refuses symlink outputs; binary-file guard; document size cap.
- Circular records complete; `secnet::secnet` package target preferred (I-07 closed).

## Blockers
- **B-003 (P0, upstream BENC 1.10.0 `a5af239`)**: `benc_chacha20_xor` partial-block keystream defect; payloads not multiple of 64 bytes corrupt; `benc_selftest` returns unsupported. Re-check `ArdeshirV/benc` for a release fixing `benc_chacha20_xor`; verify tag/commit/headers/symbols/behavior and run Securitor BENC integration tests before enabling encryption workflows. Do NOT modify BENC or copy local patch.
- **B-002 (RESOLVED)**: libsecnet 0.1.1 verified (build clean; tests green; Securitor integrated).

## Next Recommended Tasks (priority order)
1. Re-check BENC upstream for ChaCha20 fix; when published, verify release and enable T-013/T-014/T-015 (encryption), T-016/T-017 (encrypted workspace), T-020 (encrypted recovery), T-025 (`.bct` SMS payload).
2. Encrypted workspace persistence + metadata protection (after BENC fix).
3. Clipboard encrypt/decrypt workflow (after BENC fix); lock/auto-lock with platform secure storage.
4. Peer pairing/fingerprint confirmation UI (I-09); editor encoding selection (I-08); real LAN/WAN verification (I-04).
5. Platform adapters: Android (Keystore/SMS permissions), macOS/iOS (Keychain/share), Windows; packaging.

## Repository Isolation (CRITICAL)
- Modify only `ArdeshirV/securitor`. Never modify `ArdeshirV/benc` or `ArdeshirV/secnet`.
