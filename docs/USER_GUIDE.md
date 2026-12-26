# Securitor User Guide (v1.0.0, Linux x86_64 verified)

## Vault
- On first start choose a vault password (unlock dialog). Optionally remember it in the system keyring (Linux Secret Service; Windows Credential Manager runtime-tested on Windows x64; Apple Keychain adapter exists in source, not runtime-tested).
- The vault is an in-memory SQLite database sealed by BENC (memory containers v7; File Encryption uses v8 streaming) and written atomically with owner-only permissions. Wrong password or tampering fails closed.
- Lock manually ("Lock Vault"), on application deactivation, or automatically after inactivity (Settings → auto-lock minutes). Locking clears the clipboard when Securitor owns it.

## Editor
- New / Open / Save / Save As; tabs; plain text, Markdown (preview toggle), RTF import/export.
- Find/replace, go-to-line, line numbers, encoding selection (UTF-8, UTF-16LE/BE, Latin-1), line endings, Markdown preview.
- Save to Vault stores the document inside the encrypted vault; Save Workspace File stores/updates a sealed file in the current workspace folder.
- Ctrl+C / Ctrl+X on a selection uses secure copy: content is tracked and auto-cleared after the configured delay; any external clipboard change cancels the timer and ownership.
- Encrypted crash recovery: unsaved drafts are periodically sealed into the vault (`recovery-draft`). After reopening the vault a banner offers Recover or Discard. Saving clears the draft. No plaintext temporary files are created.

## Workspace
- Encrypted workspace tree with nested folders, create/rename/move/copy/delete/search/sort, breadcrumb and total size.
- Workspace file contents are BENC-sealed inside the vault; metadata+content updates are single SQLite transactions with rollback on failure.
- Workspace files are limited to 16 MiB (see `docs/WORKSPACE_POLICY.md`: the whole vault is one sealed SQLite snapshot; per-object streaming workspace is a planned redesign).

## File encryption (Files page)
- Password mode: encrypt/decrypt files to `.bcb` (binary) or `.bct` (text) through BENC. Encrypt/decrypt requires explicit confirmation showing operation, input, output, overwrite approval and plaintext warning.
- Post-quantum hybrid mode (password + FIPS 203 ML-KEM): generate an ML-KEM-512/768/1024 key pair (base64 key files, owner-only permissions, never overwrites), then Encrypt (PQ) with the public key or Decrypt (PQ) with the secret key.
- Large files are processed with BENC v2.1.11 streaming (container v8, bounded memory, atomic output); legacy v5/v6/v7 containers are decrypted via the memory API (64 MiB legacy cap); no partial output on failure; output overwrite requires approval; symlink outputs are refused; legacy Kyber v5/v6 containers are rejected as unsupported (re-encrypt with BENC 2.1.11).

## Communication and pairing
- Create a local identity and contacts; conversations store message history encrypted in the vault.
- Connection: listener (certificate/key, optional mTLS requiring a client certificate and CA) or client connect (CA file, server name; optional pinned fingerprint; optional mTLS client certificate/key). Verify the peer SHA-256 fingerprint out-of-band before trusting.
- QR pairing: host creates an offer (`SECURITOR-PAIR|v1|host|port|token|expiry`, 120 s TTL, 128-bit one-time token), saves it as a QR PNG (OpenCV) or shares the text payload; guest imports the QR or pastes the payload, connects, and sends the pairing hello; host accepts once and both sides show Paired. Paired devices persist in the vault and can be revoked; revoking the connected peer drops the session and blocks sending until the fingerprint is re-verified.
- Messaging: send when connected (`SECURITOR-MSG|v1|<id>|<body>`); state progresses Queued → Sending → Sent → Delivered only after the peer ACK (`SECURITOR-ACK|v1|<id>`); failures can be retried; duplicate envelopes are ignored; messages interrupted during crash/session loss return to Queued on unlock.
- File transfer: Send File / Recv File use libsecnet v1.1.8 async transfer with progress, Pause, Resume, Cancel; completion is reported only after libsecnet COMPLETED (SHA-256 verified), cancelled transfers keep `.part` for a later resumed transfer. 100 MiB loopback verified.
- Discovery: LAN discovery uses libsecnet SNPD (IPv4 broadcast + IPv6 loopback/link-local multicast) and is not authentication — always verify fingerprints/pair.

## SMS payload (payload layer only)
- SMS Payload group encrypts text via BENC into a `.bct`-style text container and splits it into `SC1|` fragments of ≤160 characters.
- Reassemble & Decrypt accepts fragments and reports missing/duplicate/corrupted/incomplete sets; wrong password fails.
- OS SMS sending is NOT implemented; copy fragments manually to an SMS app after confirming with the recipient.

## Packaging
- `cpack` produces TGZ/DEB; default package needs a Qt 6.12 runtime. Use `-DSECURITOR_BUNDLE_QT=ON` for a self-contained package (Qt libs/QML/plugins bundled, `$ORIGIN/../lib` RUNPATH).

## Platform support
Linux x86_64 is the only runtime-verified platform. See `docs/PLATFORM_SUPPORT.md`, `docs/TWO_DEVICE_VALIDATION.md`, `docs/THREAT_MODEL.md`.
