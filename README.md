# Securitor — Universal Secure Document & Communication Environment

Cross-platform privacy-focused application built with C++17, Qt 6, Qt Quick/QML, and CMake.

## Status
Early foundation milestone. See `.circular/STATE.md` for evidence-based status.
Honest capability reporting: features not implemented are shown as such in the UI and never faked.

## Dependencies
- **SQLite** (required) — local settings and recent-files storage (`SQLite::SQLite3` CMake target).
- **BENC** (`ArdeshirV/benc`, libbenc 1.10.0) — content encryption. **Optional at build time**: without `BENC_ROOT` the build succeeds and encryption reports unavailable (no substitute crypto). See `.circular/BLOCKERS.md`.
- **libsecnet** (`ArdeshirV/secnet`) — networking. Optional adapter; TLS/peer available upstream, discovery/transfer/relay pending.

Neither dependency repository may be modified from this repository. See `docs/REPOSITORY_ISOLATION.md`.

## Build (Linux)
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/securitor --smoke
```

Optional BENC integration (real content encryption):
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 \
  -DBENC_ROOT=/path/to/readonly/benc
```
`BENC_ROOT` must contain `libbenc/include/benc/benc.h` and `libbenc/dist/native/libbenc.a` (or set `BENC_LIBRARY`). Without it, `BencAdapter` reports `Unavailable` and encryption returns an error.

Optional libsecnet integration:
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet
```
`SECNET_ROOT` must contain `include/secnet/secnet.h` and a built `lib/libsecnet.a` or `build/libsecnet.a` (or set `SECNET_LIBRARY`).

Optional BENC adapter API (`src/infrastructure/benc_adapter.*`): `capabilities()`, `encryptMemory`, `decryptMemory`, `encryptString`, `decryptString`, `containerInfo`.

## Tests
`ctest --test-dir build --output-on-failure` runs:
- `core_unit` — Qt-free core tests (settings, SQLite stores, search, RTF, workspace, BENC adapter when linked).
- `controller_unit` — `AppController` integration tests (RTF save state, find navigation, tab close decisions).
- `gui_smoke` — offscreen Qt Quick startup/shutdown.

## License
Apache-2.0. See `LICENSE`.
