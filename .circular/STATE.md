# State

- Version: 0.1.0 (unreleased)
- Branch: main
- Stage: Milestone 1/2 foundation complete, Milestone 6 in progress.
- Implemented (source): cursor line/column tracking, `WorkspaceModel` (Qt-free workspace hierarchy domain model; no persistence yet), go-to-line (core lineStartOffset + UI), line-number gutter, line-ending detection/preservation on edit/save (LF/CRLF/CR), `MarkdownRenderer` (safe HTML preview) + editor preview toggle, `core::Logger` (level-filtered, sanitized lines, init/shutdown in app), CI workflow + CMakePresets, multi-document tab session (`DocumentSession`), Qt-free core (`Settings` + atomic persistence, `DocumentSearch`, `TextDocument`, `RecentFiles`, `Database`, `Statement`), `BencAdapter` WITH REAL BENC v1.10.0 integration (encryptMemory/decryptMemory, encryptString/decryptString, containerInfo), optional `SecnetAdapter`, `FileStore`, Qt Quick/QML application shell with 6 pages (Workspace, Editor, Files, Communications, Settings, About), desktop sidebar + compact mobile top nav, `--smoke` mode.
- SQLite foundation: `SettingsStoreSqlite`, `RecentFilesStoreSqlite` implemented and unit-tested; TSV→SQLite migration for recent files and settings integrated into `AppController`.
- Search/replace: `findAll()` core function, `findAllMatches()` Q_INVOKABLE, `searchWrap` property, QML multi-match highlighting via `editor.select()` for current match, Wrap checkbox in UI.
- RTF: `RtfConverter` with proper UTF-8 handling in `toRtf()` (decodes codepoints correctly, handles incomplete/invalid sequences).
- BENC v1.10.0 integrated: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info` all verified working. Memory encrypt/decrypt round-trip tested with wrong-password rejection.
- Verified (Linux): CMake configure + build with Qt 6.12.1 PASS (with BENC_ROOT linked); CTest 2/2 PASS (`core_unit` [34 cases incl. BENC round-trip, workspace model, cursor, RTF, findAll], `gui_smoke` offscreen).
- NOT_TESTED: GitHub Actions CI run, interactive GUI behavior beyond offscreen smoke, Windows/macOS/Android/iOS, file dialogs; libsecnet adapter only reports status (no runtime TCP use yet).
- BLOCKED: libsecnet advanced networking (B-002 PARTIAL - TLS/peer available, discovery/transfer pending). B-001 RESOLVED.
- Next: workspace persistence foundation (T-010), security hardening (Milestone 11), packaging (Milestone 12).