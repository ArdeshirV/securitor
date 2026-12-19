# Security Model

## Principles
- All content encryption/decryption must use BENC's verified public API. No duplicate crypto in Securitor.
- No plaintext temporary files without explicit user consent.
- No plaintext autosave or crash recovery.
- No passwords, private keys, or document content in logs or recent-file history.
- Explicit plaintext export with visible user-facing confirmation.
- Auto-lock and lock-now are required product features; not yet implemented (see PLAN).
- Secure erasure cannot be guaranteed on SSDs, flash, or cloud-synced storage; never claim it.

## Cryptography boundary
- BENC: content encryption/decryption and container handling. Currently integration BLOCKED (see BLOCKERS.md).
- libsecnet: transport networking. Must not duplicate content encryption.
- Encryption does not authenticate sender. KEM is not a digital signature.
- Do not claim Forward Secrecy without a verified session protocol.

## Clipboard
- Explicit encrypt/decrypt clipboard workflows; optional timed plaintext clear; clear indication of OS clipboard limitations.

## Locking and key storage
- Platform-specific secure storage adapters: Keystore (Android), Keychain (Apple), Windows credential/DPAPI facilities, Linux Secret Service or justified fallback.
- Guarantees differ by platform; document differences.

## Current state
Security-relevant features are NOT_IMPLEMENTED except settings (no secrets) and honest unavailability reporting.
