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
# Preferred: installed libsecnet CMake package (secnet::secnet)
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64;/path/to/secnet/install"
# or legacy checkout fallback
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet \
  -DSECNET_LIBRARY=/path/to/secnet/build/libsecnet.a
```
`secnet::secnet` carries its OpenSSL dependency; the fallback links OpenSSL SSL/Crypto explicitly. Enabled builds add the `secnet_transport` CTest (loopback TLS 1.3 messaging, file transfer, LAN discovery, TLS-over-relay).

Optional BENC adapter API (`src/infrastructure/benc_adapter.*`): `capabilities()`, `encryptMemory`, `decryptMemory`, `encryptString`, `decryptString`, `containerInfo`.

## Linux packaging
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j
cd build && cpack        # generates securitor-<ver>-Linux.tar.gz and .deb (on Debian-like systems)
```
Packages include `bin/securitor`, desktop entry (`share/applications/securitor.desktop`) and icon. The .deb lists Qt 6 runtime dependencies; a Qt runtime matching the build prefix must be installed on the target.

## Tests
`ctest --test-dir build --output-on-failure` runs:
- `core_unit` — Qt-free core tests (settings, SQLite stores, search, RTF, workspace, BENC adapter when linked).
- `controller_unit` — `AppController` integration tests (RTF save state, find navigation, tab close decisions).
- `gui_smoke` — offscreen Qt Quick startup/shutdown.
- `secnet_transport` (when libsecnet linked) — loopback TLS 1.3 connect/listen, fingerprint, message and file transfer.

## Current limitations
- Content encryption is fail-closed: BENC v1.10.0 has an upstream ChaCha20 partial-block defect (B-003); the adapter integrity probe reports unavailable and encrypted workflows are disabled. No substitute crypto.
- Workspace is in-memory only (no encrypted persistence until B-003 is fixed).
- libsecnet discovery and relay are wired and loopback-verified only; real LAN/WAN not verified.
- Only Linux is built/tested; Android/iOS/Windows/macOS adapters and packaging are not implemented.

## License
Apache-2.0. See `LICENSE`.
