# Next Agent Instructions

## Current Status
- Branch: `main`, clean tree, `origin/main == HEAD` (fetch-verified at last commit).
- Last verified code HEAD: see `.circular/context.json` `verified_head` (BENC v2.0.0 migration `d2c798a`; records commit follows).
- Dependencies:
  - BENC **v2.0.0** (tag `v2.0.0`, commit `bc7f688`). Build from read-only `git archive HEAD` to a temp prefix; CMake `-DBENC_PREFIX=<prefix>` uses `find_package(benc 2.0.0 CONFIG)` → `benc::benc`. Verified prefix `/tmp/benc-200-inst` (may need rebuild).
  - libsecnet **v0.2.26** (tag `v0.2.26`, commit `8e44e22`) at `/tmp/kilo/inst26`; `-DSECNET_PREFIX=/tmp/kilo/inst26` (`secnet::secnet`).
  - Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`; export `LD_LIBRARY_PATH=$QT/lib` for `rcc` and tests; CTest sets `QT_QPA_PLATFORM=offscreen` for controller tests.

## Verification commands
```sh
Q=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake -S . -B /tmp/vb-c -DCMAKE_PREFIX_PATH=$Q -DBENC_PREFIX=/tmp/benc-200-inst -DSECNET_PREFIX=/tmp/kilo/inst26
LD_LIBRARY_PATH=$Q/lib cmake --build /tmp/vb-c -j
LD_LIBRARY_PATH=$Q/lib ctest --test-dir /tmp/vb-c --output-on-failure
```
Expected: Config C 4/4 (core 45, controller 31, secnet 8, smoke); Config B (BENC only) 3/3; Config A 3/3; 0 warnings.

## Implemented (latest)
- BENC v2.0.0 adapter: ML-KEM-512/768/1024 keygen/hybrid encrypt-decrypt, key parse/encode, container v7 functional probe, legacy v5/v6 rejection; `bencMlkemHybridRoundTrip`.
- Encrypted vault, documents, messages, workspace (atomic + failure injection), file encryption (whole-file, 64 MiB cap), clipboard ownership, auto-lock, keyring, owner-only permissions, libsecnet transport (TLS loopback/discovery/relay/pinning), comm messaging integration + retry + live two-controller loopback test.
- Docs: README.md, README.fa.md, SECURITY.md, DEPENDENCIES.md, .circular records reconciled.

## Open Blockers
- **B-006**: BENC v2.0.0 public API has no streaming/file API → large-file (>16 MiB workspace, whole-file FileEncryption) cannot be bounded-memory; `progress` callback not invoked by memory API in upstream source. Needs upstream API; continue independent work (document evidence, async worker, libsecnet file transfer limits).
- **B-007**: real two-device LAN validation pending (no second device/network).
- QR pairing, user-facing PQ key-file UX, platform adapters (Windows/Android/macOS/iOS), remote GitHub Actions run, formal threat model/fuzzing: NOT DONE.

## Next Recommended Tasks (priority order)
1. Stage 2/3: implement secure QR pairing state machine (short-lived one-time tokens, expiry, replay prevention, identity confirmation, persistence, revocation, UI) using libsecnet TLS/fingerprint primitives; if missing crypto/transport primitive, record precise blocker.
2. Stage 2: large-file workflow within public APIs — evidence for B-006; async worker + bounded memory where possible; document manual two-device validation procedure (Stage 5).
3. Stage 3/UX: user-facing PQ key-file workflow (generate ML-KEM keypair via BencAdapter, save pub/priv with owner-only perms, select key file in FilesPage, hybrid encrypt/decrypt).
4. Platform adapters: abstraction audit + code paths for Windows/Android/macOS/iOS (cannot runtime-verify here — classify as configured/cross-compiled only, never "verified").
5. Stage 6: security review (threat model doc, sanitizer runs), Stage 7 release readiness matrix.

## Repository Isolation (CRITICAL)
- Modify only `ArdeshirV/securitor`. Never modify, build into, or clean `ArdeshirV/benc` or `ArdeshirV/secnet`. Use read-only `git archive HEAD` exports in /tmp.
