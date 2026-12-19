# State

- Version: 0.1.0 (unreleased)
- Branch: main
- Stage: Milestone 1/2 foundation complete, Milestone 6 in progress; code-review remediation (F-001..F-008) complete.
- Implemented (source): cursor line/column tracking, `WorkspaceModel` (Qt-free workspace hierarchy domain model; no persistence yet), go-to-line (core lineStartOffset + UI), line-number gutter, line-ending detection/preservation on edit/save (LF/CRLF/CR), `MarkdownRenderer` (safe HTML preview) + editor preview toggle, `core::Logger` (level-filtered, sanitized lines, init/shutdown in app), CI workflow + CMakePresets, multi-document tab session (`DocumentSession`), Qt-free core (`Settings` + atomic persistence, `DocumentSearch`, `TextDocument`, `RecentFiles`, `Database`, `Statement`), `BencAdapter` WITH REAL BENC v1.10.0 integration (encryptMemory/decryptMemory, encryptString/decryptString, containerInfo), optional `SecnetAdapter`, `FileStore`, Qt Quick/QML application shell with 6 pages (Workspace, Editor, Files, Communications, Settings, About), desktop sidebar + compact mobile top nav, `--smoke` mode.
- SQLite foundation: `SettingsStoreSqlite`, `RecentFilesStoreSqlite` implemented and unit-tested; TSV→SQLite migration for recent files and settings integrated into `AppController`.
- Search/replace: `findAll()` core function, `findAllMatches()` Q_INVOKABLE, `searchWrap` property, QML multi-match highlighting via `editor.select()` for current match, Wrap checkbox in UI.
- RTF: `RtfConverter` with proper UTF-8 handling in `toRtf()` (decodes codepoints correctly, handles incomplete/invalid sequences).
- BENC v1.10.0 integrated: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info` all verified working. Memory encrypt/decrypt round-trip tested with wrong-password rejection.
- Verified (Linux): CMake configure + build with Qt 6.12.1 PASS in two configs: default (no BENC) and `BENC_ROOT` linked. CTest 3/3 PASS in both:
  - BENC build: `core_unit` 38 PASS, `controller_unit` 7 PASS, `gui_smoke` offscreen PASS.
  - no-BENC build: `core_unit` 37 PASS + 1 SKIP (BENC-only), `controller_unit` 7 PASS, `gui_smoke` offscreen PASS.
- BENC adapter: guarded by `SECURITOR_HAVE_BENC`; reports Unavailable with explicit error when not linked. When linked, uses real BENC API; runtime version via `benc_version()`. Runs deterministic integrity probe (zero-plaintext ciphertext entropy) and reports `Unavailable` if the upstream ChaCha20 defect is detected (B-003).
- File encryption UI (`FilesPage`): input/output/password + explicit approval dialog; disabled at runtime when BENC probe fails. `FileEncryption` enforces 64 MiB cap, refuses existing output without approval, atomic ciphertext, direct plaintext write.
- Known note: BENC source hardcodes `benc_version()` = "1.9.5" while VERSION header says 1.10.0 (upstream discrepancy reported, not modified).
- NOT_TESTED: GitHub Actions CI run, interactive GUI behavior beyond offscreen smoke, Windows/macOS/Android/iOS, file dialogs; libsecnet adapter only reports status (no runtime TCP use yet); libsecnet-enabled build not re-run after CMake SQLite change (dependency build state varies).
- BLOCKED: B-003 (BENC ChaCha20 partial-block keystream defect - upstream, verified by patched temp copy); B-002 (libsecnet HEAD build fails `-Werror=stringop-truncation`, APIs present upstream).
- Next: workspace persistence foundation (T-010), security hardening (Milestone 11), packaging (Milestone 12).