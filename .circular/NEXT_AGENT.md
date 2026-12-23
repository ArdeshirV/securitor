# Next Agent Instructions

## Current Status (2026-12-23)
- Branch `main`, clean tree, `origin/main == HEAD` (6d26dbf).
- Dependencies (pinned in CMake):
  - BENC **v2.1.11** (tag `v2.1.11`, commit `832b38b`; release export, not main 791210a).
    Read-only export built to `/tmp/benc-2111-inst` via `git archive v2.1.11`.
    `find_package(benc 2.1.11 CONFIG)` → `benc::benc`; `BENC_ROOT` guard requires 2.1.x patch >= 11.
  - libsecnet **v1.1.8** (ABI 2) at `/tmp/sn118-inst`; `find_package(secnet 1.1.8 CONFIG)`.
  - Qt 6.12.1 at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`;
    `LD_LIBRARY_PATH=$Q/lib` for rcc/tests; CTest sets `QT_QPA_PLATFORM=offscreen`.

## Verification commands
```sh
Q=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake -S . -B /tmp/sec-c118 -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$Q \
  -DBENC_PREFIX=/tmp/benc-2111-inst -DSECNET_PREFIX=/tmp/sn118-inst
LD_LIBRARY_PATH=$Q/lib cmake --build /tmp/sec-c118 -j4
LD_LIBRARY_PATH=$Q/lib ctest --test-dir /tmp/sec-c118 --output-on-failure
```
Expected: Config C 4/4 (core 48+1 skip, controller 41, secnet 14, smoke).
Config A (no deps) 3/3; Config B (BENC only) 3/3; ASan/UBSan 4/4.

## Implemented (latest)
- BENC v2.1.11: streaming file API (`benc_encrypt_file`/`benc_decrypt_file`, container v8,
  bounded memory, atomic temp+rename), hybrid ML-KEM-512/768/1024, legacy v7/v6
  bounded-memory decrypt (64 MiB cap); streaming compression-level validation from 2.1.11.
- libsecnet v1.1.8: TLS 1.3 transport/session/message/file/discovery/relay/pinning,
  async transfer pause/resume/cancel, IPv6.
- Bounded message retries (persisted retryCount, 5 attempts, UI shows retry counter),
  password wipe after use, keyring password zeroing, auto-lock, clipboard guard,
  workspace atomic transactions, QR pairing, SMS .bct payload layer.
- Docs: README.md/README.fa.md, SECURITY.md, DEPENDENCIES.md, docs/WORKSPACE_POLICY.md,
  docs/PLATFORM_SUPPORT.md, docs/TWO_DEVICE_VALIDATION.md, docs/MIGRATION guide references.

## Open items (not code-blocking)
- B-007: real two-device LAN validation pending (no second device/network).
- Cross-platform runtime validation: Windows (Wine static tests pass; no native runner),
  Android (APK built; emulator blocked), macOS/iOS (cross-build only).
- Workspace 16 MiB architectural cap (whole SQLite snapshot sealed as one BENC container).
