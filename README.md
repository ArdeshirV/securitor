# Securitor — Universal Secure Document & Communication Environment

Cross-platform privacy-focused application built with C++17, Qt 6, Qt Quick/QML, and CMake.

## Status
Early foundation milestone. See `.circular/STATE.md` for evidence-based status.
Honest capability reporting: features not implemented are shown as such in the UI and never faked.

## Dependencies
- **BENC** (`ArdeshirV/benc`, libbenc 1.9.5) — content encryption. Public API integration currently **BLOCKED**; see `.circular/BLOCKERS.md`.
- **libsecnet** (`ArdeshirV/secnet`, 0.1.0) — networking. Core/TCP committed; optional adapter.

Neither dependency repository may be modified from this repository. See `docs/REPOSITORY_ISOLATION.md`.

## Build (Linux)
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/securitor --smoke
```

Optional libsecnet integration:
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet
```
`SECNET_ROOT` must contain `include/secnet/secnet.h` and a built `lib/libsecnet.a` or `build/libsecnet.a` (or set `SECNET_LIBRARY`).

## Tests
Core (UI-independent) tests plus Qt application smoke test via CTest.

## License
Apache-2.0. See `LICENSE`.
