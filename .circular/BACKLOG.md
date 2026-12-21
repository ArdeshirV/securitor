# Backlog (derived from PLAN.md)

Open:
- [BLOCKED B-006] Large-file streaming: BENC 2.0.0 public API has no file/stream API (whole-buffer memory API, progress callback not invoked). Workspace import capped 16 MiB; File Encryption capped 64 MiB; libsecnet file transfer streams (100 MiB loopback verified).
- [BLOCKED B-007] Real two-device LAN validation (no second physical device/network); procedure in `docs/TWO_DEVICE_VALIDATION.md`.
- [PARTIAL] T-028: threat model doc added (`docs/THREAT_MODEL.md`), owner-only permissions, ASan/UBSan Config C pass; fuzzing/formal audit pending.
- [NOT_STARTED] T-026/T-027 platform adapters (Android/iOS/Windows/macOS) — keyring Linux-guarded, unavailability honest (`docs/PLATFORM_SUPPORT.md`).
- [PARTIAL] T-030 packaging: Linux CPack TGZ/DEB verified; other platforms not done.
- [NOT_STARTED] SMS encrypted `.bct` payload production + OS SMS bridge.
- [PARTIAL] T-020 automatic encrypted crash recovery not implemented (explicit vault save only).
- [NOT_STARTED] Remote GitHub Actions run (workflow config updated; not executed).
Completed: see PLAN.md (BENC 2.0.0 + ML-KEM + key workflow, encrypted vault/workspace/documents/messages, messaging transport/retry, clipboard ownership, auto-lock, keyring, QR pairing, live loopback, large-file evidence, CI, sanitizers).
