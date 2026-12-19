# Plan

Statuses: NOT_STARTED / READY / IN_PROGRESS / BLOCKED / COMPLETED / CANCELLED / DEFERRED.

## Milestone 0 — Discovery and Project Assessment
- [COMPLETED] T-001 Inspect repository, git state, environment, dependencies; record evidence.
 + [COMPLETED] T-002 Establish `.circular/` records and permanent governance docs.

## Milestone 1 — Architecture and Build Foundation
- [COMPLETED] T-003 CMake + Qt 6 foundation, structured sources, CTest, smoke mode (build PASS, tests 2/2 PASS).
- [COMPLETED] T-004 Core/UI separation module (`securitor_core`, Qt-free; core_unit PASS).
- [COMPLETED] T-005 CI foundation (workflow config + CMakePresets; local configure/build/test PASS, GitHub Actions NOT_TESTED).
- [COMPLETED] T-005a Fix optional libsecnet build: link dependency propagated via `securitor_core` PUBLIC; opt-in build verified 2/2 PASS in temp dir. Removed QML palette buttonText binding-loop warning.

## Milestone 2 — Initial Qt Prototype
- [PARTIAL] T-006 Qt Quick/QML app shell: navigation, workspace view, editor view, file interface, settings, about, desktop/mobile adaptive layout (offscreen smoke PASS; interactive behavior NOT_TESTED).
- [COMPLETED] T-007 Settings persistence through core (validated, atomic, no secrets; core_unit PASS).
- [COMPLETED] T-008 Document editor core: state tracking, search/replace (case, whole-word, regex, next/prev), line endings, counts (core_unit PASS).

## Milestone 3 — Application Core
- [PARTIAL] T-009 Persistence/database foundation: SQLite abstraction (`Database`, `Statement`) with RAII, WAL mode, transactions; `SettingsStoreSqlite` and `RecentFilesStoreSqlite` implemented and unit-tested (31 core tests PASS); integration into AppController pending.
- [COMPLETED] T-009a Multi-document tab session in core (`DocumentSession`) + QML tabs (core_unit + gui_smoke PASS).
- [COMPLETED] T-009b Markdown renderer (`MarkdownRenderer`) with HTML escaping and safe link filtering; preview toggle in editor (unit tests + gui_smoke PASS).
- [PARTIAL] T-010 Workspace domain model (`WorkspaceModel`: opaque IDs, folder hierarchy up to depth 64, create/rename/move/copy/remove, duplicate/name/cycle/depth validation, list/sort/search/total size) — unit tests PASS. Encrypted metadata persistence/UI integration depends on BENC (B-001).
- [COMPLETED] T-011 Recent files list (no secrets/plaintext; serialization/pin/search/remove PASS).
- [COMPLETED] T-012 Logging/error foundation (`core::Logger`, line-sanitized, level-filtered, init in app; logger unit test PASS). Error handling via DocumentState + status messages.
- [DUPLICATE-REMOVED] T-018 (Milestone 2 entry merged into Milestone 6 T-018 to avoid duplicate task id).

## Milestone 4 — BENC Integration
- [BLOCKED] T-013 BENC adapter + verified memory API integration (BLOCKED: B-001).
- [BLOCKED] T-014 File operations via BENC file API (BLOCKED: B-001, `benc_fs.h` absent).
- [BLOCKED] T-015 Explicit approval workflows for encrypt/decrypt (depends T-013/T-014).

## Milestone 5 — Encrypted Workspace
- [BLOCKED] T-016 Workspace create/lock/folders/import/export/backup (depends T-010, T-013).
- [BLOCKED] T-017 Workspace metadata privacy (opaque physical names/encrypted index) (depends T-013).

## Milestone 6 — Document Editor
- [PARTIAL] T-018 Document editor: TXT/Markdown/RTF open/save, multi-tab, Markdown preview (escaped raw HTML, http/https links only), line-ending preservation, line-number gutter, tab size, wrap, font size/theme, cursor line/column done; RTF-specific handling pending.
- [PARTIAL] T-019 Search/replace UI with flags done; go-to-line, line-number gutter, cursor line/column done; current match highlighting (selection-based) implemented; find-wrap UX and multi-match highlighting pending.
- [NOT_STARTED] T-020 Encrypted save/recovery policy (depends T-013).

## Milestone 7 — libsecnet Integration
- [PARTIAL] T-021 libsecnet adapter for verified available capabilities: `SecnetAdapter::status()` reports link state/version; optional build against committed libsecnet HEAD verified (temp out-of-tree build + tests PASS). Runtime networking use of TCP API not yet implemented.
- [BLOCKED] T-022 TLS/session/transport integration (BLOCKED: B-002).

## Milestone 8-9 — Communication Core, P2P and File Transfer
- [BLOCKED] T-023 Contacts/identities/conversations/messages/offline queue (networking parts depend B-002).
- [BLOCKED] T-024 P2P discovery/pairing/auth/messaging/file transfer/resume/relay (BLOCKED: B-002).
- [BLOCKED] T-025 SMS encrypted payload fragmentation/reassembly (payload crypto depends B-001).

## Milestone 10 — Mobile Integration
- [NOT_STARTED] T-026 Android adapter: Keystore, file access, clipboard, notifications, lifecycle, permissions.
- [NOT_STARTED] T-027 iOS adapter: Keychain, document picker, share sheets, clipboard, notifications.

## Milestone 11 — Security and Reliability
- [NOT_STARTED] T-028 Threat review, memory safety, data retention, logging review, concurrency, security tests.
- [NOT_STARTED] T-029 Locking/auto-lock/session security, clipboard handling.

## Milestone 12 — Cross-Platform Release Preparation
- [NOT_STARTED] T-030 Linux/Windows/Android/macOS/iOS packaging, CI, release docs, license review.
