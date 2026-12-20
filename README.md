# Securitor — Universal Secure Document & Communication Environment

Cross-platform privacy-focused application built with C++17, Qt 6, Qt Quick/QML, and CMake.

## Status
Early foundation milestone. See `.circular/STATE.md` for evidence-based status.
Honest capability reporting: features not implemented are shown as such in the UI and never faked.

## Dependencies
- **SQLite** (required) — local settings and recent-files storage (`SQLite::SQLite3` CMake target).
- **BENC** (`ArdeshirV/benc`, libbenc 1.10.0) — content encryption. **Optional at build time**: without `BENC_ROOT` the build succeeds and encryption reports unavailable (no substitute crypto). See `.circular/BLOCKERS.md`.
- **libsecnet** (`ArdeshirV/secnet`, HEAD f284a9f verified 12/12 tests) — networking. **Optional at build time**: with `SECNET_ROOT`/`SECNET_LIBRARY`, Securitor links OpenSSL + libsecnet and enables real TLS 1.3 loopback transport (session, framed messages, file transfer). Without it, networking reports unavailable.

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

Optional libsecnet integration (requires OpenSSL 3.x):
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet \
  -DSECNET_LIBRARY=/path/to/secnet/build/libsecnet.a
```
`SECNET_ROOT` must contain `include/secnet/secnet.h`; `SECNET_LIBRARY` points to the built static library (OpenSSL SSL/Crypto linked automatically). Adds the `secnet_transport` CTest (loopback TLS 1.3 messaging + file transfer).

Optional BENC adapter API (`src/infrastructure/benc_adapter.*`): `capabilities()`, `encryptMemory`, `decryptMemory`, `encryptString`, `decryptString`, `containerInfo`.

## Tests
`ctest --test-dir build --output-on-failure` runs:
- `core_unit` — Qt-free core tests (settings, SQLite stores, search, RTF, workspace, BENC adapter when linked).
- `controller_unit` — `AppController` integration tests (RTF save state, find navigation, tab close decisions).
- `gui_smoke` — offscreen Qt Quick startup/shutdown.
- `secnet_transport` (when libsecnet linked) — loopback TLS 1.3 connect/listen, fingerprint, message and file transfer.

## Current limitations
- Content encryption is fail-closed: BENC v1.10.0 has an upstream ChaCha20 partial-block defect (B-003); the adapter integrity probe reports unavailable and encrypted workflows are disabled. No substitute crypto.
- Workspace is in-memory only (no encrypted persistence until B-003 is fixed).
- libsecnet discovery/relay APIs are not wired; networking is loopback-verified only.
- Only Linux is built/tested; Android/iOS/Windows/macOS adapters and packaging are not implemented.

## License
Apache-2.0. See `LICENSE`.
