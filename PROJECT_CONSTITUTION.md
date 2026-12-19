# Project Constitution

## Identity
Securitor — Universal Secure Document & Communication Environment.
One shared C++17 core and Qt 6 / Qt Quick / QML presentation codebase targeting Linux, Windows, Android, macOS, iOS.

## Repository isolation
Three independent repositories: `ArdeshirV/securitor`, `ArdeshirV/secnet`, `ArdeshirV/benc`.
Relationships are strictly dependency consumption through public interfaces.
Securitor agents have write authority only in `ArdeshirV/securitor`.
Any missing/defective dependency capability is a blocker, never permission to modify the dependency.
See `docs/REPOSITORY_ISOLATION.md` and `AGENTS.md`.

## Architecture
- Core: UI-independent product logic and persistence interfaces (C++17, no Qt where practical).
- Infrastructure: adapters for BENC, libsecnet, storage, configuration, logging.
- Platform: native adapters (secure storage, clipboard, lifecycle, permissions) where required.
- UI: Qt Quick/QML only; invokes validated application commands and observes state.
QML must not implement crypto, DB transactions, networking protocols, workspace persistence, or authorization.

## Dependencies
- BENC: all content encryption/decryption. Never duplicate crypto in Securitor.
- libsecnet: all networking. Securitor owns application semantics, identity/contacts, content encryption, authorization.
- BENC and libsecnet must not depend on each other or Securitor.

## Security principles
- Security by design: plaintext minimization, no plaintext recovery/autosave, explicit consent for plaintext export/temp files, auto-lock, session locking, safe failure.
- Encryption does not authenticate sender. KEM is not a signature. Never claim Forward Secrecy without verified protocol.
- Never promise secure erasure on SSDs/flash/cloud.
- Platform secure-storage guarantees differ; document limitations.

## Evidence (UREP)
Statuses: IMPLEMENTED / VERIFIED / PARTIAL / NOT_IMPLEMENTED / NOT_TESTED / BLOCKED.
A successful build does not prove a feature works. Record commands, environment, outputs, and limitations in `.circular/TESTS.md` and `JOURNAL.md`.
Maintain `.circular/OBJECTIVE.md`, `STATE.md`, `PLAN.md`, `JOURNAL.md`, `CHANGES.md`, `TESTS.md`, `BLOCKERS.md`, `checkpoints/`.
