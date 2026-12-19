# Changes

## 2026-12-19 — Foundation (unreleased 0.1.0)
- Added governance docs: AGENTS.md, PROJECT_CONSTITUTION.md, ARCHITECTURE.md, SECURITY.md, CONTRIBUTING.md, DEPENDENCIES.md, docs/REPOSITORY_ISOLATION.md, README.md, README.md.fa.
- Added CMake foundation with Qt-free `securitor_core`, optional libsecnet adapter, CTest, Qt Quick app target.
- Added core modules: settings, document search, text document, recent files.
- Added infrastructure: BENC capability adapter (honest blocked status), file store, optional libsecnet status adapter.
- Added Qt Quick/QML application shell: Main.qml, components (AppButton, NavItem, StatusBadge), pages (Workspace, Editor, Files, Communications, Settings, About), resources.qrc.
- Added QtTest core tests (16 cases) and `--smoke` GUI test.
- Recorded Circular records and dependency blockers B-001/B-002.
