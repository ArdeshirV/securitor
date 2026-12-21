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
- [COMPLETED] T-009 Persistence/database foundation: SQLite abstraction (`Database`, `Statement`) with RAII, WAL mode, transactions; `SettingsStoreSqlite` and `RecentFilesStoreSqlite`; TSV→SQLite migration; null-error and SQL-error handling fixed (F-006).
- [COMPLETED] F-007 SQLite linkage via `SQLite::SQLite3` PUBLIC on `securitor_core` (unconditional).
- [COMPLETED] F-001 Default build without BENC restored via `SECURITOR_HAVE_BENC` guards; no-BENC build PASS, BENC build PASS.
- [COMPLETED] F-002 RTF save keeps editor text plain (RTF generated only for disk; state/line-ending preserved).
- [COMPLETED] F-003 RTF destination groups (fonttbl/colortbl/stylesheet/info/*) skipped; nested groups; escaped braces/backslashes; `\ucN` fallback preserved.
- [COMPLETED] F-004 Find Next/Previous advance from current match/cursor; consecutive navigation verified.
- [COMPLETED] F-005 `findAll()` zero-length regex progress (UTF-8 boundary aware); no infinite loop.
- [COMPLETED] F-008 Closing modified tabs requires Save/Discard/Cancel; close resets cursor/search state and emits signals.
- [COMPLETED] BENC adapter cleanup: guarded implementation, runtime version from `benc_version()`, no hardcoded version claim, no unused opts/const_cast/includes.
- [COMPLETED] T-009a Multi-document tab session in core (`DocumentSession`) + QML tabs (core_unit + gui_smoke PASS).
- [COMPLETED] T-009b SQLite integration into AppController (migration from TSV to SQLite, TSV→SQLite migration for recent files and settings).
- [COMPLETED] T-010 Workspace domain model (`WorkspaceModel`) + controller wiring and `WorkspacePage` UI: browse/create folder/file/rename/delete/move/copy/search/sort/breadcrumb/size; persisted inside the encrypted vault (BENC-sealed workspace_nodes/workspace_content).
- [COMPLETED] T-011 Recent files list (no secrets/plaintext; serialization/pin/search/remove PASS).
- [COMPLETED] T-012 Logging/error foundation (`core::Logger`, line-sanitized, level-filtered, init in app; logger unit test PASS). Error handling via DocumentState + status messages.

## Milestone 4 — BENC Integration
- [COMPLETED] T-013 BENC adapter migrated to BENC v2.0.0: FIPS 203 ML-KEM-512/768/1024 keygen + hybrid encrypt/decrypt, key file parse/encode, container v7 functional probe, legacy Kyber v5/v6 rejected with clear unsupported-format error (`d2c798a`; `bencMlkemHybridRoundTrip`). User-facing PQ key-file workflow (controller/UI) done: `generateMlkemKeyFiles`, `encryptFileHybridTo`/`decryptFileHybridTo`, `FileEncryption::encryptFileHybrid/decryptFileHybrid`, `FilesPage` PQ keygen + hybrid controls; test `mlkemKeyFileHybridWorkflow` (T-031).
- [PARTIAL] T-014 File encryption/decryption (`FileEncryption`: overwrite refusal, symlink refusal, atomic ciphertext with owner-only perms, direct plaintext write) active with BENC v2.0.0 (container v7). Whole-file in-memory; 64 MiB cap; streaming/progress/cancellation blocked by B-006.
- [COMPLETED] T-015 Explicit approval workflow: `fileCryptoPreflight` + QML confirmation dialog (input/output/plaintext/overwrite); executes via BENC v2.0.0.

## Milestone 5 — Encrypted Workspace
- [COMPLETED] T-016 Encrypted workspace: vault hierarchy + per-file BENC-sealed content (import/open/save/delete), survives lock/unlock; 16 MiB in-memory cap documented (BENC has no streaming API).
  + [COMPLETED] T-016a Workspace metadata+content atomic transactions (saveWithContent/removeWithContent) with failure-injection rollback tests (`97276c6`, `9a3f597`): persist failure, BENC seal/unseal failure (simulated corrupt container), mid-transaction SQLite failure, recursive-delete rollback, honest delete failure reporting. Lock-during-save not reachable (all workspace ops run synchronously on the main thread; auto-lock timer cannot interleave).
- [COMPLETED] T-017 Workspace metadata privacy: opaque IDs in model; all workspace node metadata and content stored inside the BENC-sealed vault snapshot (owner-only permissions).

## Milestone 6 — Document Editor
- [PARTIAL] T-018 Document editor: TXT/Markdown/RTF open/save, multi-tab, Markdown preview, line-ending preservation, line-number gutter, tab size, wrap, font size/theme, cursor line/column, Ctrl+S/Ctrl+F shortcuts, undo/redo buttons, binary-file rejection; RTF save-state/destination parsing fixed (F-002/F-003). Encoding selection and advanced RTF formatting pending.
- [COMPLETED] T-019 Search/replace UI with flags; go-to-line, line-number gutter, cursor tracking; current-match highlighting; find-wrap; multi-match finding (`findAll`/`findAllMatches`); Find Next/Previous advance from current match (F-004); zero-length regex termination (F-005).
- [COMPLETED] T-020 Documents saved to vault (`saveDocumentToVault`, `openVaultDocument`, `removeVaultDocument`) and workspace file save/open encrypted; explicit save, encrypted crash recovery of unsaved drafts inside the sealed vault (`recovery-draft`, debounced; recover/discard banner; no plaintext temp files; test `encryptedCrashRecovery`).

## Milestone 7 — libsecnet Integration
- [COMPLETED] T-021 libsecnet adapter: `SecnetAdapter::status()` reports linked capabilities; `SecnetTransport` implements real libsecnet usage (context lifecycle, TLS 1.3, session, framed messages, framed file transfer) on a worker thread with UI-thread event queue. Loopback verified.
- [PARTIAL] T-022 TLS/session/transport integration: loopback TLS 1.3 verified (connect/listen/session/message/file), LAN discovery wired (loopback verified), relay wired (loopback TLS-over-relay verified). Real LAN/WAN not verified.

## Milestone 8-9 — Communication Core, P2P and File Transfer
- [PARTIAL] T-023 Communication core: `CommunicationModel` wired into `AppController` + CommunicationsPage; identities/contacts/conversations and message bodies persisted inside the encrypted vault (BENC-sealed); transport messaging integrated (`handleInboundPeerMessage` persists inbound frames into active conversation; `commSendMessage` sends via transport when Connected, stays Queued offline, Failed on transport error; never reports false delivery). Test `commTransportMessageIntegration` + `liveTransportMessagingLoopback` (real two-controller TLS loopback: client Sent, server Delivered persisted, restore after lock/unlock). `commRetryMessage` resends Failed/Queued/Sending outgoing messages over a connected session (honest refusal offline/already-delivered/in-flight/unknown); envelope `SECURITOR-MSG|v1|<id>|<body>` + `SECURITOR-ACK|v1|<id>`; Delivered only on peer ACK; duplicate envelopes deduplicated by stable id; CommunicationsPage shows message state and Retry button.
- [PARTIAL] T-024 P2P: loopback TLS session + messaging + file transfer verified; peer fingerprint shown + verification workflow + reconnect; LAN discovery + relay wired (loopback verified); secure QR pairing state machine + one-time token exchange over TLS + paired-device vault persistence/revoke + OpenCV QR image encode/decode (`pairingStateMachine`, `qrCodeRoundTrip`, `pairingControllerWorkflow`); LAN/WAN NOT TESTED.
- [PARTIAL] T-025 SMS payload layer: Qt-free `SmsPayload` fragmentation/reassembly (SC1 header, sequence, CRC32, duplicate/missing/corruption detection) + tests; controller/UI `.bct` (BENC text container) encrypt-to-fragments + reassemble/decrypt (`smsBctPayloadWorkflow`). OS SMS transport bridge NOT_IMPLEMENTED (DEFERRED: platform SMS APIs/permissions).

## Milestone 10 — Mobile Integration
- [NOT_STARTED] T-026 Android adapter: Keystore, file access, clipboard, notifications, lifecycle, permissions.
- [NOT_STARTED] T-027 iOS adapter: Keychain, document picker, share sheets, clipboard, notifications.

## Milestone 11 — Security and Reliability
- [PARTIAL] T-028 Threat review: owner-only file permissions for vault/containers/settings/logs (`atomicWriteAndLogPermissions`), logging secret audit (no secrets/plaintext in logs), password/keyring/clipboard buffer zeroing on close/lock/forget, legacy plaintext sidecar removal. Remaining: formal threat model doc, fuzzing/sanitizer pass, concurrency audit.
- [PARTIAL] T-029 Vault lock/unlock, Linux keyring, C++ auto-lock (inactivity + lifecycle), safe clipboard clear guard + clipboard ownership tracking (Qt `QClipboard::changed` releases ownership and cancels auto-clear on any external change; editor Ctrl+C/Ctrl+X route through `copySecureText`; test `clipboardOwnershipTracking`) done; platform-specific clipboard/notification adapters pending.

## Milestone 12 — Cross-Platform Release Preparation
- [PARTIAL] T-030 Packaging: Linux desktop entry/icon + CPack TGZ/DEB verified locally; Windows/Android/macOS/iOS packaging and release docs pending.