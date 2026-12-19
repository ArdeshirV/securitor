# State

- Version: 0.1.0 (unreleased)
- Branch: main
- Stage: Milestone 1/2 foundation in progress.
- Implemented (source): cursor line/column tracking, `WorkspaceModel` (Qt-free workspace hierarchy domain model; no persistence yet), go-to-line (core lineStartOffset + UI), line-number gutter, line-ending detection/preservation on edit/save (LF/CRLF/CR), `MarkdownRenderer` (safe HTML preview) + editor preview toggle, `core::Logger` (level-filtered, sanitized lines, init/shutdown in app), CI workflow + CMakePresets, multi-document tab session (`DocumentSession`), Qt-free core (`Settings` + atomic persistence, `DocumentSearch`, `TextDocument`, `RecentFiles`), `BencAdapter` capability probe (honest unavailable), optional `SecnetAdapter`, `FileStore`, Qt Quick/QML application shell with 6 pages (Workspace, Editor, Files, Communications, Settings, About), desktop sidebar + compact mobile top nav, `--smoke` mode.
- Verified (Linux): CMake configure + build with Qt 6.12.1 PASS (default and `SECNET_ROOT` opt-in temp build linking libsecnet HEAD); CTest 2/2 PASS in both (`core_unit` [25 cases incl. workspace model, cursor], `gui_smoke` offscreen).
- NOT_TESTED: GitHub Actions CI run, interactive GUI behavior beyond offscreen smoke, Windows/macOS/Android/iOS, file dialogs; libsecnet adapter only reports status (no runtime TCP use yet).
- BLOCKED: BENC integration (B-001); libsecnet advanced networking (B-002).
- Next: interactive/expanded verification of core, logging/error foundation (T-012), persistence foundation (T-009), workspace model (T-010), editor enhancements (T-018/T-019), CI (T-005).
