# Next Agent Instructions

## Current Status
- Branch: main, clean working tree (after commit)
- Build: PASS with Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`
- CTest: 2/2 PASS (`core_unit` 33 cases, `gui_smoke` offscreen)
- Build command: `cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 && cmake --build build -j4`
- Test command: `ctest --test-dir build --output-on-failure`

## Completed Since Last Checkpoint
1. **T-009b**: SQLite integration into AppController complete. Settings and recent files stored in SQLite with TSV→SQLite migration.
2. **T-018**: RTF Unicode handling fixed in `RtfConverter::toRtf()` - properly decodes multi-byte UTF-8 codepoints.
3. **T-019**: Search/replace complete:
   - Fixed `DocumentSearch::find()` `start` parameter when `wrap=false` (was ignoring `start`, causing infinite loop)
   - Added `DocumentSearch::findAll()` core function
   - Added `AppController::findAllMatches()` Q_INVOKABLE
   - Added `searchWrap` property with QML CheckBox binding
   - Added Wrap checkbox to EditorPage QML search grid
   - Added `findAllMatches` and `rtfUnicodeRoundTrip` unit tests

## Blockers (Do NOT Attempt to Work Around)
- **B-001**: BENC public API not exported/committed. `libbenc/include/benc/benc.h` is untracked/ignored; `nm -g libbenc/dist/native/libbenc.a` exports no `benc_encrypt`/`benc_decrypt` symbols. Cannot implement content encryption. Blocked: T-013/T-014/T-015/T-016/T-017/T-020/T-025.
- **B-002**: libsecnet missing TLS/sessions/discovery/transfer. Committed HEAD only has core+TCP. Blocked: T-022/T-023/T-024.

## Repository Isolation (CRITICAL)
- You may modify ONLY `ArdeshirV/securitor`.
- NEVER modify `ArdeshirV/benc` or `ArdeshirV/secnet` repositories.
- If a dependency capability is missing, record the blocker in `.circular/BLOCKERS.md` and continue with independent work.

## Next Recommended Tasks (in priority order)
1. **T-010**: Workspace persistence foundation - `WorkspaceModel` exists (Qt-free domain model) but has no persistence interface. Encrypted persistence depends on BENC (B-001). You can implement non-sensitive storage interfaces/serialization contracts without implying secure persistence.

2. **T-010 Workspace UI**: Add WorkspacePage QML integration for creating/folders/files using `WorkspaceModel`.

3. **Milestone 11**: Security and Reliability - Threat review, memory safety, data retention, logging review, concurrency, security tests.

4. **Milestone 12**: Cross-Platform Release Preparation - Packaging, CI, release docs.

## Important Notes
- Do not attempt to fix B-001 or B-002 by modifying dependency repositories. This is strictly forbidden.
- The `searchOnce` lambda in `src/core/document_search.cpp` previously had `std::cerr` debug output that caused memory issues. Do not add `std::cerr`/`std::cout` to hot paths.
- RTF converter `toRtf()` properly handles UTF-8 now. `toPlainText()` handles `\par`, `\line`, `\tab`, `\uN` Unicode, `\ucN` fallback, `\'hh` hex.
- Settings/recent files use SQLite stores with TSV→SQLite migration. Old files renamed to `.bak` after successful migration.

## Key Files
- `src/app/app_controller.cpp` - Main application controller, SQLite integration, migration
- `src/app/app_controller.hpp` - Controller header with Q_PROPERTY declarations
- `src/core/document_search.cpp` - Search/replace core, findAll implementation
- `src/core/document_search.hpp` - Search header with findAll declaration
- `src/core/rtf_converter.cpp` - RTF converter, UTF-8 fixed toRtf
- `ui/qml/pages/EditorPage.qml` - Editor UI with search/replace, Wrap checkbox
- `.circular/STATE.md` - Current project state
- `.circular/PLAN.md` - Task plan with statuses
- `.circular/BLOCKERS.md` - Dependency blockers
- `.circular/JOURNAL.md` - Development journal