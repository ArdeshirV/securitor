# Priorities

P0 — Critical (security/data integrity)
- B-003: BENC ChaCha20 partial-block keystream defect (upstream). Encryption fail-closed (probe). Blocks encrypted persistence/workflows.

P1 — High (core workflows)
- B-002 RESOLVED (libsecnet integrated, loopback verified).
- Encrypted workspace persistence (blocked by B-003).
- Clipboard encrypt/decrypt (blocked by B-003).
- SMS encrypted payload (blocked by B-003).

P2 — Medium
- Discovery/relay UI wiring (libsecnet APIs exist).
- Real LAN/WAN verification.
- Platform adapters (Android/iOS/Windows/macOS).
- Editor completion: encoding selection, RTF formatting limits.

P3 — Low
- Packaging, CI cross-platform, polish.
