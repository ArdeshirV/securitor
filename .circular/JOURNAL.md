# Journal

## 2026-12-19 — Discovery and Foundation
- Inspected repository: only `.gitignore` and `LICENSE` at commit `fe0731c` (branch main, clean, sha256 object format, remote origin).
- Inspected environment: Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64` (QtQuick, Controls, Dialogs, QtTest, Sql available); g++ 15.2.0, cmake 4.2.3.
- Inspected dependencies without modifying them:
  - BENC 1.9.5: public header exists but untracked/ignored; built library exports no declared public API symbols → blocker B-001. Generated build artifacts created during inspection were removed from BENC checkout; no source/tracked files changed.
  - libsecnet 0.1.0 committed HEAD builds and tests 2/2 PASS (temp export). Working tree WIP fails to build; untouched.
- Established governance docs: AGENTS.md, PROJECT_CONSTITUTION.md, ARCHITECTURE.md, SECURITY.md, CONTRIBUTING.md, DEPENDENCIES.md, docs/REPOSITORY_ISOLATION.md, README.md, README.md.fa.
- Established Circular records and began Milestone 1/2 foundation.

## 2026-12-19 — Multi-document tabs increment
- Added Qt-free `DocumentSession` (open/new/close/select tabs, active document state transitions) and `documentSessionTabs` unit test.
- Updated `AppController` to manage document tabs via `DocumentSession`, exposing `tabs`, `activeTab`, `selectTab`, `closeTab`.
- Added horizontal tab strip with close buttons to `EditorPage.qml`.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Logging and CI foundation
- Added Qt-free `core::Logger` (level filter, newline sanitization, bounded message size) wired into app startup/shutdown/exit; added `loggerWritesSanitizedLines` unit test.
- Added `CMakePresets.json` and `.github/workflows/ci.yml` (CI execution NOT_TESTED locally).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Markdown preview
- Added Qt-free `MarkdownRenderer`: escapes all raw HTML, supports headings, bold, italic, inline code, fenced code, ordered/unordered lists, hr, paragraphs, and links restricted to http/https.
- Exposed `markdownHtml` in AppController; added preview toggle in EditorPage QML.
- Added `markdownRendering` unit test (including script-injection and javascript: link negative tests).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Line-ending preservation
- Fixed editor save normalizing CRLF/CR files to LF: `TextDocument` now normalizes to LF in memory and converts back to detected line ending via `contentForDisk()`; save writes disk encoding without altering in-memory line ending; Save As preserves ending.
- Added `lineEndingPreservedOnEdit` unit test.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Go-to-line and line gutter
- Added `TextDocument::lineStartOffset` (1-based line to byte offset) and `lineStartOffsets` unit test.
- Added `goToLine` controller command emitting `cursorMoveRequested`; QML locates cursor; added "Go to line" spinbox.
- Added line-number gutter beside editor (scroll-synced, monospace, no content access).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Optional libsecnet build verification
- Verified out-of-tree opt-in build with `-DSECNET_ROOT=/tmp/secnet-head -DSECNET_LIBRARY=/tmp/secnet-head-build/libsecnet.a` (committed HEAD export): found `securitor_core_tests` failed to link `secnet_version`.
- Fixed CMake to link `${SECNET_LIBRARY}` PUBLIC on `securitor_core`; removed duplicate app-level link. Opt-in build + CTest 2/2 PASS; `nm` confirms `secnet_version` linked; smoke output clean.
- Fixed QML palette `buttonText` self-binding warning in Main.qml.

## 2026-12-19 — Workspace domain model
- Added Qt-free `WorkspaceModel`: opaque 128-bit random node IDs (never user-visible names in IDs), root folder, createFolder/createFile, rename, move (cycle/self/descendant/depth/duplicate guards), recursive copy/remove, list with Name/Modified/Size/Type sort, search, totalSize, depth, name validation.
- Added 3 unit test cases covering hierarchy, validation/moves, copy/remove/search.
- Note: persistence/metadata encryption and UI integration await BENC (B-001).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Cursor position tracking
- Added `TextDocument::offsetToLineColumn` and unit test; exposed `cursorLine`/`cursorColumn` controller properties updated from editor cursor; displayed in editor info line.
- Deduplicated T-018 plan entry (merged into Milestone 6).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Search Match Highlighting
- Added `searchMatchStart` and `searchMatchLength` properties to `AppController`, updated by `findNext`/`findPrevious`/`replaceAll`/document changes.
- Added `Connections` in `EditorPage.qml` listening to `app.searchMatchStartChanged`, calling `editor.select()` to highlight the current match.
- Cleared highlight on document change, tab switch, new document, replace all.
- Note: Selection-based highlighting replaces user selection during find; multi-match highlighting and find-wrap UX remain pending.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — SQLite Database Foundation
- Added Qt-free `Database`/`Statement` RAII wrapper with WAL mode, transactions, prepared statements, type-safe bind/step/get.
- Added `SettingsStoreSqlite` and `RecentFilesStoreSqlite` with schema initialization, atomic transactions, and CRUD.
- Added unit tests: `databaseBasic`, `settingsStoreSqlite`, `recentFilesStoreSqlite` (5 new cases, total 34).
- Note: AppController still uses file-based stores; SQLite stores ready for integration when desired.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — SQLite Database Foundation Complete
- Fixed `Database::Statement::step()` to correctly handle SQLITE_DONE vs SQLITE_ROW
- Added `lastStepSuccess()` method to distinguish successful DONE from errors
- Fixed `SettingsStoreSqlite::save()` and `RecentFilesStoreSqlite::save()` to use `lastStepSuccess()` for INSERT/UPDATE operations
- All 31 core unit tests PASS (database, settings, recent files, workspace, RTF, search, cursor, logger, markdown, document session)
- `gui_smoke` offscreen test PASS
- Fixed `Database::Statement::step()` to return true for both SQLITE_ROW and SQLITE_DONE success cases, with `lastStepSuccess()` to distinguish
