# Changes

## 2026-12-19 — Foundation (unreleased 0.1.0)
- Added governance docs: AGENTS.md, PROJECT_CONSTITUTION.md, ARCHITECTURE.md, SECURITY.md, CONTRIBUTING.md, DEPENDENCIES.md, docs/REPOSITORY_ISOLATION.md, README.md, README.md.fa.
- Added CMake foundation with Qt-free `securitor_core`, optional libsecnet adapter, CTest, Qt Quick app target.
- Added core modules: settings, document search, text document, recent files.
- Added infrastructure: BENC capability adapter (honest blocked status), file store, optional libsecnet status adapter.
- Added Qt Quick/QML application shell: Main.qml, components (AppButton, NavItem, StatusBadge), pages (Workspace, Editor, Files, Communications, Settings, About), resources.qrc.
- Added QtTest core tests (16 cases) and `--smoke` GUI test.
- Recorded Circular records and dependency blockers B-001/B-002.

## 2026-12-19 — Code Review Remediation
- F-001: optional BENC build guards; default build restored.
- F-002: RTF save keeps editor plain text.
- F-003: RTF destination groups skipped.
- F-004: Find Next/Previous advance from current match.
- F-005: findAll zero-length regex termination.
- F-006: SQLite store null-error and SQL-error handling.
- F-007: unconditional `SQLite::SQLite3` linkage via `securitor_core`.
- F-008: modified tab close Save/Discard/Cancel + state reset.
- BENC adapter cleanup (runtime version, no hardcoded version, no unused code/const_cast).
- New `securitor_controller_tests` target; core tests extended (38 cases); docs/CI updated.

## 2026-12-20 — Workspace UI + communication core + SMS payload
- Workspace controller and `WorkspacePage` UI (in-memory operations only, honest notice).
- `CommunicationModel`, `SmsPayload` core modules with unit tests.
- `BencAdapter` integrity probe; `FileEncryption` and FilesPage approval dialog (gated by B-003).

## 2026-12-20 — libsecnet real transport
- `SecnetTransport` worker-thread adapter (TLS 1.3, session, framed messages, file transfer).
- Controller peer/comm commands and CommunicationsPage UI.
- B-002 resolved; CMake OpenSSL linkage; `secnet_transport` test.
