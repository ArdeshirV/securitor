# Security Model

## Principles
- All content encryption/decryption must use BENC's verified public API. No duplicate crypto in Securitor.
- No plaintext temporary files without explicit user consent.
- No plaintext autosave or crash recovery: crash recovery drafts are stored only as an in-vault sealed record (`recovery-draft` inside the BENC-encrypted snapshot), never as plaintext temporary/autosave files.
- No passwords, private keys, or document content in logs or recent-file history.
- Explicit plaintext export with visible user-facing confirmation.
- Auto-lock and lock-now are required product features and are implemented (inactivity timer + lifecycle lock).
- Secure erasure cannot be guaranteed on SSDs, flash, or cloud-synced storage; never claim it.

## Cryptography boundary
- BENC v2.1.11: content encryption/decryption and container handling (`BencAdapter`, verified public memory + streaming file API). FIPS 203 ML-KEM-512/768/1024 is integrated (keygen, hybrid encrypt/decrypt, key files); no FIPS 140/NIST validation claim is made. Vault and per-object content sealing use BENC authenticated containers; File Encryption streams via BENC container v8.
- libsecnet v1.1.8 (ABI 2): transport networking (`SecnetTransport`, TLS 1.3 sessions, framing, discovery, authenticated relay, certificate pinning, sync + async file transfer). Securitor does not implement a duplicate network stack.
- Encryption does not authenticate the sender; KEM is not a digital signature. Peer certificate fingerprints are shown and must be verified by the user (TOFU-style trust state).
- Do not claim Forward Secrecy without a verified session protocol.

## Storage
- Encrypted vault: SQLite in memory (`:memory:`, temp_store/journal MEMORY, no WAL/SHM/journal/temp files) serialized and sealed as a single BENC container, written atomically (temp file + owner-only permissions + rename). Wrong password or tampering fails closed and preserves the file.
- The vault holds settings (non-secret), recent files, communication metadata and message bodies, workspace hierarchy and BENC-sealed workspace file contents, and saved documents.
- Workspace files over 16 MiB are refused (whole vault is one in-memory SQLite snapshot sealed into a single BENC container); never truncated. File Encryption uses BENC v2.1 streaming (container v8, bounded memory, atomic temp+rename).
- Legacy plaintext SQLite snapshots are migrated once into the encrypted vault; legacy `-wal`/`-shm`/`-journal` sidecars are removed.
- Vault snapshot, sealed container, settings and log files are written with owner-only permissions (0600-style); directory permissions are left to the OS/user.
- Legacy plaintext settings TSV is migrated to the encrypted store and renamed `.bak` (removes plaintext secret-free settings file; backup remains until user deletes it).

## Logging
- Application log (`securitor.log`, owner-only) records status/error context only: no passwords, keys, message bodies, document contents or clipboard content.
- Log lines are newline-sanitized and size-bounded.
- `qWarning` diagnostics from the controller include error strings only (no secret material).

## Locking and key storage
- Vault unlock requires a non-empty password; password buffer zeroed on close/lock.
- Optional Linux Secret Service keyring integration for remembering the vault password; in-memory copy zeroed on lock. Manual password remains available. Fallback is honest about unavailability.
- Auto-lock: inactivity timer (configurable minutes, reset on user activity) and immediate lock when the application leaves the active state.
- Platform-specific secure storage: Linux Secret Service runtime-verified; Windows Credential Manager, Apple Keychain and Android Keystore adapters exist in source (compiled in cross-builds where applicable; not runtime-tested on Windows/Android/macOS/iOS). Linux-only runtime verification.

## Clipboard
- Copy/Cut in the editor and `copySecureText` place content on the OS clipboard and track ownership via `ClipboardGuard` (exact-content compare).
- Any external clipboard change notification releases ownership and cancels the auto-clear timer; identical text placed by another actor is treated as external. Securitor never clears clipboard content it cannot prove it owns.
- Timed plaintext clear (`clipboardClearSeconds`, 0 disables); clipboard state is cleared on vault lock.
- Clipboard content encryption workflow is NOT_IMPLEMENTED (only plaintext-with-auto-clear). OS clipboard managers/history may retain copies; clear indication of OS clipboard limitations is shown in settings.
- When no GUI application exists, controller reports clipboard unavailability honestly.

## Communication
- Message bodies are persisted encrypted inside the vault. Outbound messages are sent through libsecnet only when a session is established; otherwise they remain Queued. Transport send failure marks Failed. Inbound frames are associated with the active conversation and persisted.
- Peer identity: certificate fingerprint display, verify workflow, pinned-connection mismatch rejection, authenticated relay (wrong secret rejected). Self-signed test PKI used in loopback tests; production PKI provisioning is pending.
- SMS payload layer (`SmsPayload`) handles fragmentation/CRC/duplicate/missing/corruption detection; encrypted payload production and OS SMS bridge are NOT_IMPLEMENTED.

## Device pairing
- Pairing payload `SECURITOR-PAIR|v1|host|port|token|expiry` contains only endpoint and a short-lived (default 120 s) one-time random 128-bit token; no passwords, private keys or long-term secrets.
- The token is exchanged as a protocol frame over the established TLS session (intercepted before chat handling, never surfaced as chat text); a valid token is consumed on first use, wrong tokens do not consume the offer, expired/replayed/malformed payloads are rejected.
- Identity is bound by the TLS peer certificate fingerprint shown to the user; completed pairings are persisted in the encrypted vault with revoke support. QR image encode/decode uses OpenCV when available; fallback is manual payload entry.
- Physical two-device validation is pending (B-007).

## Current state
Security-relevant features implemented and tested on Linux: encrypted vault, BENC-sealed workspace content, keyring, auto-lock, clipboard ownership + auto-clear, TLS transport with pinning/relay auth, owner-only file permissions, encrypted message/document persistence with failure-injection rollback.
NOT verified or unavailable: real LAN/WAN physical two-device validation, Windows/Android/macOS/iOS native runtime and packaging, workspace streaming beyond 16 MiB (architectural), OS SMS bridge, independent security certification.
