# Securitor — Universal Secure Document & Communication Environment

Cross-platform privacy-focused application built with C++17, Qt 6, Qt Quick/QML, and CMake.

## Status
Implementation and Linux verification in progress; see `.circular/` for evidence-based status.
Honest capability reporting: features not implemented are shown as such in the UI and never faked.

## Dependencies
- **SQLite** (required) — vault storage, settings and recent-files storage (`SQLite::SQLite3` CMake target).
- **BENC** (`ArdeshirV/benc`, **libbenc 2.1.11**, release tag `v2.1.11`, commit `832b38b`) — content encryption (password mode, FIPS 203 ML-KEM-512/768/1024, container format **v8** (streaming) + v7/v6 legacy decrypt). **Optional at build time**: without `BENC_PREFIX`/`BENC_ROOT` the build succeeds and encryption reports unavailable (no substitute crypto). Legacy Kyber v5/v6 containers are rejected as unsupported; re-encrypt with BENC 2.1.11.
- **libsecnet** (`ArdeshirV/secnet`, **v1.1.8**, commit `0b5105c`) — networking. **Optional at build time**: with `SECNET_PREFIX`/`SECNET_ROOT`, Securitor links OpenSSL + libsecnet and enables TLS 1.3 transport (session, framed messages, sync + async file transfer with progress/pause/resume/cancel, IPv4/IPv6 transport, dual-stack IPv4/IPv6 discovery, authenticated relay, certificate pinning). Without it, networking reports unavailable.

Neither dependency repository may be modified from this repository. See `docs/REPOSITORY_ISOLATION.md`.

## Build (Linux)
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/securitor --smoke
```
Qt 6.12 tooling (`rcc`) and test binaries need `LD_LIBRARY_PATH=<Qt prefix>/lib` when Qt is not installed system-wide; `controller_unit` runs with `QT_QPA_PLATFORM=offscreen` (set by CTest).

Optional BENC 2.1.11 integration (real content encryption + ML-KEM):
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DBENC_PREFIX=/path/to/benc-2.1.11/install
```
`CMake` requires libsecnet >= 1.1.8 (`find_package(secnet 1.1.8 CONFIG)`); older versions are rejected with a clear warning. `BENC_PREFIX` is the install prefix of the BENC 2.1.11 CMake package (`benc::benc`); `find_package(benc 2.1.11 CONFIG)` is required. Fallback: `BENC_ROOT` pointing at a v2.x source/export (`libbenc/include/benc/benc.h`, `libbenc/dist/native/libbenc.a`), rejected if `BENC_VERSION_MAJOR` is not 2. Without BENC, `BencAdapter` reports `Unavailable` and encryption returns an error. Build BENC 2.1.11 from a read-only `git archive HEAD` export into a temp prefix; never build inside the dependency repository.

Optional libsecnet integration (requires OpenSSL 3.x):
```sh
# Preferred: installed libsecnet CMake package (secnet::secnet)
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="/path/to/Qt/6.12.1/gcc_64;/path/to/secnet-1.1.8/install" \
  -DSECNET_PREFIX=/path/to/secnet-1.1.8/install
# or legacy checkout fallback
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet \
  -DSECNET_LIBRARY=/path/to/secnet/build/libsecnet.a
```
`secnet::secnet` carries its OpenSSL dependency; the fallback links OpenSSL SSL/Crypto explicitly. Enabled builds add the `secnet_transport` CTest (loopback TLS 1.3 messaging, file transfer, discovery, authenticated relay, wrong-secret rejection, pinned fingerprint mismatch rejection).

BENC adapter API (`src/infrastructure/benc_adapter.*`): `capabilities()` (includes `mlkemAvailable`), `encryptMemory`, `decryptMemory`, `encryptString`, `decryptString`, `containerInfo` (reports container version, mode, ML-KEM parameter set), `mlkemGenerateKeyPair`, `encryptMemoryHybrid`, `decryptMemoryHybrid`, `parseMlkemKey`, `encodeMlkemKey`.

## Linux packaging
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build build -j
cd build && cpack        # generates securitor-<ver>-Linux.tar.gz and .deb (on Debian-like systems)
```
Self-contained package option (bundles Qt runtime, QML modules and platform plugins; runs without Qt on
`LD_LIBRARY_PATH`):
```sh
cmake -S . -B build-bundle -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DBENC_PREFIX=/path/to/benc-2.1.11/install -DSECNET_PREFIX=/path/to/secnet-1.1.8/install \
  -DSECURITOR_BUNDLE_QT=ON
cmake --build build-bundle -j && cd build-bundle && cpack
```
Packages include `bin/securitor`, desktop entry (`share/applications/securitor.desktop`) and icon. The .deb lists Qt 6 runtime dependencies; a Qt runtime matching the build prefix must be installed on the target.

## Tests
`ctest --test-dir build --output-on-failure` runs:
- `core_unit` — Qt-free core tests (settings, SQLite stores, search, RTF, workspace, clipboard guard, logger, permissions, BENC adapter/ML-KEM when linked).
- `controller_unit` — `AppController` integration tests (vault, keyring, documents, workspace, messaging/transport, failure injection, clipboard ownership, auto-lock; requires GUI platform, CTest sets `QT_QPA_PLATFORM=offscreen`).
- `gui_smoke` — offscreen Qt Quick startup/shutdown.
- `secnet_transport` (when libsecnet linked) — loopback TLS 1.3 connect/listen, fingerprint, message/file transfer, discovery, relay auth, wrong-secret and pin mismatch rejection.

See `docs/USER_GUIDE.md` for workflow instructions (vault, editor, workspace, file encryption, pairing, messaging, transfers, SMS payload).

## Current limitations
- FIPS 203 ML-KEM is integrated: `BencAdapter` keygen/hybrid API, `FileEncryption::encryptFileHybrid/decryptFileHybrid`, controller `generateMlkemKeyFiles`/`encryptFileHybridTo`/`decryptFileHybridTo`, and FilesPage PQ key generation + hybrid encrypt/decrypt controls (key files base64, owner-only permissions, refuse overwrite). No FIPS 140/NIST validation claim is made.
- Workspace files above 16 MiB remain refused (whole vault is serialized into one BENC-sealed SQLite snapshot). File Encryption (password and hybrid) uses BENC v2.1 streaming (container v8) with bounded memory and atomic output; no 64 MiB cap; legacy v5/v6/v7 containers still decrypt via bounded memory API (64 MiB cap). libsecnet file transfer streams large files (100 MiB loopback verified, ~20 MB RSS).
- Encrypted crash recovery: unsaved editor drafts are periodically sealed inside the vault (debounced timer + DocumentStoreSqlite record `recovery-draft` inside the BENC-sealed snapshot; no plaintext temp files); on unlock a banner offers Recover or Discard; saving clears the draft.
- Native runtime tested on Linux x86_64 (CI + local) and Windows x64 MinGW (local CTest 4/4, 2026-12-26; requires `openssl` CLI on PATH for test cert generation); Windows packaging is not implemented. Android/macOS/iOS are cross-built only; iOS not built. Windows Credential Manager keyring is runtime-tested; Apple Keychain and Android Keystore adapters exist in source and are not runtime-tested.
- libsecnet discovery (IPv4 broadcast + IPv6 loopback/link-local multicast), transport, and relay are loopback-verified only; real LAN/WAN and physical two-device validation are not performed.
- SMS bridge is partial: BENC text-container (`.bct`) encryption + `SC1|` fragmentation/reassembly works in controller/UI (no OS SMS sending implemented; fragments are copied manually; no plaintext in fragments); mobile SMS permissions/transport not implemented.
- QR device pairing is implemented with a short-lived one-time token payload (`SECURITOR-PAIR|v1|host|port|token|expiry`, 120 s TTL, no long-term secrets) exchanged over the TLS session, explicit peer confirmation, replay/duplicate prevention, vault-persisted paired devices with revoke, and optional OpenCV QR image encode/decode (text payload paste works without OpenCV). Real two-device physical validation pending.

## License
Apache-2.0. See `LICENSE`.
