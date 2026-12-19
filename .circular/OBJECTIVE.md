# Objective

Build Securitor — Universal Secure Document & Communication Environment — as a cross-platform privacy-focused application with a shared C++17 core (Qt-independent where practical) and Qt 6 Qt Quick/QML UI (Linux, Windows, Android, macOS, iOS).

## Scope
- Encrypted hierarchical workspace with metadata privacy.
- Document editor (TXT, Markdown raw+preview, RTF) with multi-tab, search/replace, recent files.
- Secure file management via BENC (blocked on BENC public API; see BLOCKERS.md).
- Secure communications (contacts, identities, conversations, P2P via libsecnet, SMS workflows).
- Clipboard encryption/decryption.
- Platform adapters and packaging.
- Security hardening, tests, documentation.

## Boundaries
- Only modify `ArdeshirV/securitor`.
- All content crypto through BENC; all networking through libsecnet.
- Evidence-based status via UREP; no fake functionality.

## Acceptance
Initial mission: governance docs, buildable CMake/Qt 6 foundation, working Qt Quick application on Linux, separated core, navigation/structure, automated tests, honest docs, `.circular/` records, focused commits.
