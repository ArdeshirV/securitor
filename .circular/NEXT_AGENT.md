# Next Agent Instructions

## Current Status
- Branch: main, clean working tree. All commits pushed and remote-verified at `4bc850a` (`origin/main` matches HEAD).
- Build: PASS with Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64` (with BENC_ROOT linked)
- CTest: 3/3 PASS (`core_unit` 38 / controller_unit 7 / gui_smoke; no-BENC build: 37 + 1 skip / 7 / smoke)
- Build command: `cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 -DBENC_ROOT=/home/asohishn/Documents/Projects/C-C++/Plain\ C++/benc && cmake --build build -j4`
- Test command: `ctest --test-dir build --output-on-failure`

## Completed Since Last Checkpoint
1. **B-001 RESOLVED**: BENC v1.10.0 public API verified available. Integrated into `BencAdapter` with real `encryptMemory`/`decryptMemory`/`encryptString`/`decryptString`/`containerInfo` calls.
2. **B-002 PARTIALLY RESOLVED**: libsecnet now has TLS 1.3 and peer identity support in committed HEAD.
3. **T-013/T-014/T-015**: Marked READY (BENC integration unblocked).
4. **T-022**: Marked READY (TLS/session unblocked).
5. **T-023/T-024/T-025**: Partially READY (peer identity available, payload crypto unblocked).
6. **T-018**: RTF Unicode handling fixed in `RtfConverter::toRtf()` - properly decodes multi-byte UTF-8 codepoints.
7. **T-019**: Search/replace complete - `findAll()` core function, `findAllMatches()` Q_INVOKABLE, `searchWrap` property, Wrap checkbox in UI.

## Latest: BENC file encryption + B-003 discovery (2026-12-19)
- `FileEncryption` + controller commands + FilesPage approval dialog implemented; gated by deterministic BENC integrity probe.
- **B-003**: BENC v1.10.0 `benc_chacha20_xor` partial-block bug corrupts non-64-multiple payloads. Upstream fix required (`libbenc/src/benc_crypto.c`: generate block before tail loop; fix `benc_selftest`). Do not modify BENC.
- Until B-003 is fixed upstream, encryption reports Unavailable and file encryption tests skip.

## Blockers (Do NOT Attempt to Work Around)
- **B-001**: RESOLVED — BENC v1.10.0 public API available and integrated.
- **B-002**: PARTIALLY RESOLVED — libsecnet has TLS 1.3 and peer identity, but discovery/transfer/relay still missing.

## Repository Isolation (CRITICAL)
- You may modify ONLY `ArdeshirV/securitor`.
- NEVER modify `ArdeshirV/benc` or `ArdeshirV/secnet` repositories.
- If a dependency capability is missing, record the blocker in `.circular/BLOCKERS.md` and continue with independent work.

## Latest: Code-review remediation (F-001..F-008) complete
- Default build works without BENC; BENC_ROOT build works with real BENC v1.10.0 API.
- RTF save state, RTF destination-group parsing, find navigation, zero-length regex termination, SQLite null/SQL error handling, unconditional SQLite linkage, and modified-tab close decisions are fixed and covered by regression tests.
- Note: BENC's own `benc_version()` returns "1.9.5" while its VERSION header says 1.10.0 (upstream discrepancy; not modified).
- Dependency update (re-inspected 2026-12-19): libsecnet committed HEAD `6541402` now exposes TLS, peers, sessions, transfer, file transfer and discovery APIs in `include/secnet/secnet.h`, but its own build fails on this machine (`-Werror=stringop-truncation` in `src/core/peer.c`); all 9 libsecnet tests Not Run. Dependency-side defect — do not modify secnet; record upstream.

## Next Recommended Tasks (in priority order)
1. **T-013**: Implement `BencAdapter` integration into document open/save flow (RTF and TXT files should be encrypted/decrypted through BENC).
2. **T-010**: Workspace persistence foundation - `WorkspaceModel` exists (Qt-free domain model) but has no persistence interface. Encrypted persistence depends on BENC (now available).
3. **T-016**: Workspace create/lock/folders/import/export/backup (depends T-010, T-013 - now unblocked).
4. **Milestone 11**: Security and Reliability - Threat review, memory safety, data retention, logging review, concurrency, security tests.
5. **Milestone 12**: Cross-Platform Release Preparation - Packaging, CI, release docs.

## Important Notes
- Do not attempt to fix B-002 by modifying dependency repositories. This is strictly forbidden.
- BENC library path contains a space ("Plain C++") - CMake handles it with proper quoting.
- RTF converter `toRtf()` properly handles UTF-8 now. `toPlainText()` handles `\par`, `\line`, `\tab`, `\uN` Unicode, `\ucN` fallback, `\'hh` hex.
- Settings/recent files use SQLite stores with TSV→SQLite migration. Old files renamed to `.bak` after successful migration.

## Key Files
- `src/app/app_controller.cpp` - Main application controller, SQLite integration, migration
- `src/app/app_controller.hpp` - Controller header with Q_PROPERTY declarations
- `src/core/document_search.cpp` - Search/replace core, findAll implementation
- `src/core/document_search.hpp` - Search header with findAll declaration
- `src/core/rtf_converter.cpp` - RTF converter, UTF-8 fixed toRtf
- `src/infrastructure/benc_adapter.cpp` - BENC integration adapter (real BENC API calls)
- `src/infrastructure/benc_adapter.hpp` - BENC adapter header (result types, encrypt/decrypt methods)
- `ui/qml/pages/EditorPage.qml` - Editor UI with search/replace, Wrap checkbox
- `.circular/STATE.md` - Current project state
- `.circular/PLAN.md` - Task plan with statuses
- `.circular/BLOCKERS.md` - Dependency blockers
- `.circular/JOURNAL.md` - Development journal
## 2026-12-20 — B-002 RESOLVED; libsecnet integrated
- libsecnet HEAD `f284a9f` builds clean (12/12 tests). Securitor `SecnetTransport` integrates TLS 1.3 loopback messaging + file transfer on a worker thread; `secnet_transport` test PASS.
- Build with secnet:
  `cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 -DSECNET_ROOT=/path/to/secnet -DSECNET_LIBRARY=/path/to/build/libsecnet.a`
- Remaining: B-003 (BENC ChaCha20 defect) still blocks all content encryption/workflows; discovery/relay not wired; real LAN/WAN untested; platform adapters/packaging pending.
