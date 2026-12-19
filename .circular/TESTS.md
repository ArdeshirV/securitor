# Tests

## Environment
- Date: 2026-12-19
- OS: Linux (Ubuntu), g++ 15.2.0, cmake 4.2.3
- Qt: 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`
- Note: `LD_LIBRARY_PATH` including Qt `lib` was needed for `rcc`/runtime in this shell.

## Build
Command:
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j4
```
Result: PASS (exit 0), targets `securitor_core`, `securitor_core_tests`, `securitor`.

## Automated tests
Command:
```sh
ctest --test-dir build --output-on-failure
```
Result: PASS 2/2 (re-run after go-to-line/line gutter increment)
- `core_unit` (QtTest, 16 cases: settings validation/round-trip/store, atomic file store, text document state/stats, line endings, plain/case/whole-word/regex/backward search, replace all plain/regex, recent files, honest adapter reporting): PASS 0.00s.
- `gui_smoke` (`QT_QPA_PLATFORM=offscreen SECURITOR_CONFIG_DIR=build/test-config ./securitor --smoke`): PASS 0.24s.

## Dependencies verification (read-only)
- BENC: `git check-ignore` + `nm -g` confirmed public API symbols absent; blocker B-001.
- libsecnet committed HEAD (`27496ff`) built from `git archive` in `/tmp/secnet-head`: CTest 2/2 PASS. Working tree WIP fails build (not used).

## Opt-in libsecnet build (temp dir)
- Command: `cmake -S . -B /tmp/securitor-secnet -DCMAKE_PREFIX_PATH=<Qt> -DSECNET_ROOT=/tmp/secnet-head -DSECNET_LIBRARY=/tmp/secnet-head-build/libsecnet.a && cmake --build ... && ctest ...`
- Result: PASS build + 2/2 tests; `nm` shows `secnet_version` linked. Smoke output clean (no QML binding warning after fix).
