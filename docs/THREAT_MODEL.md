# Threat Model (focused review, updated 2026-12-23)

Scope: Securitor Linux x86_64 and Windows x64 MinGW (local run 2026-12-26) implementations against verified dependencies (BENC v2.1.11, libsecnet v1.1.8, Qt 6.12.1). Not a formal certification.
Platform coverage matrix: `docs/PLATFORM_SUPPORT.md`.

## Assets
- Plaintext documents and workspace files; message bodies; vault password; ML-KEM key files; TLS private keys; pairing tokens; clipboard contents.

## Trust boundaries and controls
| Threat | Control (implemented) | Status |
|---|---|---|
| Disk theft of vault/settings/containers | BENC authenticated containers sealed with vault password; in-memory SQLite only (no WAL/SHM/journal/temp); owner-only file permissions (0600-style); atomic writes | native-runtime-tested (Linux) |
| Wrong password / tampered vault | BENC auth failure -> fail-closed, file preserved; wrong password cannot unlock | tested (`encryptedVaultStorage`) |
| Legacy Kyber container confusion | BENC 2.1.11 rejects legacy Kyber v5/v6 containers (`BENC_E_UNSUPPORTED`); Securitor maps to clear unsupported-format error; no relabeling | tested (`bencMlkemHybridRoundTrip`) |
| Plaintext leakage via logs/recent files | Logger writes sanitized, bounded lines with error context only; recent files store paths only; no secrets in logs | audited by code review; `atomicWriteAndLogPermissions` |
| Clipboard leakage | Ownership tracking via exact-content guard; any external change cancels auto-clear; timed clear; cleared on lock; external content never erased | tested (`clipboardGuardOwnership`, `clipboardOwnershipTracking`) |
| Unattended session | Auto-lock inactivity timer + lifecycle lock; password/keyring buffers zeroed on close | tested (`autoLockTimeoutLocksVault`) |
| Keyring abuse | Explicit user consent to remember password; Linux Secret Service only; honest unavailable elsewhere; manual password fallback | tested (`keyringVaultUnlock` when keyring available) |
| Transport eavesdropping/MITM | libsecnet TLS 1.3; CA verification; certificate pinning rejects mismatch; peer fingerprint shown + verify workflow; no insecure fallback | tested (`secnet_transport` pinned mismatch, live loopback) |
| Relay impersonation | Authenticated relay with shared secret; wrong secret rejected | tested (`relayRejectsWrongSecret`) |
| Pairing brute force / replay | 128-bit random one-time token, 120 s TTL, constant-time compare, consumed on first use, replay rejected after paired, expiry enforced, malformed payloads rejected without state change | tested (`pairingStateMachine`, `pairingControllerWorkflow`) |
| Pairing payload information leakage | Payload carries only host/port/token/expiry; no passwords/private keys; framing intercepted, never shown as chat | tested |
| Workspace partial writes / orphans | Metadata+content single SQLite transaction; persist failure rolls back model + vault image; seal/unseal failure fail-closed; delete failure reported honestly | tested (`workspaceFailureInjectionConsistency`, `workspaceFailureInjectionMorePaths`) |
| Symlink / path overwrite | FileEncryption refuses symlink outputs, requires explicit overwrite approval, refuses input==output; workspace uses opaque IDs | tested (`symlinkOutputRefused`) |
| Wrong secret key / wrong parameter set | ML-KEM key validation before use; decrypt fails with wrong key/password | tested (`bencMlkemHybridRoundTrip`, `mlkemKeyFileHybridWorkflow`) |
| Crash / unsaved draft loss | Encrypted crash recovery: unsaved draft stored only in vault record `recovery-draft` inside BENC-sealed snapshot (no plaintext temp); recover/discard UI | tested (`encryptedCrashRecovery`) |
| Revoked device retaining access | Revocation drops live session matching revoked fingerprint, blocks send/retry until re-verified; server mTLS client cert fingerprint captured as device identity | tested (`revokedDeviceBlocksSending`) |
| Plaintext/secret lifetime | FileEncryption wipes plaintext/ciphertext vectors and raw secret-key text after use (best-effort volatile wipe); async worker password copies wiped; relay secret temporaries wiped; keyring lookup local wiped; password buffers zeroed on vault close | implemented; pages cannot be securely erased on swap/SSD |
| Memory safety | ASan/UBSan CI job green (no external deps); TSan core job green; 100 MiB streaming roundtrip bounded RSS | partial (sanitizer scope only; no formal audit/fuzzing) |
| Network input DoS | Message frames capped at 1 MiB receive buffer; history capped at 200 peer messages; pair payload capped at 1024 bytes; QR image capped at 16 MiB; file encryption/server buffers capped | implemented; no fuzzing |
| Supply chain | BENC v2.1.11 and libsecnet v1.1.8 consumed only from pinned release exports/tags; no local patches; dependency repos untouched | enforced by workflow and isolation policy |

## Residual risks / not verified
- No formal audit/fuzzing; no independent security certification.
- Memory zeroization of plaintext `std::string`/`std::vector` in file encryption is best-effort (pages may persist); secure erasure cannot be guaranteed on SSDs/flash (never claimed).
- File Encryption uses BENC v2.1.11 streaming (container v8, bounded memory, per-chunk MAC, atomic temp+rename); legacy v4-v7 containers decrypt through the whole-buffer memory API (64 MiB legacy cap). Workspace remains 16 MiB because the vault is one sealed SQLite snapshot (`docs/WORKSPACE_POLICY.md`).
- Clipboard content encryption workflow not implemented (only auto-clear); OS clipboard managers may retain copies.
- Secure storage: Linux Secret Service and Windows Credential Manager runtime-verified; Apple Keychain and Android Keystore adapters exist in source (compiled in cross-builds where applicable; not runtime-tested on macOS/iOS/Android).
- Windows x64: POSIX owner-only file permission enforcement is compiled out (`_WIN32`); Windows ACL handling is pending.
- Real two-device LAN/WAN validation pending (B-007); loopback only.
- Auto-lock timer is an in-process QTimer; a blocked UI thread delays lock.
- Local `SECURITOR_CONFIG_DIR` env override selects config/vault directory and log location (test/portable use); a hostile local environment can redirect it.
