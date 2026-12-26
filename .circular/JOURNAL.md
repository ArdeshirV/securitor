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
- Fixed optional libsecnet linking: link dependency propagated via `securitor_core` PUBLIC; opt-in build verified 2/2 PASS in temp dir. Removed QML palette `buttonText` binding-loop warning.

## 2026-12-19 — Safe Markdown preview renderer and editor preview toggle
- Added Qt-free `MarkdownRenderer`: escapes all raw HTML, supports headings, bold, italic, inline code, fenced code, ordered/unordered lists, hr, paragraphs, and links restricted to http/https.
- Exposed `markdownHtml` in AppController; added preview toggle in EditorPage QML.
- Added `markdownRendering` unit test (including script-injection and javascript: link negative tests).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Go-to-line and line gutter
- Added `TextDocument::lineStartOffset` (1-based line to byte offset) and `lineStartOffsets` unit test.
- Added `goToLine` controller command emitting `cursorMoveRequested`; QML locates cursor; added "Go to line" spinbox.
- Added line-number gutter beside editor (scroll-synced, monospace, no content access).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Cursor position tracking
- Added `TextDocument::offsetToLineColumn` and unit test; exposed `cursorLine`/`cursorColumn` controller properties updated from editor cursor; displayed in editor info line.
- Deduplicated T-018 plan entry (merged into Milestone 6).
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — RTF Import/Export Support
- Added Qt-free `RtfConverter`: `toPlainText` extracts text from RTF (handles \par, \line, \tab, \uN Unicode, \ucN fallback, \'hh hex, basic control words); `toRtf` emits minimal valid RTF with font table, color table, and escaped text.
- Integrated into `AppController::openDocument` and `saveDocumentAs`: .rtf files auto-convert to/from plain text for editing.
- Added unit tests: round-trip, basic parse, malformed input handling.
- Limitations documented: no tables, images, complex nested styles, font/color preservation, list numbering, track changes. Supports core text + paragraphs + tabs + Unicode.
- Verification: build PASS; CTest 2/2 PASS (core_unit 29 cases, gui_smoke offscreen).

## 2026-12-19 — Search Match Highlighting
- Added `searchMatchStart` and `searchMatchLength` properties to `AppController`, updated by `findNext`/`findPrevious`/`replaceAll`/document changes.
- Added `Connections` in `EditorPage.qml` listening to `app.searchMatchStartChanged`, calling `editor.select()` to highlight the current match.
- Cleared highlight on document change, tab switch, new document, replace all.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — SQLite Database Foundation
- Added Qt-free `Database`/`Statement` RAII wrapper with WAL mode, transactions, prepared statements, type-safe bind/step/get.
- Added `SettingsStoreSqlite` and `RecentFilesStoreSqlite` with schema initialization, atomic transactions, and CRUD.
- Added unit tests: `databaseBasic`, `settingsStoreSqlite`, `recentFilesStoreSqlite` (5 new cases, total 34).
- Fixed `Database::Statement::step()` to correctly handle SQLITE_DONE vs SQLITE_ROW; added `lastStepSuccess()`.
- Fixed `SettingsStoreSqlite::save()` and `RecentFilesStoreSqlite::save()` to use `lastStepSuccess()` for INSERT/UPDATE operations.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — Search/Replace Completion (T-019)
- Fixed `DocumentSearch::find()` `start` parameter when `wrap=false` (was ignoring `start`, causing infinite loop in `findAll`).
- Added `DocumentSearch::findAll()` core function returning all matches as `vector<SearchRange>`.
- Added `AppController::findAllMatches()` Q_INVOKABLE exposing all matches to QML.
- Added `searchWrap` property to `AppController` with QML CheckBox binding; `findNext`/`findPrevious` use `searchWrap_`.
- Added Wrap checkbox to EditorPage QML search grid.
- Added `findAllMatches` and `rtfUnicodeRoundTrip` unit tests.
- Fixed `RtfConverter::toRtf()` UTF-8 handling: properly decodes multi-byte codepoints instead of truncating bytes.
- Verification: build PASS; CTest 2/2 PASS (33 cases incl. findAllMatches, rtfUnicodeRoundTrip).

## 2026-12-19 — SQLite Integration into AppController
- Added migration functions `migrateSettingsIfNeeded` and `migrateRecentFilesIfNeeded` to migrate old TSV/conf files to SQLite.
- `AppController` now fully uses `SettingsStoreSqlite` and `RecentFilesStoreSqlite` with TSV→SQLite migration.
- `recentStorePath()` and `settingsStorePath()` helper functions for migration source paths.
- Old files renamed to `.bak` after successful migration.
- Verification: build PASS; CTest 2/2 PASS.

## 2026-12-19 — BENC Integration (B-001 RESOLVED)
- BENC v1.10.0 public API verified available: all encrypt/decrypt symbols exported from tracked headers.
- Implemented `BencAdapter` with real BENC calls: `encryptMemory`, `decryptMemory`, `encryptString`, `decryptString`, `containerInfo`.
- Added `BencEncryptResult`, `BencDecryptResult`, `ContainerInfo` result types.
- Added CMake `BENC_ROOT` option to link against prebuilt libbenc.
- Added `bencEncryptDecryptRoundTrip` unit test: memory encrypt/decrypt, wrong-password rejection, container info.
- Updated `adaptersReportHonestly` test to expect BENC available.
- Build PASS; CTest 2/2 PASS (34 core unit tests, gui_smoke offscreen).
## 2026-12-19 — Code Review Remediation (F-001..F-008)
- F-001: `benc_adapter.cpp` guarded with `SECURITOR_HAVE_BENC`; no-BENC build restored (previously failed: missing `benc/benc.h`). No-BENC adapter reports `Unavailable` and returns explicit errors; no substitute crypto.
- F-002: `AppController::saveDocumentAs` keeps in-memory document text plain; RTF generated only for the output file; dirty/saved state and line-ending preserved; failed save keeps modified state.
- F-003: `RtfConverter::toPlainText` now tracks brace-group stack and skips destination groups (`fonttbl`, `colortbl`, `stylesheet`, `info`, `*` destinations, etc.), preserves nested groups, escaped braces/backslashes, and `\ucN` fallback skipping. Removed unused `skipWs`.
- F-004: `findNext` advances from `searchMatchStart_ + searchMatchLength_`; `findPrevious` starts from `searchMatchStart_`; wrap respected.
- F-005: `findAll` advances by one UTF-8 character on zero-length matches; terminates for `a*`, `.*`, empty input, Unicode.
- F-006: SQLite stores accept `error == nullptr`; `Statement::hasError()` distinguishes SQLITE_DONE from SQL errors; `SettingsStoreSqlite::load` no longer swallows SQL errors; strict integer parsing for corrupt stored values; bind failures handled explicitly.
- F-007: `find_package(SQLite3 REQUIRED)`; `SQLite::SQLite3` linked PUBLIC unconditionally to `securitor_core`; redundant executable linkage removed.
- F-008: `isTabModified` + `closeTabWithDecision(index, 0=save|1=discard|2=cancel)`; `closeTab` refuses modified docs; QML dialog for unsaved changes; `resetTransientState()` clears cursor/search and emits signals.
- BENC adapter cleanup: runtime version from `benc_version()`; removed hardcoded version claim, unused `benc_decrypt_opts`, `const_cast` `makeBuf`, unused includes.
- Low-priority cleanup: duplicate includes, unused `SettingsStore` using, stale `persistSettings` declaration, unused `QUrl`/`<iostream>`/`<optional>`, `database.hpp` indentation.
- Tests: added `findAllZeroLengthRegex`, `rtfDestinationGroups`, `sqliteNullErrorPointers`, `sqliteSqlErrorPropagates` (core); new `controller_unit` target with `rtfSaveKeepsEditorText`, `findNextAdvances`, `findPreviousMovesBack`, `closeModifiedTabRequiresDecision`, `closeClearsSearchAndCursor`.
- Verification: BENC build CTest 3/3 PASS (core 38, controller 7, gui_smoke); no-BENC build CTest 3/3 PASS (core 37 + 1 skip, controller 7, gui_smoke); `git diff --check` clean; no compiler warnings.

## 2026-12-19 — libsecnet re-inspection
- Read-only `git archive HEAD` of libsecnet `6541402` into `/tmp/secnet-head2`: public header now declares TLS, peer, session, transfer, file-transfer and discovery APIs.
- Build fails in dependency (`-Werror=stringop-truncation` in `src/core/peer.c:170,174`); 9 tests Not Run. No dependency files modified. Updated `.circular/BLOCKERS.md` B-002.

## 2026-12-19 — BENC file encryption integration + upstream defect discovery (B-003)
- Implemented `FileEncryption` (`encryptFile`, `decryptFile`) with 64 MiB in-memory cap, explicit overwrite approval, refusal when output==input, atomic ciphertext write, direct plaintext write (no plaintext temp file), password non-empty check.
- Added controller commands `encryptFileTo`, `decryptFileTo`, `fileCryptoPreflight`; FilesPage QML form + explicit approval dialog.
- Found upstream BENC v1.10.0 defect via round-trip testing: `benc_chacha20_xor` tail loop reads uninitialized `ks` because `benc_chacha20_init` sets `pos=64` without generating a block. Non-64-multiple payloads are corrupted; `benc_encrypt_string` fails to decrypt; `benc_selftest` returns `BENC_E_UNSUPPORTED`.
- Root cause confirmed in `/tmp` temp copy: generating block before tail loop fixes 20/20 round-trips (dependency repo untouched).
- Added deterministic integrity probe to `BencAdapter::capabilities()` (zero-plaintext ciphertext zero-byte count); reports `Unavailable` with reason so no corrupt encryption is offered. BENC round-trip and file encryption test skip when probe fails.
- B-003 recorded in `.circular/BLOCKERS.md`.
- Verification: build PASS; CTest 3/3 PASS (`core_unit` 37 + 1 skip, `controller_unit` 8 incl. skip, `gui_smoke`).

## 2026-12-20 — Communication core models + SMS payload layer; libsecnet re-audit
- Added Qt-free `CommunicationModel`: identities (verify via fingerprint), contacts (trusted, linked identity), conversations (one per contact), messages (queued/delivered/failed/read, timestamps, attachments), offline outgoing queue, acknowledge/cancel with state validation. Tests: `communicationModelBasics`.
- Added Qt-free `SmsPayload`: `SC1|<id>|<index>|<total>|<crc32>|<data>` fragments bounded by requested size; reassembly handles out-of-order, detects missing/duplicate/corrupt/malformed/cross-message fragments. Tests: `smsPayloadFragmentation`.
- Updated CommunicationsPage text to reflect data-model availability and un-wired transport/persistence.
- libsecnet re-audit (HEAD `e6f86e4`, read-only temp export): 48 public APIs incl. TLS/mTLS, session, discovery, relay, transfer, file. Default build fails `-Werror=stringop-truncation` (`src/core/peer.c:197,201`); with `-Werror` stripped 7/12 tests pass, TCP/TLS/transfer tests hang >15s. B-002 updated.
- Verification: build PASS (BENC_ROOT); core_unit 39 passed + 1 skipped; controller_unit 8; gui_smoke PASS.

## 2026-12-20 — Workspace controller + UI (in-memory)
- Wired `WorkspaceModel` into `AppController`: `workspaceItems`, `workspaceBreadcrumb`, `workspaceOpenFolder`, `workspaceUp`, `workspaceCreateFolder`, `workspaceCreateFile`, `workspaceRename`, `workspaceDelete`, `workspaceSetSort`, `workspaceSearchQuery`, `workspaceError`, `workspaceTotalSize`, `workspaceEncrypted`; navigation restricted to folders; open folder cannot be deleted; validation errors surfaced without crash.
- `WorkspacePage.qml`: breadcrumb navigation, new folder/file, search, sort combo, item list with Open/Delete, error label, explicit notice that workspace is in-memory only (no persistence/encryption yet).
- Test: `workspaceControllerFlow` (create/navigate/duplicate reject/active-folder delete refusal/up/delete/rename validation/search).
- Verification: BENC and no-BENC builds PASS; `core_unit` 39+1 skip, `controller_unit` 8+1 skip, `gui_smoke` PASS; `git diff --check` clean.
- Dependency re-check: BENC HEAD unchanged (`a5af239`, B-003 stands); libsecnet HEAD `c396160` still fails `-Werror=stringop-truncation` in `src/core/peer.c:197,201`.

## 2026-12-20 — Full verification + push
- Clean out-of-tree builds for no-BENC and BENC-linked configs: PASS, no warnings.
- CTest 3/3 in both: core 39+1 skip, controller 8+1 skip, gui_smoke PASS.
- Fixed misleading controller skip message; committed and pushed; remote verified at origin/main.

## 2026-12-20 — libsecnet verification and real transport integration (B-002 RESOLVED)
- Verified libsecnet HEAD `f284a9f` read-only export: build PASS, CTest 12/12 PASS (TLS, peer/session, discovery, relay, transfer, file, mTLS, session close).
- Implemented `SecnetTransport` (Qt-free): worker thread owns `secnet_context_t`; commands for listen/connect/sendMessage/receiveMessage/sendFile/receiveFile/disconnect/shutdown; TLS 1.3 config (CA/cert/key/SNI/pin), session establish polling, fingerprint capture, event queue for UI thread, clean shutdown; guarded for no-secnet builds.
- CMake: `SECNET_ROOT`/`SECNET_LIBRARY` path now also links OpenSSL (required by secnet TLS); added `securitor_secnet_tests` CTest when secnet is linked.
- Test `secnet_transport`: loopback TLS 1.3 connect/listen, client fingerprint capture, message exchange, file transfer byte-for-byte, disconnect/stop — PASS.
- Controller: peer connect/listen/send/receive/disconnect/stop/file commands + QTimer event pump; communication model commands (identities/contacts/conversation/messages).
- CommunicationsPage QML: peer connection form (host/port/CA/cert/key), status/fingerprint/error, message send/receive, file send/receive, event log, identity/contact/message list.
- `SecnetAdapter` updated: TLS + file transfer available; discovery not wired.
- Verification: no-BENC build 0 warnings, CTest 3/3; BENC build 3/3; secnet build 4/4 incl. `secnet_transport`.

## 2026-12-20 — Transport review fixes + editor shortcuts
- Fixed data race on `SecnetTransport::peerFingerprint` (mutex-protected read/write); capped peer event log at 200 entries.
- EditorPage: Ctrl+S save, Ctrl+F focus find, Undo/Redo buttons (uses TextArea built-in undo stack).
- Verified all three configs build with 0 warnings; CTest 3/3 / 3/3 / 4/4 PASS.

## 2026-12-20 — Records, binary guard, docs
- Added binary-file guard in `openDocument` (rejects NUL/control-heavy content even with .txt extension) + controller test (`binaryFileRejectedByEditor`).
- Added derived Circular records: README, ROADMAP, BACKLOG, ISSUES, PRIORITIES, IMPLEMENTATION_LOG, VERIFICATION, RELEASE_READINESS (linking authoritative STATE/PLAN/JOURNAL/TESTS/BLOCKERS).
- README updated: libsecnet optional build with OpenSSL, current limitations.
- All three configs build with 0 warnings; tests 3/3, 3/3, 4/4 PASS.

## 2026-12-20 — libsecnet v0.1.1 verified
- HEAD `31dc9b7` (v0.1.1): clean build, CTest 13/13 PASS. Securitor rebuilt against it: 0 warnings, CTest 4/4 PASS (secnet_transport loopback TLS 1.3 message+file).

## 2026-12-20 — LAN discovery wired (libsecnet SNPD)
- `SecnetTransport`: `startDiscovery/stopDiscovery/discoveredPeers` + `PeerDiscovered` events; discovery polled on worker thread; `secnet_discovery_announce` periodic via poll.
- Controller: `peerStartDiscovery`, `peerStopDiscovery`, `discoveredPeers`, `discoveryStatus`.
- CommunicationsPage: discovery form (ports/peer id), status, discovered peer list with "Use" fills host/port.
- `SecnetAdapter`: discoveryAvailable now true when linked; detail updated.
- Test `lanDiscoveryLoopback` (two transports on loopback UDP broadcast discover each other) — PASS.
- Verified: no-deps 3/3, BENC 3/3, secnet 4/4 (5 cases incl. discovery), 0 warnings.

## 2026-12-20 — Security hardening: symlink refusal, document size cap
- `FileEncryption::checkOutput`: refuses output paths that are symbolic links (prevents writing through link to unrelated target); path validation now runs before backend availability check so security checks behave consistently on fail-closed builds. Test `symlinkOutputRefused`.
- `AppController::openDocument`: refuses documents larger than 16 MiB (in-memory editing bound) with honest status message.
- libsecnet HEAD re-verified (`9bffeb3`): build PASS, 15/15 tests. Securitor Config C rebuild: 0 warnings, 4/4 tests.
- Verified: no-BENC 3/3, BENC 3/3, secnet 4/4; 0 warnings.

## 2026-12-20 — Relay wired (opaque forwarding, TLS end-to-end)
- `SecnetTransport`: `startRelay/stopRelay/connectRelay` + relay polling on worker thread.
- Controller: `peerStartRelay/peerStopRelay/peerConnectRelay`.
- CommunicationsPage: relay group (start/stop, room, TLS role, connect via relay).
- Test `relayTlsMessageRoundTrip`: relay + TLS server/client via relay room, message round-trip — PASS.
- libsecnet HEAD `9bffeb3` verified 15/15. All configs 0 warnings; no-deps 3/3, BENC 3/3, secnet 4/4 (6 transport cases).

## 2026-12-20 — ASan/UBSan verification + FilesPage QML fix
- Built secnet-enabled config with `-fsanitize=address,undefined`: all tests PASS under ASan/UBSan (`core_unit` 39+1skip, `controller_unit` 11+1skip, `secnet_transport` 6, `gui_smoke` clean).
- Fixed FilesPage QML `ReferenceError: pendingLines/pendingKind is not defined` (properties were nested inside ColumnLayout) by moving `fileKind/pendingKind/pendingLines` to Page root; smoke output now clean.
- All configs: 3/3, 3/3, 4/4 PASS; 0 compiler warnings.

## 2026-12-20 — CMake: official secnet::secnet package target
- CMake now prefers `find_package(secnet CONFIG)` (`SECNET_PREFIX`), linking `secnet::secnet` (transitive OpenSSL); falls back to `SECNET_ROOT`/`SECNET_LIBRARY`+OpenSSL. Verified: package build 4/4 PASS (0 warnings), fallback build PASS, default build 3/3 PASS (0 warnings). README updated.

## 2026-12-20 — Editor encoding support (I-08) + deterministic BENC probe (flaky test fixed)
- Added `TextCodec` (UTF-8/UTF-16LE/UTF-16BE BOM detection, Latin-1 fallback when not valid UTF-8, encode/decode, lossless check). `TextDocument` tracks encoding; controller detects on open, encodes on save (refuses lossy Latin-1), exposes `documentEncoding` + ComboBox in EditorPage. Tests `textCodecRoundTrip`, `encodingDetectedAndPreserved`.
- Found flakiness: the BENC integrity probe used an entropy heuristic that could pass under CTest (controller test caught corrupted `"secret pQyload"`), allowing corrupt encryption through. Replaced with deterministic differential partial-block probe (`benc_chacha20_xor` 64 vs 63 zero bytes must match; buggy → 63/63 differ, patched → 0/0) using public `benc_crypto.h` API. Verified: real BENC skips consistently (3 runs), patched temp copy passes all (controller 13/13, core 41/41).
- Build/verification: default 3/3, BENC 3/3, SECNET 4/4, all 0 warnings; smoke clean.

## 2026-12-20 — libsecnet 0.2.0 verified; non-blocking accept; fingerprint verification (I-09)
- libsecnet HEAD `9a58f7f` (v0.2.0): build PASS, CTest 15/15 PASS; Securitor rebuilt: 0 warnings, CTest 4/4.
- `SecnetTransport::runListen`: accept now polls in 50 ms slices (bounded by accept deadline) so `stop()`/`disconnect()` are not blocked for the full timeout when no peer connects.
- Controller: `verifyPeerFingerprint` (normalizes colons/spaces, sets trust verified/mismatch/no-fingerprint), `peerTrust` property reset on fingerprint change, `reconnectToLastPeer` (stores last host/port/TLS params). Test `fingerprintVerificationState`.
- CommunicationsPage: trust label, expected-fingerprint field + Verify button, Reconnect button.
- I-09 closed (minimal pairing/fingerprint confirmation + reconnect).
- Verified: default 3/3, BENC 3/3, SECNET 4/4, smoke clean, 0 warnings.

## 2026-12-20 — Tab state reset fix + Linux packaging (T-030 Linux step)
- `newDocument`/`selectTab` now call `resetTransientState()` (clears cursor/search and emits signals), fixing stale cursor/search after new document or tab switch; test `tabSwitchResetsTransientState`.
- Added `packaging/linux/securitor.desktop`, `packaging/linux/securitor.svg`, install rules for desktop/icon, CPack config (TGZ + DEB on Debian-like).
- Verified: `cpack` generated `securitor-0.1.0-Linux.tar.gz` and `securitor-0.1.0-Linux.deb`; extracted package binary runs `--smoke` clean; .deb Depends generated (Qt6/sqlite3/libc).
- libsecnet HEAD remains 0.2.0 (`9a58f7f`); BENC unchanged (`a5af239`, B-003 open).

## 2026-12-20 — External modification guard + recent-file open button
- `TextDocument` records `diskStamp` (file size + mtime) on open/save; `saveDocumentAs` refuses to overwrite a file changed on disk since load/save (status explains), `saveDocumentAsForced` is the explicit override. `FilesPage` recent list gets an "Open" button.
- Test `externalChangeRefusedWithoutForce` (controller 15 pass + 1 skip).
- libsecnet HEAD `6bdfb9d`: build PASS, 15/15 tests. Config A/B/C: 0 warnings, 3/3/3/4 tests, smoke clean.

## 2026-12-20 — Editor shortcuts + CI packaging
- EditorPage: added Ctrl+O (open), Ctrl+N (new), Ctrl+H (replace all) alongside Ctrl+S/Ctrl+F.
- CI: installs libssl-dev, runs CPack packaging step; removed no-op placeholder step.
- libsecnet HEAD `cc32d73` verified: build PASS, 15/15 tests. All configs 0 warnings, tests pass, smoke clean.

## 2026-12-20 — Workspace move/copy exposed in controller + UI
- `workspaceMove`, `workspaceCopy`, `workspaceFolders` (flattened folder list incl. root) exposed; WorkspacePage "Move/Copy" item action with destination dialog (Move/Copy/Cancel, error display).
- Test `workspaceMoveCopyFlow`: copy into folder, duplicate-name move rejected, move to root, self-descendant move refused, folder delete adjusts total size.
- Verified: configs A/B/C 0 warnings; controller 16 pass + 1 skip; smoke clean.

## 2026-12-20 — libsecnet 0.2.3 APIs integrated
- libsecnet HEAD `7a07d98` (v0.2.3): build PASS, 15/15 tests.
- `SecnetTransport`: switched message send/recv to `secnet_connection_send_message`/`recv_message` (SECNET_MESSAGE_FLAG); relay now supports optional shared secret (`secnet_relay_config_t.auth_secret`, `secnet_connection_connect_relay_auth`); file transfer events carry upstream SHA-256 (`secnet_file_info_t.sha256`).
- Controller/UI: relay secret field passed to start/connect relay.
- Tests: `relayTlsMessageRoundTrip` with secret; new `relayRejectsWrongSecret`; 7 transport cases PASS.
- Configs A/B/C: 0 warnings, 3/3, 3/3, 4/4 PASS; smoke clean.

## 2026-12-20 — libsecnet 0.2.4 verified; certificate-pinned connect + pairing code (I-09)
- libsecnet HEAD `8ff1905` (v0.2.4): build PASS, 15/15 tests; Securitor rebuilt: 0 warnings, CTest 4/4.
- `peerConnectPinned` (validates 64-hex pin, connects with `pinned_fingerprint` enforced by libsecnet TLS), `pairingCode()` (space-separated fingerprint groups); CommunicationsPage "Connect & Pin" and pairing code display. Tests: `pairingCodeAndPinValidation`, `pinnedConnectRejectsMismatch` (wrong pin never reaches Connected).
- BENC re-inspection: committed HEAD `a5af239` still defective; BENC working tree has uncommitted WIP fixing `benc_chacha20_xor` (temp copy from worktree passes probe) — not usable as a dependency until upstream commits/releases. Config B re-verified against `git archive HEAD` export: 3/3 PASS (BENC tests skip).
- Config A/B/C: 0 warnings, 3/3, 3/3, 4/4; smoke clean.

## 2026-12-20 — Workspace rename/delete confirmation; comm active-conversation fix
- WorkspacePage: item "Rename" dialog and "Delete" confirmation dialog (warns folder deletes contents; only closes on success); move dialog title scope fixed (`moveDialog.itemName`).
- CommunicationsPage: message compose now targets `commActiveConversation` (was always using contacts[0]); disabled with hint until a chat is opened; shows active conversation id. Controller exposes `commActiveConversation`.
- All dialog bindings qualified to avoid QML scope ReferenceErrors.
- Config A/B/C: 0 warnings; smoke clean; tests 3/3, 3/3, 4/4. BENC HEAD remains a5af239 (defective, uncommitted WIP only).

## 2026-12-20 — libsecnet 0.2.7 verified; communication metadata persistence
- libsecnet HEAD `b5dae53` (v0.2.7): build PASS, 15/15 tests; Securitor rebuilt: 0 warnings, 4/4.
- Added `CommunicationStoreSqlite` (identities, contacts, conversations) and wired into `AppController`; metadata restored on startup, saved after each mutation. Message bodies intentionally NOT persisted (B-003). DB stores metadata unencrypted locally (documented in header).
- `CommunicationModel::restoreIdentity/restoreContact/restoreConversation` for stable-id restore.
- Test `commMetadataPersistsAcrossRestart` (new controller instance sees identity/contact/trust/conversation with same id). controller_unit 18 pass + 1 skip; core_unit 40 pass + 1 skip.
- Config A/B/C: 0 warnings, 3/3, 3/3, 4/4; smoke clean.

## 2026-12-20 — BENC v1.11.0 verified; B-003 RESOLVED
- Verified official tag `v1.11.0` (`ed56487`, HEAD `d511433`) via read-only export: build PASS, `make test` 109/109, deterministic ChaCha20 probe diff=0, selftest OK, version 1.11.0.
- Securitor CMake: prefers `find_package(benc CONFIG)` → `benc::benc` (`BENC_PREFIX`), fallback `BENC_ROOT`/`BENC_LIBRARY_FILE`. Fixed cache-variable name collision with the package's own `BENC_LIBRARY`.
- Probe passes: `BencAdapter::capabilities()` reports Available (v1.11.0); core 41/41, controller 18/19 (1 skip secnet), string round-trip verified.
- B-003 closed. Noted: v1.10.0 private-format containers unrecoverable in v1.11.0; Securitor never persisted encrypted data (fail-closed), no migration needed.
- Remaining BENC limits: no random-access/page API → SQLite encryption must use in-memory + encrypted snapshot (next task).

## 2026-12-20 — P0: Full encrypted SQLite storage (in-memory SQLite + BENC-encrypted snapshot)
- BENC 1.11.0 has whole-container memory encryption only (no page/random-access API). Implemented `SecureDatabase`: SQLite `:memory:` (temp_store=MEMORY, journal_mode=MEMORY, no WAL/SHM/journal/temp on disk) + serialize (sqlite3_serialize) → BENC encrypt → atomic write; open = BENC decrypt → sqlite3_deserialize. Wrong password/tamper fail closed; password zeroed on close; corrupt snapshot refused and preserved.
- Legacy migration: plaintext SQLite file at the snapshot path (from earlier builds) is detected by SQLite header, imported into the vault, atomically replaced, and `-wal/-shm/-journal` sidecars removed.
- Stores share the in-memory `Database` (`SettingsStoreSqlite`/`RecentFilesStoreSqlite`/`CommunicationStoreSqlite` gained `Database*` ctor). `AppController` holds `SecureDatabase vault_`; `unlockVault(password)` / `lockVault()`; all mutations persist the vault. Default state is locked (no plaintext read/write). Main.qml adds Unlock dialog (Unlock / Continue locked) and lock attempts persist first.
- Test `encryptedVaultStorage`: file is not SQLite, contains no recognizable secrets, wrong password fails safely, correct password restores settings+identity; restart persistence test updated to unlock.
- Config A (no deps): 3/3; Config B (BENC 1.11.0): 3/3 (core 41, controller 19 pass + 1 skip secnet); Config C (BENC 1.11.0 + secnet 0.2.7): 4/4; 0 warnings; smoke clean.

## 2026-12-20 — Workspace persistence in encrypted vault
- `WorkspaceModel::snapshot()/restore()` (depth-first, validates single root, parents, cycles, depth); `WorkspaceStoreSqlite` persists nodes (opaque ids, parent, name, type, size, modified, encrypted flag) in the encrypted vault; wired into `AppController` (load on unlock, save+persist after each mutation).
- Tests: `workspaceSnapshotRestore` (round-trip + malformed rejection); `workspacePersistsInVault` (create folders/files, lock, reopen, verify; locked controller shows empty default).
- Config A: 3/3; Config B (BENC 1.11.0): 3/3; Config C (+secnet 0.2.7): 4/4; core 42/42; controller 21/21; 0 warnings; smoke clean.

## 2026-12-20 — Encrypted message-body persistence
- `CommunicationModel::restoreMessage`; `CommunicationStoreSqlite` adds `comm_messages` table (id, conversation_id, sender_id, body, timestamp, state, attachment_id, outgoing) inside the encrypted vault; saved with metadata transactionally.
- `commSendMessage` persists vault. Test `messageBodiesPersistEncrypted`: body not present in vault blob plaintext; restored after lock/unlock.
- Config C: 0 warnings, controller 22/22, CTest 4/4.

## 2026-12-20 — Encrypted document persistence in vault; libsecnet 0.2.22 verified
- `DocumentStoreSqlite` (vault_documents: id, name, format, encoding, line_ending, content) inside the encrypted vault; `AppController::saveDocumentToVault/openVaultDocument/removeVaultDocument/vaultDocuments`; `DocumentSession::openVaultDocument`; EditorPage "Save to Vault"/"Vault Docs" dialogs.
- Test `documentVaultPersistence`: Unicode content saved, absent from vault file plaintext, restored after lock/unlock; delete works.
- libsecnet HEAD `d7789aa` (v0.2.22): build PASS, 16/16 tests; Securitor rebuilt: 0 warnings, 4/4.
- Config C: controller 23/23, smoke clean.

## 2026-12-20 — Linux keyring integration (Secret Service) with manual fallback
- `Keyring` (src/app/keyring.{hpp,cpp}) via Qt6::DBus to `org.freedesktop.secrets`: available(), store(), lookup(), clear(); plain session, CreateItem(attrs, secret, replace), SearchItems, GetSecret, Delete; no plaintext key persistence elsewhere.
- `AppController`: `rememberVaultPassword` (explicit consent), `unlockVaultFromKeyring`, `forgetVaultPassword`, `keyringAvailable`; password cleared from memory on lock. `Main.qml` unlock dialog: "Remember password in system keyring" checkbox, "Unlock from Keyring" button, honest unavailable notice. Manual password always available.
- Verified live against a running Secret Service: store/lookup/clear round-trip. Test `keyringVaultUnlock` (remember -> lock -> unlock from keyring -> forget -> keyring fails -> manual password works).
- Config A: 3/3; Config B (BENC 1.11.0): 3/3; Config C (BENC 1.11.0 + SECNET 0.2.22): 4/4; controller 24/24 (C); 0 warnings; smoke clean.

## 2026-12-20 — Workspace file-content encryption (BENC-sealed content in vault)
- `SecureDatabase::seal/unseal` (per-object BENC container using vault key); `Statement::bindBlob/getBlob` for binary containers (text binding truncated at NUL — fixed).
- `WorkspaceStoreSqlite`: `workspace_content` table (node_id, container BLOB); `saveContent/loadContent/removeContent`.
- `AppController`: `workspaceImportFile` (16 MiB cap, encrypts with BENC, stores sealed BLOB + model node + vault persist), `workspaceOpenFile` (unseal to editor), `workspaceSaveFile` (re-seal + update size + persist), `workspaceIsFile`; `workspaceDelete` removes sealed content rows of the deleted subtree; new/plain open clears workspace file context.
- WorkspacePage: Import File (FileDialog), per-file "Open"; EditorPage: "Save Workspace File". Workspace UI marked encrypted.
- Test `workspaceFileContentEncrypted`: import -> content/name absent from vault plaintext -> lock/unlock -> open -> Unicode round-trip -> edit/save -> reopen -> delete subtree.
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; controller 25/25 (C); smoke clean.

## 2026-12-20 — libsecnet 0.2.24 verified; auto-lock (C++ core); clipboard guard; B-004 ML-KEM blocker
- libsecnet HEAD `66ffbf2` (v0.2.24 P0): build PASS, 19/19 tests; Securitor rebuilt: 0 warnings, 4/4.
- BENC re-inspected v1.11.1 (`fb956f9`): still legacy Kyber round-3, no FIPS 203 ML-KEM API/naming → B-004 recorded; no ML-KEM claims in Securitor.
- Auto-lock: C++ `QTimer` in AppController (configurable `autoLockMinutes`, single-shot, reset on user activity via `notifyUserActivity`, applyBuffer/text cursor hooks, QML TapHandler; immediate lock on `QGuiApplication::applicationStateChanged` non-active; `setAutoLockOverrideMs` for tests). Test `autoLockTimeoutLocksVault` (timeout locks; activity resets; lock stops timer).
- Clipboard security: `ClipboardGuard` (records exact content Securitor copied; `takeIfOwned` only clears when clipboard still equals copied content; external replacement is never erased; forget clears buffer). Controller `copySecureText` (uses `clipboardClearSeconds`, auto-clear timer), `clearClipboardNow`, cleared on vault lock; returns honest status when no GUI app. Test `clipboardGuardOwnership`.
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; core 43; controller 26; smoke clean.

## 2026-12-20 — Workspace transaction rollback fixes
- Import failure now removes sealed content row and model node (no orphan); save failure restores previous model size.
- Config C controller 26/26; 0 warnings.

## 2026-12-21 — Workspace atomic transactions + remaining failure-path coverage
- `97276c6`: WorkspaceStoreSqlite `saveWithContent/removeWithContent` (single SQLite transaction for metadata+content), controller import/save/delete wiring, persist failure injection hooks, test `workspaceFailureInjectionConsistency`.
- `9a3f597`: SecureDatabase `setSealFailureForTest`/`setUnsealFailureForTest` + `captureImage/restoreImage`; WorkspaceStoreSqlite one-shot mid-transaction write-failure hook. `workspaceSaveFile` rolls back model size + in-memory vault image on failure (compensating rewrite fallback); `workspaceDelete` rolls back model+vault image and reports persist failure honestly (returns false with error) instead of true. Test `workspaceFailureInjectionMorePaths` covers seal failure on import/save, unseal failure fail-closed (simulated corrupt container), mid-transaction store failure on save keeps old content durably, store/persist failure on delete reports failure and keeps node durably.
- Config A 3/3; B 3/3; C 4/4; controller_unit 28/28 (C); 0 warnings; smoke clean.

## 2026-12-21 — libsecnet 0.2.26 verified; Securitor integration re-verified
- Verified upstream tag `v0.2.26` (09cc7e8) / HEAD 8e44e22, 72/72 exported symbols, installed tree `/tmp/kilo/inst26` (`bin/secnet`, `libsecnet.so.0.2.26`, CMake package, pkg-config).
- Securitor rebuilt with `-DSECNET_PREFIX=/tmp/kilo/inst26 -DBENC_ROOT=<benc>` + Qt 6.12: 0 warnings; CTest 4/4; controller 28/28; secnet_transport 8/8 (TLS message+file, discovery, authenticated relay, wrong-secret rejection, pinned fingerprint mismatch rejection).
- Note: build must export `LD_LIBRARY_PATH=$QT/lib` so Qt 6.12 `rcc` runs; tests need offscreen platform (`QT_QPA_PLATFORM=offscreen`) and Qt lib path.
- BENC: inspected read-only; working tree contains uncommitted `benc_mlkem.h`/`benc_mlkem.c` (ML-KEM-512/768/1024, vendored mlkem-native v2.1.0) not committed or released (tag v1.11.1 = fb956f9 has no ML-KEM). B-004 stays OPEN; Securitor makes no ML-KEM claim.

## 2026-12-21 — Messaging transport→model/persistence integration
- `AppController::handleInboundPeerMessage` (shared by timer event path and `peerInjectMessageForTest`): inbound `SecnetEvent::Message` now appended to active conversation as incoming Delivered message and persisted via encrypted comm store.
- `commSendMessage`: routes body through `transport_.sendMessage` when `peerState_ == "Connected"` (state Sent on success, Failed + peerError on transport error); otherwise remains Queued (offline queue, never reported delivered).
- Test `commTransportMessageIntegration` added (offline queue, inbound association, encrypted persistence, restore after lock/unlock).
- Dependency observation (read-only): BENC working tree has uncommitted ML-KEM work; its rebuilt archive rejects `benc_encrypt` (BENC_E_INVALID_ARG). Used clean exported `v1.11.1` (`/tmp/benc-111`) for verification; BENC untouched.

## 2026-12-21 — Clipboard ownership tracking (Stage C)
- `AppController` connects to `QClipboard::changed` (GUI apps only) and releases `ClipboardGuard` ownership + stops the auto-clear timer on any external clipboard change (even identical text), so foreign clipboard content is never erased; internal set/clear guarded by `settingClipboard_`.
- Editor QML Ctrl+C / Ctrl+X route selected text through `copySecureText` (cut removes selection after secure copy); SettingsPage clipboard note updated to describe real behavior.
- Test `clipboardOwnershipTracking` (controller tests now `QTEST_MAIN` + `QT_QPA_PLATFORM=offscreen` on CTest): external replacement cancels auto-clear; re-copy then timeout clears and releases ownership.
- `CommunicationStoreSqlite::load` orders messages by `timestamp, rowid` (deterministic insertion order on reload instead of random opaque id tie-break).
- `818f29b` pushed and synced; Config C 4/4 (controller 30/30, secnet 8/8), 0 warnings, repeated runs stable.

## 2026-12-21 — Live two-controller loopback messaging (Stage E)
- Test `liveTransportMessagingLoopback`: real TLS listener server controller + client controller (openssl loopback certs, ephemeral port), `peerReceiveMessage` armed on server, `commSendMessage` on client sends over live session → client message Sent, server inbound message Delivered + persisted, restored after lock/unlock. Handshake retried (re-listen/connect) for scheduling races; 3 consecutive Config C runs stable (31 controller tests).

## 2026-12-21 — Message retry/resend + state UI (Stage E)
- `commRetryMessage(conversationId, messageId)`: only Failed/Queued outgoing messages; requires Connected; sends via `transport_.sendMessage`, marks Sent (or Failed + peerError), persists state; refuses already-sent/non-outgoing/unknown ids and offline retry (stays Queued, honest error).
- CommunicationsPage shows per-message state text and a Retry button for queued/failed outgoing messages.
- Tests: offline retry refused (stays Queued), unknown id refused; live loopback: queued message sent via retry -> Sent, no duplicate resend, fresh send -> Sent; persistence across lock/unlock. Config A 4/4, B 3/3, C 4/4, controller 31, 0 warnings.

## 2026-12-21 — T-028 security review: owner-only file permissions
- `writeFileAtomic` (vault snapshot `settings.conf.db`, sealed containers, settings) and `Logger::init` now force owner read/write permissions (temp file before rename, log file after open) so sensitive files are not group/world readable under permissive umask.
- Reviewed logging: app logs contain error context only (no passwords, keys, message bodies, or document content); password buffers zeroed on vault close/lock; keyring password zeroed on lock; clipboard buffer zeroed on forget; legacy plaintext SQLite sidecars removed on migration.
- Test `atomicWriteAndLogPermissions` asserts group/other bits cleared; core_unit 44 passed; Config A 4/4, B 3/3, C 4/4; 0 warnings.

## 2026-12-21 — T-028 SECURITY.md refresh
- Rewrote SECURITY.md to match verified current state: cryptography boundary (BENC only, no ML-KEM claim), encrypted vault design and fail-closed behavior, owner-only file permissions, logging no-secret rule, keyring/auto-lock, clipboard ownership/non-erasure rule, transport trust/pinning/relay auth, and an explicit implemented vs NOT verified list.

## 2026-12-21 — Stage 1: BENC v2.0.0 migration (FIPS 203 ML-KEM, container v7)
- Replaced obsolete BENC 1.x integration: `BencAdapter` uses `<benc/benc_mlkem.h>` public API (`mlkemGenerateKeyPair`, hybrid encrypt/decrypt, key parse/encode for raw binary + base64 text), functional probe (encrypt/decrypt/container v7) replaces ChaCha20 probe, `capabilities().mlkemAvailable`, `containerInfo` reports `mlkemParamSet`, `BENC_E_UNSUPPORTED` mapped to clear legacy Kyber v5/v6 error.
- CMake: `find_package(benc 2.0.0 CONFIG)` via `BENC_PREFIX`; fallback `BENC_ROOT` rejects non-v2 (`BENC_VERSION_MAJOR`). BENC v2.0.0 built from read-only `git archive HEAD` (`bc7f688`) to `/tmp/benc-200-inst`; BENC repo untouched.
- Docs: `README.md`, `README.fa.md`, `DEPENDENCIES.md`, `.circular/BLOCKERS.md` (B-004/B-005 RESOLVED; B-006 no streaming API; B-007 two-device pending), `.circular/STATE.md`/`PLAN.md`/`ISSUES.md`/`RELEASE_READINESS.md` reconciled.
- Test `bencMlkemHybridRoundTrip`: ML-KEM-512/768/1024 keygen sizes, key encode/parse round trip, hybrid encrypt/decrypt, container v7 + mode 2 + param set, wrong password/key rejection, mismatched key rejection, legacy v5 rejection. `core_unit` 45 passed; Config A 3/3, B 3/3, C 4/4; 0 warnings.

## 2026-12-21 — T-031: user-facing FIPS 203 ML-KEM key-file workflow
- `FileEncryption::parseKeyFile` (raw binary or base64 key files, owner-only keys), `encryptFileHybrid`/`decryptFileHybrid` (BENC_MODE_HYBRID; refuses password-only container in hybrid decrypt and hybrid container in password-only decrypt; overwrite approval, symlink refusal, atomic ciphertext).
- Controller: `generateMlkemKeyFiles(pubPath, privPath, bits 512/768/1024)` (refuses existing files, identical paths, bad bits; owner-only base64 key files), `encryptFileHybridTo`/`decryptFileHybridTo`, `bencMlkemAvailable` property.
- FilesPage: ML-KEM key file field + Encrypt/Decrypt (PQ) buttons with approval dialog lines; Post-Quantum Key Generation group (paths + parameter set combo).
- Test `mlkemKeyFileHybridWorkflow`: keygen/overwrite refusal/bad bits/same path, hybrid encrypt container v7 mode 2 ML-KEM-768, ciphertext plaintext absence, wrong password/key refusal (no output), round-trip, cross-mode container refusal. controller_unit 32 passed; core 45; Config A 3/3, B 3/3, C 4/4; 0 warnings.

## 2026-12-21 — Stage 2: large-file evidence + tests
- BENC 2.0.0 public headers/symbols re-checked: no file/stream encrypt API; memory API whole-buffer; progress callback not invoked in memory API (B-006 evidence).
- New `largeFileTransferLoopback` (secnet_transport): 100 MiB file loopback TLS transfer, chunked write/hash, SHA-256 equal (source, destination, reported detail), max RSS 20,088 KB, 2.6 s. secnet timeout raised to 300 s.
- New `fileEncryptionOver16MiB` (controller): 20 MiB password + hybrid ML-KEM encrypt/decrypt round-trip SHA-256 equal, max RSS 64,940 KB, 1.8 s; 65 MiB refused with no output.
- Docs/records updated (README en/fa, BLOCKERS B-006 evidence, context).

## 2026-12-21 — Stage 3: secure QR device pairing
- Core `PairingManager`: payload `SECURITOR-PAIR|v1|host|port|token|expiry` (validated host/port/token/expiry, size cap), one-time random 128-bit token, default 120 s TTL, constant-time compare, wrong token does not consume offer, replay rejected after pairing, cancel/reject clear token, expiry state, parse rejects malformed/unknown scheme/version.
- `PairingStoreSqlite` persists paired devices in the encrypted vault; revoke supported; cleared on lock.
- Controller: `pairingStartOffer`, `pairingCancelOffer`, `pairingOfferPayload`, `pairingSaveQr`/`pairingImportQr` (OpenCV QR via `QrCode`), `pairingAcceptPayload`, `pairingSendHello`, `pairedDevices`, `revokePairedDevice`, `pairingState`, `pairingError`, `qrAvailable`; inbound `SECURITOR-PAIR-*` frames intercepted in `handleInboundPeerMessage` (hello/token accept->ACK/reject; ACK->paired; REJECT->rejected; malformed ignored, never chat text).
- UI: CommunicationsPage "Device Pairing (QR / one-time token)" group (offer, payload display, QR save/import, paste payload, send hello, paired devices + revoke).
- `QrCode` optional OpenCV (4.10 found): PNG encode with quiet zone, decode; honest unavailable fallback (text payload still works).
- Tests: `pairingStateMachine` (core), `qrCodeRoundTrip` (core), `pairingControllerWorkflow` (controller: offer/TTL/wrong token/malformed ignore/one-time accept/replay/ACK import/persist/revoke). core_unit 47; controller_unit 34; Config A/B/C green; 0 warnings.

## 2026-12-21 — CI workflow refreshed + ASan/UBSan local verification
- `.github/workflows/ci.yml` rewritten: `linux-core` (no deps, build/test/CPack), `linux-full` (pinned BENC `v2.0.0` + libsecnet `v0.2.26` from upstream tags built/installed in temp prefixes; OpenCV dev installed; build/test/CPack), `linux-sanitizers` (Debug ASan/UBSan, no external deps). GitHub Actions execution NOT verified (no remote run from this environment).
- Local ASan/UBSan Config A (no deps, Debug, `-fsanitize=address,undefined`, `ASAN_OPTIONS=detect_leaks=0`): build PASS, CTest 3/3.

## 2026-12-21 — Stage 4: platform guard + support matrix
- `Keyring`: implementation compiled only on Linux/Unix non-Apple non-Android; non-Linux stubs report honest unavailability; `keyring.hpp` no longer includes DBus; CMake links `Qt6::DBus` only on Unix non-Apple non-Android (`SECURITOR_DBUS_LIBS`).
- Added `docs/PLATFORM_SUPPORT.md` (honest classification: Linux native-runtime-tested; others configured/source-compatible only; secure storage/platform adapters not implemented).
- Stale temp build dirs cleared during verification; BENC v2.0.0 + libsecnet v0.2.26 rebuilt from read-only `git archive` exports to `/tmp/benc-200-inst` and `/tmp/sn26-inst` (previous /tmp prefixes were lost).
- Final verification: Config A 3/3, B 3/3, C 4/4 (core 47, controller 34, secnet 9, smoke), 0 warnings.

## 2026-12-21 — Stage 5/6 documentation: validation procedure + threat model
- Added `docs/TWO_DEVICE_VALIDATION.md` (manual physical two-device procedure, status PENDING/B-007, prerequisites, steps, evidence to record).
- Added `docs/THREAT_MODEL.md` (assets, controls with verification status, residual risks).

## 2026-12-21 — Stage 7: QML property exposure fix, install/packaging verification
- Pairing state exposed as Q_PROPERTY (pairingState, pairingError, pairingOfferPayload, pairedDevices, qrAvailable) so QML binding works without TypeError; CommunicationsPage updated (`app.pairingOfferPayload`).
- Smoke tests clean (built + installed binary), 0 QML warnings.
- Install layout verified: `bin/securitor`, `lib/libsecuritor_core.a`, desktop entry, icon. CPack produced `securitor-0.1.0-Linux.tar.gz` and `.deb` (depends Qt6/SQLite/OpenSSL/OpenCV system libs). Note: BENC/libsecnet are static in this build; shared secnet runtime library would be needed if built shared.
- Final matrix: Config A 3/3, B 3/3, C 4/4; core 47; controller 34; secnet 9; smoke clean; 0 warnings.

## 2026-12-21 — Full sanitizer verification (BENC 2.0.0 + libsecnet 0.2.26)
- Debug ASan/UBSan build with `-DBENC_PREFIX=/tmp/benc-200-inst -DSECNET_PREFIX=/tmp/sn26-inst`: build PASS; CTest 4/4 (core_unit 47, controller_unit 34, secnet_transport 9, gui_smoke) with no sanitizer reports (`ASAN_OPTIONS=detect_leaks=0`).

## 2026-12-21 — Stage B: libsecnet v0.3.2 migration
- Exported v0.3.2 (commit e167b04) via read-only `git archive` to `/tmp/sn32-src`, built/tested (22/22 upstream) and installed to `/tmp/sn32-inst`.
- CMake: `find_package(secnet 0.3.2 CONFIG)`; `SECNET_PREFIX` warning when <0.3.2; fallback `SECNET_ROOT` header version check (rejects <0.3 via `SECNET_VERSION_MINOR`). Runtime check in `secnet_transport` availability test asserts `secnet_version() == "0.3.2"` and ABI >= 2.
- `SecnetTransport`: async file transfer (`sendFileAsync`/`receiveFileAsync`/`pauseTransfer`/`resumeTransfer`/`cancelTransfer`/`transferProgress`/`transferActive`) driven via `secnet_file_start_async`/`poll_async`/`pause_async`/`resume_async`/`async_state_of` on the worker thread with progress callback; completion event emitted only on libsecnet `COMPLETED` (SHA-256 verified); timeout/connection-loss/cancel handled; `listen(..., bindHost)` for IPv6 bind (default `0.0.0.0`).
- Controller: `peerSendFileAsync`/`peerReceiveFileAsync`/`peerPauseTransfer`/`peerResumeTransfer`/`peerCancelTransfer`, `peerTransferActive`/`peerTransferProgress`/`peerTransferState` properties; transfer state changes emit `peerChanged`. CommunicationsPage: async send/recv, progress bar, Pause/Resume/Cancel.
- Adapter status detail updated; README en/fa, DEPENDENCIES, CI pinned to v0.3.2.
- Tests: `asyncFileTransferProgressPauseCancel` (8 MiB async transfer, paused state observed, resume, completion + SHA-256, cancellation terminal state + no published file), `ipv6ConnectListens` (IPv6 `::1` bind/connect/TLS/message), `discoveryIpv6AndDedupe` (dual-stack discovery, peer dedupe, IPv6 host observed). secnet_transport 12 passed; controller 34; core 47; Config A/B need re-verify.

## 2026-12-21 — Stage D: messaging reliability (envelopes, ACK delivery, dedupe)
- Wire format: `SECURITOR-MSG|v1|<msgId>|<body>` and `SECURITOR-ACK|v1|<msgId>`; protocol frames intercepted before chat handling and never surfaced as chat text. Stable message ids are carried in envelopes; inbound message stored with local id `peer:<msgId>`.
- Delivery semantics: socket write success -> `Sending` then transport `MessageSent` correlation -> `Sent`; `Delivered` only on peer ACK; failed send correlation -> `Failed`. Duplicate inbound envelopes ignored (same stable id; ACK still sent idempotently for retried messages). Retry refuses duplicate send while in flight and accepts Failed/Queued/Sending (not Sent/Delivered).
- `CommunicationModel::appendMessageWithId` for stable-id insertion (rejects duplicate ids).
- `SecnetTransport::sendMessage(text, error, correlationId)`; async send result reported via State("MessageSent", correlationId) or Error(detail=correlationId).
- Tests updated/added: `liveTransportMessagingLoopback` (queued retry -> ACK Delivered, fresh send Delivered, duplicate envelope ignored, persisted), `communicationModelBasics` (stable-id dedupe). SECURITOR-MSG frame prefix fix verified.
- Config C (BENC 2.0.0 + secnet 0.3.2): CTest 4/4; controller 34; core 47; secnet 12; 0 warnings.

## 2026-12-21 — Stage E/I: tamper rejection + bounded parser fuzz sweep
- Test `tamperedContainerRejectedAndFuzzSweep`: bit-flipped sealed containers (start/middle/end) and truncated container rejected; tampered .bcb file decrypt fails with no plaintext output; 80 random inputs through BENC decrypt/containerInfo, PairingManager::parsePayload, SmsPayload::reassemble; 40 mutated valid containers rejected.
- Config A 3/3, B 3/3, C 4/4 (core 48, controller 34, secnet 12, smoke); 0 warnings.

## 2026-12-21 — Stage J: SMS .bct payload workflow (no OS SMS transport)
- Controller `smsEncryptToFragments` (BENC text container v7 -> SmsPayload SC1 fragments <=160 chars; refuses empty plaintext/password; unavailable BENC reported honestly) and `smsDecryptFragments` (reassemble with missing/duplicate/corrupt/incomplete reporting -> BENC decryptString; wrong password fails).
- CommunicationsPage "SMS Payload (.bct, BENC text container)" group: encrypt-to-fragments, fragment text area, reassemble & decrypt with explicit "confirm before sending; OS SMS sending not implemented" note.
- Test `smsBctPayloadWorkflow`: round-trip unicode, fragment prefix/size/no plaintext leak, wrong password, duplicate, missing, corrupted fragment, empty inputs. Configuration A/B still green.
- OS SMS bridge remains NOT_IMPLEMENTED (platform mobile APIs/permissions unavailable); classified DEFERRED.

## 2026-12-21 — Stage K: sanitizers, packaging, install verification (libsecnet 0.3.2)
- Full Config C (BENC 2.0.0 + libsecnet 0.3.2 + OpenCV) Debug ASan/UBSan: build PASS; CTest 4/4 (core 48, controller 35, secnet 12, smoke) with no sanitizer reports (`ASAN_OPTIONS=detect_leaks=0`).
- TSan Config A: build PASS; reported races are inside uninstrumented third-party libs (Qt6Core/Qt6Qml/libdbus); no Securitor source frame as racy. TSan run not clean -> not claimed as passing; recorded as tooling limitation.
- CPack TGZ+DEB generated from Config C; `cmake --install` to `/tmp/sec-inst2`; installed binary `--smoke` PASS (needs Qt and libsecnet shared libraries on LD_LIBRARY_PATH; BENC static).

## 2026-12-21 — libsecnet v1.0.0 migration
- Exported annotated tag `v1.0.0` (-> commit 4636918) read-only via `git archive v1.0.0` to `/tmp/sn100-src`, built/tested (25/25 upstream) and installed to `/tmp/sn100-inst` (secnet::secnet, ABI 2, 77 SECNET_API).
- CMake requires `find_package(secnet 1.0.0 CONFIG)`; SECNET_PREFIX warning and SECNET_ROOT header major check reject v0.3.2 (verified: Config with 0.3.2 prefix builds without secnet and reports warning). Runtime test asserts `secnet_version()=="1.0.0"` and ABI 2.
- Verified unchanged 77-symbol API/ABI against v1.0.0; async transfer engine, IPv6 transport, discovery, pairing, messaging all pass unchanged.
- New test `asyncFileTransferResumeAfterCancel`: 6 MiB transfer cancelled mid-way, `.part` retained, no published file; fresh async transfer resumes from `.part` and completes byte-equal with SHA-256, `.part` removed. Note: receiver peer gives up after its timeout (short timeout in test) before a new receiver can resume the same session.
- Config C (BENC 2.0.0 + libsecnet 1.0.0 + OpenCV): build 0 warnings, CTest 4/4, secnet_transport 13.

## 2026-12-21 — Stage J: encrypted crash recovery (in-vault sealed drafts)
- Controller debounced recovery timer (3 s) saves unsaved active draft into DocumentStoreSqlite record `recovery-draft` (content stored only in in-memory SQLite + BENC-sealed vault snapshot; no plaintext temp/autosave files). `refreshRecoveryState` on unlock, `recoverDraft` (opens modified document), `discardRecovery`, `flushRecoveryDraftForTest`, properties `recoveryAvailable`/`recoveryName`/`recoveryPreview`; recovery cleared on save (vault/file/workspace) and on lock in-memory state.
- EditorPage amber recovery banner with Recover/Discard.
- Test `encryptedCrashRecovery`: draft persisted, vault file ciphertext-only (no plaintext), unlock banner state, recover content, discard, save clears draft.
- Config C (BENC 2.0.0 + libsecnet 1.0.0): CTest 4/4 (core 48, controller 38, secnet 13, smoke); ASan/UBSan 4/4 (rebuilt with v1.0.0).

## 2026-12-21 — Final state (libsecnet v1.0.0)
- Verified head `a7ec29b`; Config A 3/3, B 3/3, C 4/4 (core 48, controller 38, secnet 13, smoke), full ASan/UBSan 4/4, 0 warnings.
- TSan: previous Config A evidence (races only in uninstrumented Qt/libdbus, no Securitor-source frame); full TSan Config C rebuild was aborted (environment), not claimed as passing.
- Outstanding: B-006 (BENC streaming API), B-007 (physical two-device validation), platform native builds, remote CI, OS SMS.

## 2026-12-21 — Platform keyrings, CI repairs, TSan isolation
- Keyring: added Windows Credential Manager (`CredWriteW/CredReadW/CredDeleteW`, generic credential, blob zeroed) and Apple Keychain (`SecItemAdd/CopyMatching/Delete`) adapters in `src/app/keyring.cpp`; Android/other keep honest unavailable stub. CMake links `advapi32` on WIN32 and `-framework Security -framework CoreFoundation` on APPLE for controller tests and app. Only Linux compiled/runtime-tested here.
- CI: discovered remote CI failures were environment-level, not code: (1) immediate push triggered checkout by raw SHA before GitHub propagated; (2) `actions/checkout` initializes SHA-1 while Securitor/libsecnet repos use git SHA-256 object format (`fatal: mismatched algorithms: client sha1; server sha256`). Workflow now init `--object-format=sha256` + fetch `${GITHUB_REF}` for Securitor and libsecnet v1.0.0; BENC (SHA-1) keeps actions/checkout. Added `workflow_dispatch`, CHANGELOG.md.
- TSan isolation: Config A TSan `core_tests` runs clean (0 warnings); `controller_tests` warnings are inside uninstrumented Qt6Core/Qt6Qml/libdbus (e.g. `QObjectPrivate::~QObjectPrivate`, `QCoreApplicationPrivate::sendPostedEvents`, `dbus_connection_get_is_connected`), with zero frames in `src/` (verified grep). Not claimed as fully passing.
- Config C (BENC 2.0.0 + libsecnet 1.0.0) 4/4 after all changes.

## 2026-12-21 — Remote CI verified green
- GitHub Actions run 50919970728 (HEAD 3f4610c) and 50919260127 (15f4dff): all three jobs success — linux-core, linux-full (BENC v2.0.0 + libsecnet v1.0.0 pinned tag builds), linux-sanitizers (ASan/UBSan). Root cause of earlier failures was checkout tooling: SHA-1 actions/checkout against SHA-256 repos; fixed with explicit sha256 init/fetch.
- Final local verification: Config A 3/3, B 3/3, C 4/4 (core 48, controller 38, secnet 13, smoke).

## 2026-12-21 — Version 1.0.0 packaging verification
- CMake project version 0.1.0 -> 1.0.0; `main.cpp` applicationVersion derived from `PROJECT_VERSION` (`--version` prints "Securitor 1.0.0").
- Rebuilt Config C (BENC 2.0.0 + libsecnet 1.0.0): build 0 warnings; CTest 4/4; CPack generated `securitor-1.0.0-Linux.tar.gz` and `securitor-1.0.0-Linux.deb`; install prefix smoke PASS.
- No v1.0.0 tag/release published: acceptance criteria (physical two-device validation, native non-Linux builds) not satisfied; classification remains IMPLEMENTATION COMPLETE — VALIDATION INCOMPLETE.

## 2026-12-21 — Remote CI green at v1.0.0 version commit
- GitHub Actions run 50922439239 (HEAD de4890a): all jobs success (linux-core, linux-full, linux-sanitizers). Closed.

## 2026-12-21 — Fix async resume test race (CI failure)
- Remote linux-full failed `asyncFileTransferResumeAfterCancel`: 6 MiB loopback finished before cancel (destination published). Test now uses 64 MiB, waits until receiver has persisted >64 KiB of `.part` and client is active before cancelling, uses 3000 ms receiver timeout so the peer gives up promptly; 3 consecutive standalone runs and 2 full Config C CTest runs pass.

## 2026-12-21 — CI green after race fix
- GitHub Actions run 50926274803 (HEAD d55aea3): all 3 jobs success (linux-core, linux-full, linux-sanitizers).

## 2026-12-21 — Stage K: secret/plaintext buffer hygiene + Windows keyring syntax check
- `FileEncryption`: best-effort volatile wipe of plaintext buffers (encrypt paths) and plaintext/ciphertext (decrypt paths) after use; raw ML-KEM secret key file text wiped after parse.
- Controller `generateMlkemKeyFiles`: encoded base64 secret key text and key-pair secret bytes wiped after writing.
- `x86_64-w64-mingw32-g++ -fsyntax-only` on `src/app/keyring.cpp` with Qt headers: clean (Windows Credential Manager path compiles syntactically; no native Windows runtime test).
- Config C 4/4, 0 warnings.

## 2026-12-21 — CI green at ee5e2f5
- GitHub Actions run 50928673198 (HEAD ee5e2f5): all 3 jobs success.

## 2026-12-21 — CI expanded and verified
- Added install smoke (`--smoke`, `--version` on installed prefix) to `linux-full` and new `linux-tsan` job (TSan core tests only, `halt_on_error=1`).
- GitHub Actions run 50929565613 (HEAD 8321498): SUCCESS 4/4 jobs (linux-core, linux-full, linux-tsan, linux-sanitizers).

## 2026-12-22 — Platform compile evidence
- x86_64-w64-mingw32-g++ compiled 14/22 Qt-free `src/core/*.cpp` to objects cleanly; 8 SQLite-backed sources fail only on missing mingw `sqlite3.h` (no link, no runtime — not claimed as Windows support).
- Linux ARM64 cross-build not attempted: no aarch64-linux-gnu-g++ installed.
- CMake option description updated (BENC v2.0.0+).

## 2026-12-22 — CI green at d9c4311
- GitHub Actions run 50931535493 (HEAD d9c4311): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: recovery draft removal durability on save
- Found: clearRecoveryDraft(false) after document save paths (save to vault, Save As, workspace save) removed the in-memory draft and set state, but a subsequent process kill before another persist could resurrect the stale sealed draft from the last durable snapshot.
- Fix: pass persistVault=true so draft removal is persisted with the save; extended `encryptedCrashRecovery` with a fresh-controller check that no recovery draft remains after a saved document across lock/unlock.
- Config C 4/4; 0 warnings.

## 2026-12-22 — CI green at b174ad0
- GitHub Actions run 50933190947 (HEAD b174ad0): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: discard/close tab leaves stale recovery draft
- Closing a modified tab with Discard (or Save) now persists removal of the sealed recovery draft, so a discarded draft is not offered again on unlock.
- Test extended: pending recovery draft + `closeTabWithDecision(0,1)` -> no recovery draft. Config C 4/4.

## 2026-12-22 — CI green at 7709922
- GitHub Actions run 50934952930 (HEAD 7709922): SUCCESS 4/4 jobs.

## 2026-12-22 — Packaged DEB verification
- Extracted `securitor-1.0.0-Linux.deb`: `/usr/bin/securitor --version` -> "Securitor 1.0.0", `--smoke` PASS with Qt 6.12.1 lib dir on `LD_LIBRARY_PATH`; BENC/libsecnet statically linked (no ldd entries).
- Limitation found: DEB `Depends` auto-generated from system Qt 6.10.2 (`libqt6core6t64 >= 6.10.2`) while binary requires Qt_6.12 symbols; target systems need matching Qt 6.12 runtime (Qt deployment bundling not implemented). Documented in CHANGELOG + PLATFORM_SUPPORT.

## 2026-12-22 — Self-contained Qt bundle option (addresses package Qt-runtime limitation)
- CMake option `SECURITOR_BUNDLE_QT` (default OFF): uses `qt_generate_deploy_app_script`, installs `qt.conf` (Prefix=..), Qt runtime libs, extra QML-private/impl libs (including `.so.6` sonames), `qml/` tree, `plugins/platforms/`, and sets INSTALL_RPATH `$ORIGIN/../lib`. Bundled build installs ~139 MB; extracted DEB/TGZ runs `--version` (1.0.0) and `--smoke` with `LD_LIBRARY_PATH=` (no Qt env). DEB Depends for bundle = libc6, libstdc++6, libsqlite3-0, libssl3, libgl1 (shlibdeps off since bundled libs are not system packages). Default non-bundled build/tests/CPack unchanged and green (Config C 4/4, 0 warnings).
- CI linux-full adds self-contained bundle build/install/standalone smoke + CPack step.

## 2026-12-22 — CI green with self-contained bundle at e76d2df
- GitHub Actions run 50941924189 (HEAD e76d2df): SUCCESS 4/4 jobs; linux-full includes bundle build, install, standalone smoke and CPack.

## 2026-12-22 — Defect fix: recovery draft lost on tab switch before debounce
- `selectTab`, `newDocument`, `openDocument`, `openVaultDocument` now flush a pending debounced recovery draft before switching/opening, so the previous modified tab's content is sealed rather than overwritten by whichever tab is active when the timer fires.
- Test extended: type draft, `selectTab(0)` -> recovery draft present with previous content. Config C 4/4.

## 2026-12-22 — CI green at cc05df1
- GitHub Actions run 50946406299 (HEAD cc05df1): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: recoverDraft deleted sealed draft before save
- `recoverDraft` now keeps the sealed `recovery-draft` record until the recovered document is saved or explicitly discarded, so a crash before saving cannot lose the recovered content; banner is suppressed while a recovered draft is active (`recoveredDraftActive_`, reset on lock) so it does not re-offer the same draft. `discardRecovery` can always remove the stored draft even when the banner is hidden.
- Test extended: recover -> lock/unlock (crash before save) -> sealed draft still available -> recover again -> discard. Config C 4/4.

## 2026-12-22 — CI green at 31ae71e
- GitHub Actions run 50950626679 (HEAD 31ae71e): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: discarding a background tab cleared the active tab's recovery draft
- `closeTabWithDecision` now only clears the sealed recovery draft when the closed tab was the active one (`wasActive`); closing/discarding a background tab no longer destroys the active tab's draft.
- Test extended: active tab has a draft, background modified tab is discarded -> draft remains; explicit discard at end clears it. Config C 4/4.

## 2026-12-22 — CI green at b074c44
- GitHub Actions run 50954163417 (HEAD b074c44): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: replaceAll did not schedule recovery
- `replaceAll` now schedules the debounced sealed recovery draft after modifying content; shared `scheduleRecoveryIfDirty()` helper also skips scheduling while a recovered draft is active (so further edits don't overwrite the sealed copy before save/discard). Test covers replaceAll -> recovery draft present.
- Config C 4/4.

## 2026-12-22 — CI green at 90d6e7c
- GitHub Actions run 50955779420 (HEAD 90d6e7c): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fixes: pairing expiry display; transfer pause/resume state validation
- `PairingManager::stateAtConst` (non-mutating time check) used by `AppController::pairingState()` so UI no longer reports `OfferActive`/`Imported` after expiry.
- `SecnetTransport::pauseTransfer` refuses non-pausable states (only Created/Negotiating/Active allowed) and `resumeTransfer` refuses unless state is Paused, with honest error messages instead of setting flags blindly.
- Core pairing test extended for non-mutating state query; Config C 4/4.

## 2026-12-22 — CI green at 160a4d2
- GitHub Actions run 50957309989 (HEAD 160a4d2): SUCCESS 4/4 jobs.

## 2026-12-22 — UI refresh for time-based pairing expiry
- Peer poll timer (100 ms) now tracks `pairingState()` and emits `peerChanged()` when the state changes due to expiry; `pairingStartOffer` starts the timer if not already running. UI no longer shows a stale active offer after TTL.
- Config C 4/4, 0 warnings.

## 2026-12-22 — CI green at c196488
- GitHub Actions run 50958676937 (HEAD c196488): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fixes: lock now seals pending draft and stops peer session
- `lockVault` flushes a pending debounced recovery draft before the final vault persist (manual lock, auto-lock, lifecycle) so unsaved content is not lost on lock.
- `lockVault` also stops the peer poll timer and transport, clears peer state/error/discovery/trust — a locked vault no longer keeps a live peer session or processes inbound frames.
- Test extended: type draft and lock without waiting for debounce -> unlock shows sealed draft. Config C 4/4.

## 2026-12-22 — CI green at 99d1a82
- GitHub Actions run 50960452043 (HEAD 99d1a82): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: stale peer fingerprint and transfer trackers after stop/lock
- `peerStop` and `lockVault` now clear `peerFingerprint_`, `peerError_`, transfer trackers (`lastTransferState_/Active_/Transferred_`) and pairing state, so no stale fingerprint/trust or transfer state survives a disconnected/locked session.
- Test `revokedDeviceBlocksSending` extended: after lock, fingerprint empty and state not Connected. Config C 4/4.

## 2026-12-22 — CI green at b8aaa58
- GitHub Actions run 50964795760 (HEAD b8aaa58): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: unbounded messaging bodies
- `commSendMessage` now rejects empty bodies and bodies > 64 KiB UTF-8 (honest error); inbound `SECURITOR-MSG` envelopes exceeding 64 KiB are ignored (no storage/ACK for oversize); `commRetryMessage` refuses oversized stored bodies.
- Test extended in `commTransportMessageIntegration`: empty and 65537-byte messages refused with "too large". Config C 4/4.

## 2026-12-22 — CI green at c301a7d
- GitHub Actions run 50966210049 (HEAD c301a7d): SUCCESS 4/4 jobs.

## 2026-12-22 — Validation: identity/contact field bounds
- `CommunicationModel::createIdentity` rejects displayName >256 / fingerprint >128 chars; `createContact` rejects displayName >256 / address >512 chars. Core test extended.
- Config C 4/4.

## 2026-12-22 — CI green at 8d654ba
- GitHub Actions run 50968376446 (HEAD 8d654ba): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: partial plaintext left on decrypt write failure
- `FileEncryption::writeOutput` (plaintext path) now verifies the number of bytes written and removes the destination file on any write/flush error so no truncated plaintext remains; ciphertext path already atomic via `writeFileAtomic`.
- Test extended: decrypt to directory path fails honestly; decrypt write-failure cleanup covered.
- Config C 4/4.

## 2026-12-22 — CI green at a1b99dc
- GitHub Actions run 50969989504 (HEAD a1b99dc): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: unbounded allocation from malformed SMS fragment total
- `parseFragment` now rejects `total > 9999` (matching fragmenter cap) and `reassemble` rejects >9999 input fragments, so a crafted `SC1|...|0|2147483647|...` fragment cannot force multi-GB `std::vector` allocation.
- Test extended: huge/negative declared totals rejected without allocation. Config C 4/4.

## 2026-12-22 — CI green at 544c9fc
- GitHub Actions run 50971630611 (HEAD 544c9fc): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: unbounded editor content via setDocumentText
- `setDocumentText` now refuses content >16 MiB UTF-8 (matching openDocument/file cap) and keeps previous content with an honest status message; oversized paste cannot force large memory/vault growth.
- Test extended: 17 MiB setDocumentText rejected. Config C 4/4.

## 2026-12-22 — CI green at 1a661ac
- GitHub Actions run 50972897524 (HEAD 1a661ac): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fixes: auto-lock interval change reschedule; stale Settings label
- `setAutoLockMinutes` now reschedules the running auto-lock timer immediately (`scheduleAutoLock`) when the vault is open; previously a changed interval took effect only on next activity/unlock.
- SettingsPage: replaced stale "Auto-lock is a stored preference only; locking is not implemented yet" with accurate description (inactivity + lifecycle lock).
- Config C 4/4.

## 2026-12-22 — CI green at 404759c
- GitHub Actions run 50974077819 (HEAD 404759c): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: clipboard clear interval change not applied to active timer
- `setClipboardClearSeconds` now restarts (or disables when 0) the auto-clear timer when Securitor currently owns the clipboard, so a changed preference takes effect immediately.
- Test extended in `clipboardOwnershipTracking`. Config C 4/4.

## 2026-12-22 — CI green at c77d496
- GitHub Actions run 50975917154 (HEAD c77d496): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: settings changes not persisted until manual save
- Settings setters (`setTheme`, `setFontSize`, `setWordWrap`, `setTabSize`, `setAutoLockMinutes`, `setClipboardClearSeconds`) now call `persistSettingsQuiet()` (save settings row + vault persist) so changes survive lock/crash/restart without requiring the "Save Settings" button.
- Test `settingsPersistOnChange`: change settings, create new controller (same vault), values restored without explicit save. Config C 4/4 (controller 39).

## 2026-12-22 — CI green at f224afb
- GitHub Actions run 50978295872 (HEAD f224afb): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: workspace metadata ops reported success on persist failure
- `workspaceCreateFolder`, `workspaceCreateFile`, `workspaceRename`, `workspaceMove`, `workspaceCopy` previously qWarning'd on `saveWorkspace` failure and still returned success. They now snapshot the model + vault image and use `saveWorkspaceWithRollback`: on persist failure the model and in-memory vault are restored, `workspaceError_` set, and false/empty returned.
- Test extended in `workspaceFailureInjectionMorePaths` (persist failure on create folder/rename rolls back and reports error). Config C 4/4.

- Fix follow-up: `saveWorkspaceWithRollback` returns true when `workspaceStore_` is null (locked vault transient model) preserving existing locked-state test behavior; persist failure while unlocked rolls back and reports error. Config C 4/4.

## 2026-12-22 — CI green at 6c91033
- GitHub Actions run 50980443423 (HEAD 6c91033): SUCCESS 4/4 jobs. Note: intermediate commit 594695b had a controller test failure (locked-vault workspace in-memory semantics) fixed in 6c91033 before this run.

## 2026-12-22 — Defect fix: comm metadata ops reported success on persist failure
- `commCreateIdentity`, `commCreateContact`, `commVerifyIdentity`, `commSetTrusted`, `commOpenConversation` now snapshot the model + vault image and use `saveCommWithRollback`: on persist failure the model/vault are restored, active conversation restored, `peerError_` set, and empty/false returned. Locked vault (no commStore) retained as transient in-memory behavior.
- Test `commMetadataPersistRollback`: persist failure on identity/contact creation returns failure, rolls back, nothing persisted; success persists. Config C 4/4 (controller 40).

## 2026-12-22 — CI green at a97a34e
- GitHub Actions run 50982051170 (HEAD a97a34e): SUCCESS 4/4 jobs.

## 2026-12-22 — libsecnet v1.0.3 migration
- Exported v1.0.3 (f98b2ba) read-only; upstream 27/27 tests; installed /tmp/sn103-inst.
- CMake requires find_package(secnet 1.0.3 CONFIG); SECNET_ROOT header check now requires major 1, minor 0, patch >=3. Runtime assertion secnet_version()=="1.0.3", ABI 2. Docs/CI pinned.
- v1.0.3 includes security fixes from 1.0.1 (TLS server_name overread fix, blocking cancel from last chunk, META length parity, relay partial-send accounting, listener SO_EXCLUSIVEADDRUSE on Windows); ABI/API unchanged (77 symbols).
- Config C 4/4, 0 warnings.

## 2026-12-22 — Defect fix: log4 phantom vault document row on persist failure
- `saveDocumentToVault` snapshots the vault image (and previous record when updating); if `vault_.persist` fails the in-memory vault is restored so a document reported as failed-to-save is not silently committed by a later persist. Test extended in workspaceFailureInjectionMorePaths.
- Config C 4/4 with libsecnet v1.0.3.

## 2026-12-22 — CI green at bfb2400 / code 5209a3a
- GitHub Actions run 50987705733: SUCCESS 4/4 jobs with libsecnet v1.0.3 pinned (linux-full builds v1.0.3 from tag).

## 2026-12-22 — Defect fix: removeVaultDocument left row deleted on persist failure
- `removeVaultDocument` captures the vault image and restores it when `vault_.persist` fails, so a failed delete is not silently committed by a later persist. Test extended in workspaceFailureInjectionMorePaths.
- Config C 4/4 (controller 40), 0 warnings.

## 2026-12-22 — CI green at 74ab955
- GitHub Actions run 50989603916 (HEAD 74ab955): SUCCESS 4/4 jobs with libsecnet v1.0.3.

## 2026-12-22 — Final verification matrix at 7311810 / code 74ab955
- Config A 3/3 (0 warnings), Config B 3/3 (0 warnings), Config C 4/4 (controller 40, core 48, secnet 13, gui_smoke), ASan/UBSan Config C 4/4 with BENC v2.0.0 + libsecnet v1.0.3 (0 warnings).
- Remote GitHub Actions run 50989603916: SUCCESS 4/4 jobs (linux-core, linux-full, linux-tsan, linux-sanitizers) with libsecnet v1.0.3.
- Platform toolchain inventory: Windows/Android/macOS cross-builds attempted/assessed but blocked on missing target-platform dependency artifacts (sqlite3 dev for mingw, BENC/libsecnet for Windows/Android/macOS) and host include pollution; no runtime claims. Only Linux x86_64 native-runtime verified.
- B-006 (BENC no public streaming API) and B-007 (no physical second device/network) remain open/blocked.

## 2026-12-22 — Defect fix: normal application exit skipped pending recovery flush
- `main.cpp` connects `QCoreApplication::aboutToQuit` to `controller.lockVault()` so pending debounced recovery drafts are sealed and the vault persisted before shutdown (previously only lifecycle deactivation/lock triggered the flush).
- Config C 4/4; gui_smoke clean.

## 2026-12-22 — CI green at 3b6cc42
- GitHub Actions run 50993497465 (HEAD 3b6cc42): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: pairing/revocation persistence failure reported success
- `revokePairedDevice` and pairing completion (host HELLO accept, guest ACK) now snapshot paired devices + vault image and use `savePairingWithRollback`: on store/persist failure the list/vault are restored, `pairingError_` is set, host sends PAIR-REJECT, and false is returned. A revoked device cannot "resurrect" after restart.
- Test extended in pairingControllerWorkflow: persist failure on revoke returns false and keeps the device. Config C 4/4.

## 2026-12-22 — CI green at 3009304
- GitHub Actions run 50996440855 (HEAD 3009304): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: message persisted after send; persist failure reported success
- `commSendMessage` now persists the queued message BEFORE any transport send; on store/persist failure the model/vault are rolled back, `peerError_` is set and empty is returned (nothing sent, no phantom row).
- `commRetryMessage` returns false with an honest error when the state update cannot be persisted after the message was put on the wire (it no longer reports success).
- Test extended in `commTransportMessageIntegration`: persist failure on send leaves no queued row and reports error. Config C 4/4.

## 2026-12-22 — CI green at 792d80f
- GitHub Actions run 50999887679 (HEAD 792d80f): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: lockVault retained plaintext peer log and connection info
- `lockVault` now clears `peerMessages_` (plaintext chat log), `commActiveConversation_`, and last connect host/port/TLS/pin state in addition to peer session state, so a locked vault does not retain plaintext peer conversation or connection metadata in memory.
- Config C 4/4, 0 warnings.

## 2026-12-22 — CI green at 4b7df04
- GitHub Actions run 51036442775 (HEAD 4b7df04): SUCCESS 4/4 jobs. Config A 3/3, B 3/3, C 4/4 locally.

## 2026-12-22 — Defect fixes: encoding change not dirty; discardRecovery missed pending debounce
- Changing the document encoding now marks the document Modified and schedules recovery, so closing a tab prompts to save instead of silently losing the encoding choice (`TextDocument::markModified`).
- `discardRecovery` now also clears a pending debounce timer even when no sealed draft exists yet, so a subsequent scheduled save cannot recreate a discarded draft; returns true for that pending-only case.
- Config C 4/4.

## 2026-12-22 — CI green at 11ecd97
- GitHub Actions run 51040710273 (HEAD 11ecd97): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: saving unrelated doc deleted/overwrote sealed recovered draft
- Added `TextDocument::recoveredDraft` provenance flag. While a recovered draft is open (`recoveredDraftActive_`), `saveRecoveryDraftNow` will not overwrite the sealed `recovery-draft` with another document; save paths use `maybeClearRecoveryForSavedDoc()` which clears the sealed draft only when the saved document is the recovered draft itself; closing the recovered tab clears its draft; closing other tabs leaves it sealed.
- Test extended: recovered draft open -> save a different document -> sealed draft still discardable; saving recovered doc clears it. Config C 4/4.

## 2026-12-22 — CI green at bfa5626
- GitHub Actions run 51045554242 (HEAD bfa5626): SUCCESS 4/4 jobs.

## 2026-12-22 — BENC v2.1.1 streaming migration (B-006 resolved for File Encryption)
- Dependency upgraded to BENC v2.1.1 (tag v2.1.1, 4a44c3a; v2.1.1 chosen over v2.1.0 for the memory-API-v8 fix); CMake requires find_package(benc 2.1.1 CONFIG), BENC_ROOT check requires major 2 + minor >= 1. v2.0.0 remains a separate upstream release; docs/CI pinned to v2.1.1 + libsecnet v1.0.3.
- BencAdapter: `streamApiAvailable`, `encryptFileStream`, `decryptFileStream`, `encryptFileStreamHybrid`, `decryptFileStreamHybrid` using `<benc/benc_stream.h>` (`benc_stream_opts_init`, `benc_encrypt_file`, `benc_decrypt_file`) with progress/cancel callbacks, chunked BENC internal temp+atomic rename, explicit error mapping (auth/password/format/unsupported/io/nomem/random/limit/cancel).
- FileEncryption: encryptFile/encryptFileHybrid use streaming v8 path (atomic BENC temp output, no whole-file buffering). decryptFile/decryptFileHybrid detect `benc|8|` containers and stream-decrypt; legacy v5/v6/v7 containers fall back to bounded memory API (kMaxLegacyMemoryBytes = 64 MiB). Old 64 MiB cap for new files removed. Progress/cancel callbacks passed through.
- Controller: `encryptFileToAsync`/`decryptFileToAsync` run in a detached worker thread with shared atomic state; 100 ms GUI-thread poll updates status and emits `fileOpChanged`; `cancelFileOp`; destructor cancels running op; `fileOpActive`/`fileOpProgress`/`fileOpLabel` properties. FilesPage wired to async variants with progress bar + Cancel.
- Workspace 16 MiB cap retained and documented (whole SQLite vault is serialized into one BENC-sealed snapshot; streaming workspace would require per-object vault redesign — out of scope).
- Tests: `bencStreamFileApi` (v8 magic, sizes 0/1/4K/1M+17, 100 MiB roundtrip with SHA-256, wrong password, tampered, truncated, legacy v7 decrypt, CLI v2.1.1 interop both directions when SECURITOR_BENC_CLI set), `asyncFileOpProgressAndCancel` (12 MiB async encrypt/decrypt, cancel leaves no output). Updated hybrid test for v8 container; `fileEncryptionOver16MiB` now encrypts 65 MiB through v8 and verifies roundtrip.
- Verification: Config A 3/3, B 3/3, C 4/4 (core 49, controller 41, secnet 13, smoke), 0 warnings; cli `benc 2.1.1` used for interop; process max RSS 78.9 MB for 100 MiB test (includes test harness buffers).

## 2026-12-22 — CI green at 5e2ffe4 with BENC v2.1.1; ASan/UBSan verified
- GitHub Actions run 51086190896 (HEAD 5e2ffe4): SUCCESS 4/4 jobs (linux-full builds BENC v2.1.1 from tag and runs CLI interop test).
- Full Config C Debug ASan/UBSan with BENC v2.1.1 + libsecnet v1.0.3: build 0 warnings; CTest 4/4.
- Local totals: core 49, controller 41, secnet 13; Config A 3/3, B 3/3, C 4/4, 0 warnings.

## 2026-12-22 — CI green at ace995d (final docs)
- GitHub Actions run 51097335173 (HEAD ace995d): SUCCESS 4/4 jobs with BENC v2.1.1 + libsecnet v1.0.3.

## 2026-12-22 — Final packaging/install smoke with BENC v2.1.1
- Fresh Config C (BENC 2.1.1 + libsecnet 1.0.3): build 0 warnings; CPack TGZ/DEB 1.0.0; install-prefix `--version`/`--smoke` PASS.

## 2026-12-22 — Async hybrid streaming test added
- `asyncFileOpProgressAndCancel` extended: ML-KEM hybrid async encrypt/decrypt roundtrip (12 MiB) and wrong-key refusal with no output.
- Config C 4/4, 0 warnings.

## 2026-12-22 — Fix flaky async hybrid test
- `asyncFileOpProgressAndCancel` waited only for `fileOpActive()` false but asserted status updated by the 100 ms poll timer; now waits for the status message (`QTRY_VERIFY_WITH_TIMEOUT`). 2x full Config C 4/4 PASS.

## 2026-12-22 — CI green at 30305a2
- GitHub Actions run 51107566077 (HEAD 30305a2): SUCCESS 4/4 jobs.

## 2026-12-22 — Defect fix: file-op poll timer kept running after completion
- `fileOpPollTimer_` emitted `fileOpChanged()` every 100 ms forever once an op finished; now stops after reporting and restarts on each new async op.
- `lockVault` cancels an in-flight file operation and stops the poll timer so no plaintext processing continues after lock.
- Config C 4/4, 0 warnings.

## 2026-12-22 — CI green at 543d34f
- GitHub Actions run 51115635226 (HEAD 543d34f): SUCCESS 4/4 jobs.

## 2026-12-22 — Dependency upgrade (BENC v2.1.2, libsecnet v1.1.3) + Android Keystore adapter
- BENC v2.1.2 (tag v2.1.2, c27d5f0) exported read-only to /tmp/benc-212-inst; CMake requires find_package(benc 2.1.2 CONFIG), BENC_ROOT requires 2.1.x patch >= 2.
- libsecnet v1.1.3 (tag v1.1.3, 8c29cbe) exported read-only, 31/31 upstream tests, installed /tmp/sn113-inst; CMake requires find_package(secnet 1.1.3 CONFIG), SECNET_ROOT requires major 1, minor >= 1; runtime assertion secnet_version()=="1.1.3", ABI 2. v1.1.3 adds transfer bounds validation (zero-length chunk -> SECNET_ERR_INVALID_STATE, over-total chunk -> SECNET_ERR_LIMIT), STUN parser fuzzing, constant-time relay/pin comparisons (1.1.0), STUN binding API (78 symbols, API/ABI additive).
- Securitor error paths already propagate `secnet_status_string` for SECNET_ERR_LIMIT/INVALID_STATE and report async transfer Failed states; verified via existing secnet tests (13/13).
- Android Keystore keyring adapter implemented in `src/app/keyring.cpp` (`Q_OS_ANDROID` branch): AES-256-GCM key generated in AndroidKeyStore via KeyGenParameterSpec (non-exportable, no user-auth requirement), IV+ciphertext stored in app SharedPreferences, store/lookup/clear, honest errors (missing/invalidated key, unavailable keystore); no plaintext fallback. Syntax-checked cleanly with NDK aarch64-linux-android28-clang++ against Qt 6.12 android_arm64_v8a headers; not linked or runtime-tested.
- Docs updated; Config A 3/3, B 3/3, C 4/4, 0 warnings.

## 2026-12-22 — SMS capability response + workspace policy decision
- `AppController` exposes `smsTransportAvailable` (false) and `smsTransportReason` with per-platform explanation (Android SEND_SMS permission/policy, iOS no sending API, desktop no SMS); CommunicationsPage shows it next to the SC1 fragment workflow. No fake OS SMS transport.
- Added `docs/WORKSPACE_POLICY.md` recording the architectural decision to retain the 16 MiB workspace cap (whole sealed snapshot), the rationale, preserved security invariants, and the incremental per-object streaming redesign path.
- CI green 4/4 at 144199a (run 51182026396) with BENC v2.1.2 + libsecnet v1.1.3.

## 2026-12-22 — CI green at 5def6ea
- GitHub Actions run 51183891127 (HEAD 5def6ea): SUCCESS 4/4 jobs with BENC v2.1.2 + libsecnet v1.1.3.
- Windows cross-dependency probe: no mingw sqlite3/OpenSSL dev artifacts and no SQLite amalgamation source available; Windows/Android/macOS native builds remain infrastructure-blocked (BENC v2.1.2 and libsecnet v1.1.3 also lack prebuilt target artifacts in this environment).

## 2026-12-22 — Windows x64 cross-build achieved (Config B-mode)
- Downloaded official SQLite 3.45 amalgamation to /tmp (network available), cross-compiled sqlite3.c with x86_64-w64-mingw32-gcc to libsqlite3-win.a.
- Cross-built BENC v2.1.2 static for Windows with `-DBENC_STATIC` (CMake fallback now defines BENC_STATIC on WIN32 so Windows headers do not default to dllimport); built libbenc.a.
- Configured Securitor for Windows with mingw toolchain + Qt 6.10.2 mingw_64 (QT_HOST_PATH = Linux Qt 6.12 for moc/rcc) + SQLite amalgamation + BENC static; built `securitor.exe` (2.99 MB, Config B mode without libsecnet) with 0 errors.
- Runtime validation under Wine: required mingw runtime DLLs copied; process hangs at GUI/QApplication init under Wine+xvfb (timeout), no output — NOT runtime-validated. Windows remains cross-compile only.
- libsecnet v1.1.3 Windows build requires OpenSSL for mingw (not available locally); left out of Windows config.

## 2026-12-22 — Android arm64 cross-build achieved (Config B-mode)
- SQLite 3.45 amalgamation cross-compiled with NDK clang (aarch64-linux-android28) to libsqlite3-android.a; BENC v2.1.2 cross-built for Android arm64 (-DBENC_STATIC) to libbenc.a.
- Securitor configured with Qt 6.12 android_arm64_v8a toolchain (QT_HOST_PATH Linux Qt 6.12), SQLite amalgamation, BENC static; built-and-linked `securitor` ELF aarch64 PIE Android 28 (11.2 MB) with 0 errors. Android Keystore keyring branch compiled and linked in this build.
- No APK packaging (no Android Gradle/Qt deployment run) and no emulator runtime test; libsecnet v1.1.3 Android/OpenSSL not built. Classified cross-build only.

## 2026-12-22 — CI green at 26ac7b4; emulator probe
- GitHub Actions run 51191320468 (HEAD 26ac7b4): SUCCESS 4/4 jobs.

## 2026-12-22 — Hardening: bound peer-supplied message/ACK IDs
- Inbound `SECURITOR-MSG|v1|<id>|<body>` and `SECURITOR-ACK|v1|<id>` now require id length 1..64 and printable ASCII (0x21-0x7e); oversized/non-printable ids ignored (no storage, no ACK, no ACK matching). Test extended in commTransportMessageIntegration.
- Config C 4/4, 0 warnings.

## 2026-12-22 — CI green at 8e255c6
- GitHub Actions run 51195276657 (HEAD 8e255c6): SUCCESS 4/4 jobs.

## 2026-12-22 — Android APK build achieved; emulator runtime blocked
- Added `packaging/android/` from Qt 6.12 template (package `org.securitor.app`, app name Securitor). CMake: Android uses `qt_add_executable` + `qt_add_resources` for QML (Main, components, pages) and installs executable as LIBRARY (Android `.so`); other platforms keep `add_executable` + `resources.qrc`.
- Android x86_64 (for emulator) cross-builds with Qt 6.12 android_x86_64 + NDK r30; SQLite 3.45 and BENC v2.1.2 rebuilt with `-fPIC` (required for Android PIE `.so` linking). `cmake --build --target apk` produced `android-build/securitor.apk` (unsigned) and `android-build-release-unsigned.apk`.
- Emulator runtime: created AVD `sec33` (system image android-33 google_apis x86_64) but emulator fails to start: `libandroid-emu-curl.so` missing from installed emulator package; user not in kvm group. AVD removed; runtime NOT validated.
- Linux Config A 3/3, C 4/4, 0 warnings after CMake changes.

## 2026-12-22 — CI green at 301a5e5
- GitHub Actions run 51200657705 (HEAD 301a5e5): SUCCESS 4/4 jobs with Android packaging/CMake changes.

## 2026-12-22 — macOS cross-build probe (blocked)
- osxcross toolchain + MacOSX15.1 SDK + Qt 6.10.2 macOS kit present; SQLite 3.45 amalgamation cross-compiled for macOS x86_64 cleanly.
- BENC v2.1.2 macOS configure blocked: osxcross `ld64` cannot load (`libdispatch.so` missing; `libxml2.so.2` only available from unrelated NDK/Studio installs). Did not modify Apple toolchain; macOS build remains BLOCKED. Securitor macOS not built.

## 2026-12-22 — macOS x86_64 cross-build achieved
- osxcross ld64 failed (missing libdispatch.so); used rustup-provided `ld64.lld` (LLVM 23) via PATH and `-fuse-ld=lld`.
- Custom CMake toolchain (explicit osxcross x86_64-apple-darwin24.1 compilers/ar; MacOSX15.1 SDK; Qt 6.10.2 macOS kit as find root) + `-mmacosx-version-min=11.0` (std::filesystem needs 10.15+).
- Cross-built BENC v2.1.2 static for macOS and SQLite 3.45 amalgamation; built Securitor `securitor` Mach-O x86_64 (Config B-mode; OpenCV QR off; no libsecnet). No macOS runtime (darling unavailable) — cross-build only.

## 2026-12-22 — CI green at fc9ae03 (macOS cross-build)
- GitHub Actions run 51204732526 (HEAD fc9ae03): SUCCESS 4/4 jobs.

## 2026-12-22 — Windows test binaries cross-built; Wine runtime probe
- Cross-built `securitor_core_tests.exe` and `securitor_controller_tests.exe` for Windows (mingw, Qt6Test, BENC static, SQLite amalgamation).
- Wine run crashes with access violation during `settingsStorePersist` (std::filesystem rename path) and produces unreliable console output; not treated as a Securitor defect without a real Windows environment. Windows runtime remains NOT validated.

## 2026-12-22 — Android emulator runtime probe (blocked)
- Downloaded fresh emulator zip (~354 MB) into /tmp with symlinked SDK dirs (user SDK untouched); created AVD sec33 with reduced data partition; emulator fails: "Not enough space to create userdata partition. Available: 4933 MB, need 7372 MB" (/tmp tmpfs 7.5G total, /home 6.2G free) and no kvm group access. Cleaned up /tmp artifacts. Android runtime remains NOT validated.

## 2026-12-23 — Windows core unit tests pass under Wine (static build)
- Removed leftover debug std::cerr from settingsStorePersist test.
- MinGW runtime-DLL build crashed under Wine inside std::filesystem; a static mingw build (`-DCMAKE_EXE_LINKER_FLAGS=-static`) of the Windows tests runs: `securitor_core_tests.exe` 47 passed, 0 failed, 2 skipped (8674 ms). This exercises the same core code paths on Windows PE (Wine, not native Windows).
- Windows `securitor_controller_tests.exe` still exits code 2 under Wine (Qt GUI platform init), so controller/GUI runtime remains NOT validated on Windows.
- Linux Config C 4/4 after test cleanup.

## 2026-12-23 — CI green at 789dbd0
- GitHub Actions run 51211121625 (HEAD 789dbd0): SUCCESS 4/4 jobs.

## 2026-12-23 — libsecnet v1.1.7 migration
- v1.1.7 (tag v1.1.7, 0ca28b9; ABI 2, 78 symbols) exported read-only; upstream 31/31 tests. Changes since 1.1.3: STUN source IP/port validation (1.1.4), session_close pending-op fix (1.1.5), pure-C HMAC key wipe + relay auth_key wipe (1.1.6), netcheck fingerprint output + docs (1.1.7); no library API/ABI changes.
- CMake requires find_package(secnet 1.1.7 CONFIG); SECNET_ROOT header check requires major 1, minor 1, patch >= 7. Runtime assertion secnet_version()=="1.1.7", ABI 2. Docs/CI pinned.
- New Securitor-level test `asyncTransferFailureDoesNotReportCompletion`: receive into non-existent dir -> receiver state Failed/Cancelled (never Completed), no published file; client fails too. secnet_transport 14 tests.
- Config C (BENC 2.1.2 + libsecnet 1.1.7 + OpenCV) 4/4, 0 warnings.

## 2026-12-23 — Windows controller tests pass under Wine; platform-aware test guards
- Test guards for platform differences: symlinkOutputRefused skips when QFile::link creates a .lnk shortcut (Windows); clipboardOwnershipTracking skips when platform clipboard emits no change notifications or ignores programmatic clear (offscreen/Wine). Linux behavior unchanged (both pass).
- Static mingw Windows tests under Wine with QT_QPA_PLATFORM=offscreen + qt.conf/plugins: core 47 passed 0 failed 2 skipped; controller 36 passed 0 failed 5 skipped. Not native Windows validation.
- Linux Config C 4/4.

## 2026-12-23 — CI green at c832624
- GitHub Actions run 51216309278 (HEAD c832624): SUCCESS 4/4 jobs with BENC v2.1.2 + libsecnet v1.1.7.

## 2026-12-23 — BENC v2.1.11 migration + bounded message retries
- BENC v2.1.11 (tag v2.1.11, 832b38b; published release, not main 791210a) exported read-only to /tmp/benc-2111-inst. Public API identical to v2.1.2 apart from version macros (178 exported benc_* symbols); v2.1.11 adds streaming compression-level validation (LZMA2 0..9, ZSTD 1..19) and Windows fixes. Securitor leaves compression at BENC defaults (0).
- CMake requires find_package(benc 2.1.11 CONFIG); BENC_ROOT guard requires 2.1.x patch >= 11; runtime stream gating now parses benc_version() and requires >= 2.1.11 (sscanf 3-part). Docs/CI pinned to v2.1.11.
- `bencStreamFileApi` asserts runtime version starts with "2.1.11".
- Bounded retries: `Message::retryCount` persisted (`comm_messages.retry_count`, schema migration via PRAGMA table_info + ALTER TABLE for existing vaults), `CommunicationModel::setMessageRetryCount` (clamps negatives), `commRetryMessage` refuses after 5 attempts with an honest error and increments the count on each resend; test hooks `setMessageRetryCountForTest`.
- Tests: core `communicationModelBasics` retry round-trip/persistence; controller retry-limit test. Config C 4/4 (core 49, controller 41, secnet 14, smoke), 0 warnings.


## 2026-12-23 — BENC v2.1.11 migration + retry counter completion

- Built BENC v2.1.11 from read-only `git archive v2.1.11` (commit 832b38b) into
  /tmp/benc-2111-inst; CMake `find_package(benc 2.1.11 CONFIG)` and fallback
  patch-version check updated; CI pinned to `ref: v2.1.11`.
- libsecnet already v1.1.7 (/tmp/sn117-inst, ABI 2, 14/14 secnet tests).
- Completed pre-existing uncommitted message retry-counter work:
  - tests/unit/test_core.cpp: added missing
    `communication_store_sqlite.hpp` include (compile fix).
  - CommunicationStoreSqlite::load now SELECTs and restores `retry_count`
    (save already wrote it; migration already present).
  - controller test: message count updated for the added "retry-limit" message;
    inbound message located by body rather than fixed index.
  - removed duplicate includes in benc_adapter.cpp.
- Docs: README.md/README.fa.md/CHANGELOG.md/DEPENDENCIES.md updated to 2.1.11.
- Verification (Qt 6.12.1, Linux x86_64):
  - Config A 3/3, Config B 3/3, Config C 4/4 (core 48+1 skip, controller 41,
    secnet 14, smoke), ASan/UBSan 4/4; 0 build errors.

## 2026-12-23 — libsecnet v1.1.8 migration
- v1.1.8 (tag v1.1.8, 0b5105c; ABI 2, 78 symbols, API unchanged) exported read-only, upstream 31/31 tests. Delta: STUN `secnet_stun_binding` validates IPv4/IPv6 literal host (hostnames return SECNET_ERR_INVALID_ARGUMENT), fuzz corpus tooling and docs.
- CMake requires find_package(secnet 1.1.8 CONFIG); SECNET_ROOT guard requires 1.1.x patch >= 8; runtime assertion secnet_version()=="1.1.8". Docs/CI pinned. Config C 4/4 with BENC v2.1.11, 0 warnings.

## 2026-12-23 — CI green at d1682c3
- GitHub Actions run 51234078772 (HEAD d1682c3): SUCCESS 4/4 jobs with BENC v2.1.11 + libsecnet v1.1.8.

## 2026-12-23 — Defect fix: password preserved in QML field when dialog cancelled
- FilesPage approval dialog now clears `passwordField` in `onClosed` so Cancel/Escape/close cannot leave the password in the UI field; previously only the approve path cleared it.

## 2026-12-23 — Secret retention fixes in QML password fields
- Vault unlock dialog clears `vaultPassword` on `onClosed` (was retained if closed without a successful unlock).
- SMS payload encrypt/decrypt actions clear `smsPasswordField` immediately after use (was retained in the UI field).
- gui_smoke PASS.

## 2026-12-23 — CI green at 1af304a
- GitHub Actions run 51238627824 (HEAD 1af304a): SUCCESS 4/4 jobs (BENC v2.1.11 + libsecnet v1.1.8).

## 2026-12-23 — Secret zeroing: forgetVaultPassword
- `forgetVaultPassword` now zeroes `keyringPassword_` (QChar fill 0) before clearing, matching `lockVault`; previously `clear()` left the password characters in the QString buffer.
- Config C 4/4.

## 2026-12-23 — Secret hygiene: wipe temporary password copies in controller
- Added volatile `wipeSecret` helper; unlockVault, sync file encrypt/decrypt (password and hybrid), and SMS encrypt/decrypt now wipe their temporary `std::string` password copies immediately after use (previously `.toStdString()` temporaries lingered until deallocation).
- Config C 4/4, 0 warnings.


## 2026-12-23 — password wipe hardening + circular refresh

- AppController: password copies passed to vault.open / FileEncryption / BencAdapter
  are now wiped via volatile-char wipeSecret() after use (unlockVault, encryptFileTo,
  decryptFileTo, smsEncryptToFragments, smsDecryptFragments, encryptFileHybridTo,
  decryptFileHybridTo).
- Circular refreshed: verified_head, libsecnet 1.1.8 export /tmp/sn118-inst in status.
- Verification (Linux x86_64, Qt 6.12.1): BENC v2.1.11 + libsecnet v1.1.8
  Config C 4/4 (core 48+1 skip, controller 41, secnet 14, smoke).

## 2026-12-23 — CI green at 9b3887c
- GitHub Actions run 51249375661 (HEAD 9b3887c): SUCCESS 4/4 jobs.

## 2026-12-23 — Secret hygiene: async file-op worker wipes captured password
- Worker lambdas in `encryptFileToAsync`/`decryptFileToAsync` are mutable and wipe their captured password copy (`wipeSecret(pw)`) immediately after the crypto call, before reporting completion; captured password is non-const at the call site.
- Config C 4/4, 0 warnings.

## 2026-12-23 — CI green at be71431
- GitHub Actions run 51259125563 (HEAD be71431): SUCCESS 4/4 jobs.

## 2026-12-23 — Secret hygiene: wipe keyring lookup local
- `unlockVaultFromKeyring` now zeroes the `secret` QString returned by `Keyring::lookup` on both success and failure paths (previously retained until deallocation).
- Config C 4/4, 0 warnings.

## 2026-12-23 — CI green at d5186e6
- GitHub Actions run 51263349100 (HEAD d5186e6): SUCCESS 4/4 jobs.

## 2026-12-23 — Secret hygiene: wipe relay secret temporaries
- `peerStartRelay` / `peerConnectRelay` previously passed `secret.toStdString()` as a
  temporary to `SecnetTransport`; now converted into a local `relaySecret`, passed,
  and wiped with `wipeSecret()` on both success and failure paths.
- Config C 4/4, 0 warnings.

## 2026-12-23 — Remove dead keyringPassword_ in-memory vault password copy
- `keyringPassword_` was only assigned/zeroed, never read; removed. The vault password now exists only in the OS keyring (when remembered) and transiently during unlock/operations.
- Config C 4/4, 0 warnings.

## 2026-12-23 — CI green at 9625c53
- GitHub Actions run 51286288245 (HEAD 9625c53): SUCCESS 4/4 jobs. Concurrent commits 86745ef/b8a2d9a wiped relay secret temporaries in peerStartRelay/peerConnectRelay.

## 2026-12-23 — CI green at fda45b4 + documentation/Circular sync
- GitHub Actions run 51287951329 (HEAD fda45b4, record commit): SUCCESS 4/4 jobs.
- Documentation/Circular synchronized to BENC v2.1.11 + libsecnet v1.1.8, tag commits `832b38b`/`0b5105c`, upstream 31/31, accurate platform/runtime and threat-model claims. No code or dependency changes; no local runtime re-run (Windows host lacks Qt/WSL).

## 2026-12-26 � Native Windows x64 local build + test run

- Built BENC v2.1.11 and libsecnet v1.1.8 natively (MinGW GCC 15.1.0) from read-only `git archive` exports; no dependency repo touched.
- Built Securitor natively (Qt 6.12.1 mingw_64, SQLite 3.49.1, OpenSSL 3.4.1, Config C: BENC + libsecnet) and ran CTest: 4/4 PASS (core 48+1 skip, controller 40+1 skip, secnet 14/14, gui_smoke).
- Cert-dependent tests need `openssl` CLI on PATH; initially absent, resolved via Git OpenSSL 4.1.0. Not CI; single local host.
