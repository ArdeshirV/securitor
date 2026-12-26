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
Result: PASS 2/2
- `core_unit` (QtTest, 34 cases): PASS 0.55s
  - settings validation/round-trip/store, atomic file store, text document state/stats, line endings, plain/case/whole-word/regex/backward search, replace all plain/regex, recent files, honest adapter reporting, findAll matches, BENC encrypt/decrypt round-trip, database basic, settings SQLite, recent files SQLite
- `gui_smoke` (`QT_QPA_PLATFORM=offscreen SECURITOR_CONFIG_DIR=build/test-config ./securitor --smoke`): PASS 0.38s

## Dependencies verification (read-only)
- BENC: `git check-ignore` + `nm -g` confirmed public API symbols absent; blocker B-001.
- libsecnet committed HEAD (`27496ff`) built from `git archive` in `/tmp/secnet-head`: CTest 2/2 PASS. Working tree WIP fails to build (`src/core/time.c`, `test_async.c`); Securitor uses only committed HEAD interface and reports feature unavailability honestly.

## Remediation verification (2026-12-19)
### Configuration A — no BENC_ROOT (fresh out-of-tree `/tmp/sec-nobenc`)
- Configure + build PASS; no compiler warnings; no unresolved `benc_*` symbols in `libsecuritor_core.a` (empty `nm -u | grep benc_`).
- CTest 3/3 PASS: `core_unit` 37 passed, 1 skipped (BENC-only test); `controller_unit` 7 PASS; `gui_smoke` PASS.

### Configuration B — BENC_ROOT set (real BENC linked)
- Configure + build PASS; no compiler warnings.
- CTest 3/3 PASS: `core_unit` 38 PASS (`bencEncryptDecryptRoundTrip` real encrypt/decrypt/wrong-password/container-info PASS); `controller_unit` 7 PASS; `gui_smoke` PASS.

### Checks
- `git diff --check` clean.
- Controller tests use `SECURITOR_CONFIG_DIR` temp dir (no pollution of user config).

## BENC defect investigation (2026-12-19)
- Raw BENC API test (temp export `/tmp/benc-head`, 63/14-byte payloads): round-trip corrupts for every size not a multiple of 64; confirmed deterministic probe: encrypt 63 zero bytes → 60 zero bytes in container (correct: ~17 random).
- Patched temp copy (`/tmp/benc-patched`, adds block generation before tail loop): 20/20 round-trips pass; probe passes.
- Securitor probe reports `Unavailable` (B-003); `bencEncryptDecryptRoundTrip` and `encryptDecryptFileWorkflow` skip with reason.
- BENC's own test suite (`make test`) passes 109/109 because CLI uses text-format path through different code; `benc_selftest` returns unsupported.

## 2026-12-20 verification
- BENC_ROOT build: configure + build PASS; CTest 3/3 PASS (`core_unit` 39 passed + 1 skipped BENC defect, `controller_unit` 8 (7 pass + 1 skip), `gui_smoke`).
- no-BENC build (fresh out-of-tree): configure + build PASS; CTest 3/3 PASS.
- libsecnet HEAD `e6f86e4` temp export: default build FAIL (-Werror); wrapper-compiler build PASS; 7/12 tests PASS, 4 hang >15s.

## 2026-12-20 (workspace increment)
- BENC_ROOT build PASS; no-BENC out-of-tree build PASS.
- CTest 3/3 PASS both: `core_unit` 39 pass + 1 skip (BENC defect), `controller_unit` 8 pass + 1 skip (BENC defect), `gui_smoke` PASS.
- `git diff --check` clean.

## 2026-12-20 full verification (clean out-of-tree, both configs)
- Config A (no BENC, `/tmp/verify-nobenc`): configure+build PASS, 0 warnings/errors; CTest 3/3 PASS —
  `core_unit` 39 passed + 1 skipped (BENC not configured), `controller_unit` 8 passed + 1 skipped, `gui_smoke` PASS.
- Config B (BENC_ROOT linked, `/tmp/verify-benc`): configure+build PASS, 0 warnings/errors; CTest 3/3 PASS —
  `core_unit` 39 passed + 1 skipped (BENC integrity probe failed, B-003), `controller_unit` 8 passed + 1 skipped, `gui_smoke` PASS.
- `git diff --check` clean; no untracked files; dependency repos untouched.

## 2026-12-20 (libsecnet integration)
- libsecnet HEAD `f284a9f` temp export: build PASS; CTest 12/12 PASS.
- Securitor build A (no deps): PASS, 0 warnings; CTest 3/3 PASS.
- Securitor build B (BENC_ROOT): PASS, 0 warnings; CTest 3/3 PASS (BENC tests skip by probe).
- Securitor build C (SECNET_ROOT=/tmp/sn5, SECNET_LIBRARY=/tmp/sn5-build/libsecnet.a): PASS, 0 warnings; CTest 4/4 PASS incl. `secnet_transport` (loopback TLS 1.3 message + file transfer) and `controller_unit` 9 pass + 1 skip.

## 2026-12-20 (libsecnet 0.1.1)
- libsecnet HEAD `31dc9b7`: build PASS; CTest 13/13 PASS.
- Securitor Config C (SECNET_ROOT=/tmp/sn6): build PASS, 0 warnings; CTest 4/4 PASS.

## 2026-12-20 (discovery)
- SECNET_ROOT=/tmp/sn7 build: 0 warnings; CTest 4/4 PASS (`secnet_transport` 5 cases incl. lanDiscoveryLoopback).
- no-BENC 3/3 PASS; BENC 3/3 PASS.

## 2026-12-20 (security hardening)
- Config A/B/C: build 0 warnings; CTest 3/3, 3/3, 4/4 PASS; `controller_unit` 11 pass + 1 skip.
- libsecnet HEAD `9bffeb3`: build PASS, CTest 15/15 PASS.

## 2026-12-20 (relay)
- libsecnet `9bffeb3` temp export: build PASS, CTest 15/15 PASS.
- Securitor Config C (SECNET_ROOT=/tmp/sn8): build PASS 0 warnings; CTest 4/4 PASS; `secnet_transport` 6 cases incl. relayTlsMessageRoundTrip.
- Config A/B: 3/3 PASS, 0 warnings.

## 2026-12-20 (ASan/UBSan + QML)
- ASan/UBSan build (secnet config): core 39+1 skip, controller 11+1 skip, secnet_transport 6, gui_smoke PASS; no sanitizer reports; smoke output clean after FilesPage property-scope fix.

## 2026-12-20 (encoding + deterministic probe)
- Config A/B/C: 0 warnings; CTest 3/3, 3/3, 4/4.
- Real BENC: probe fails deterministically → BENC tests skip consistently across 3 runs.
- Patched temp BENC copy (/tmp/benc-patched, test-only): probe passes; core 41/41, controller 13/13 incl. file encrypt/decrypt round-trip and wrong-password/overwrite tests.

## 2026-12-20 (libsecnet 0.2.0 + pairing)
- libsecnet `9a58f7f` v0.2.0: build PASS, CTest 15/15 PASS.
- Securitor Config A/B/C: 0 warnings; CTest 3/3, 3/3, 4/4; smoke clean; `controller_unit` 13 pass + 1 skip.

## 2026-12-20 (packaging)
- `cpack` (no-deps config, tests off): TGZ + DEB generated; extracted `bin/securitor --smoke` exit 0 from installed layout.
- `controller_unit` 14 pass + 1 skip after tab-state reset fix.

## 2026-12-20 (external change guard)
- libsecnet `6bdfb9d`: build PASS, 15/15.
- Config A/B/C: 0 warnings; CTest 3/3, 3/3, 4/4; controller_unit 15 pass + 1 skip; smoke clean.

## 2026-12-20 (shortcuts + CI)
- libsecnet `cc32d73`: build PASS, 15/15.
- Config A/B/C: 0 warnings; tests pass; smoke clean.

## 2026-12-20 (workspace move/copy)
- Configs A/B/C: 0 warnings; tests pass; controller_unit 16 pass + 1 skip; smoke clean.

## 2026-12-20 (libsecnet 0.2.3)
- libsecnet `7a07d98` v0.2.3: build PASS, 15/15.
- Config C: build PASS 0 warnings; CTest 4/4; `secnet_transport` 7 cases incl. authenticated relay + wrong-secret rejection.
- Config A/B: 3/3 PASS; 0 warnings.

## 2026-12-20 (libsecnet 0.2.4 + pinning)
- libsecnet `8ff1905` v0.2.4: build PASS, 15/15. Config C: 0 warnings, 4/4, `secnet_transport` 8 cases.
- Config A/B: 3/3 PASS (Config B uses `git archive HEAD` of BENC a5af239; BENC tests skip).
- BENC worktree WIP (uncommitted) temp copy passes the deterministic probe; not a release.

## 2026-12-20 (workspace dialogs + comm compose)
- Configs A/B/C: 0 warnings; smoke clean; tests 3/3, 3/3, 4/4.

## 2026-12-20 (libsecnet 0.2.7 + comm persistence)
- libsecnet `b5dae53` v0.2.7: build PASS, 15/15.
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; controller_unit 18 pass + 1 skip; core_unit 40 pass + 1 skip; smoke clean.

## 2026-12-20 (BENC 1.11.0)
- BENC v1.11.0 temp export: build PASS; `make test` 109/109; probe diff=0; selftest OK.
- Securitor Config B (BENC_PREFIX=/tmp/benc-111-inst): build 0 warnings; CTest 3/3; core_unit 41 passed 0 skipped; controller_unit 18 pass + 1 skip (secnet); string round-trip (Unicode) PASS.

## 2026-12-20 (encrypted SQLite vault)
- Config A: 3/3; Config B (BENC_PREFIX=/tmp/benc-111-inst): 3/3, core 41/41, controller 19 pass + 1 skip; Config C (+SECNET 0.2.7): 4/4; 0 warnings; smoke clean.
- `encryptedVaultStorage`: on-disk blob is not SQLite, no `SQLite format 3` header, no plaintext secrets; wrong password rejected; correct password restores theme/identity.

## 2026-12-20 (workspace vault persistence)
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; core_unit 42 passed; controller_unit 21 passed (SECNET config); smoke clean.

## 2026-12-20 (message bodies)
- Config C: 0 warnings; controller_unit 22 passed; CTest 4/4; message body absent from vault file plaintext, restored on unlock.

## 2026-12-20 (document persistence + libsecnet 0.2.22)
- libsecnet `d7789aa` v0.2.22: build PASS, 16/16.
- Config C (BENC 1.11.0 + SECNET 0.2.22): build 0 warnings, CTest 4/4; controller 23 passed; smoke clean.

## 2026-12-20 (keyring)
- Live Secret Service probe: store=1 lookup=1 clear=1.
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; controller_unit 24 passed (C); smoke clean.

## 2026-12-20 (workspace file-content encryption)
- `workspaceFileContentEncrypted`: PASS. Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; controller_unit 25.

## 2026-12-20 (auto-lock, clipboard, libsecnet 0.2.24)
- libsecnet `66ffbf2` v0.2.24: build PASS, 19/19.
- Config A/B/C: 0 warnings; 3/3, 3/3, 4/4; core_unit 43; controller_unit 26; smoke clean.
- Tests: `autoLockTimeoutLocksVault`, `clipboardGuardOwnership`.

## 2026-12-21 (libsecnet 0.2.26 verification, Securitor-side)
- Upstream: tag v0.2.26 -> commit 09cc7e8 (HEAD 8e44e22); installed prefix `/tmp/kilo/inst26`; 72 exported SECNET_API symbols.
- Securitor config C (BENC 1.11.1 + secnet 0.2.26): build 0 warnings; CTest 4/4.
  - core_unit: PASS; controller_unit: 28 passed, 0 failed, 0 skipped; gui_smoke: PASS.
  - secnet_transport: 8 passed (availability, tlsMessageAndFileRoundTrip, lanDiscoveryLoopback, relayTlsMessageRoundTrip, relayRejectsWrongSecret, pinnedConnectRejectsMismatch).
- BENC upstream working tree has uncommitted benc_mlkem.h + src (ML-KEM-512/768/1024) — not committed/released; B-004 remains OPEN and no ML-KEM claim is made.

## 2026-12-21 (messaging transport->model integration)
- `commTransportMessageIntegration`: PASS — offline `commSendMessage` stays Queued; inbound transport frame (`peerInjectMessageForTest` via shared handler) attaches to active conversation as Delivered, persisted encrypted; fresh controller after lock/unlock restores contact, conversation and both messages.
- Build note: BENC dependency working tree `/home/.../benc` currently contains uncommitted ML-KEM work whose prebuilt `libbenc.a` returns BENC_E_INVALID_ARG for `benc_encrypt`; used read-only exported release `v1.11.1` at `/tmp/benc-111` (encrypt works). BENC repo not modified.
- Config C (BENC v1.11.1 export + secnet 0.2.26): 0 warnings; CTest 4/4; controller_unit 29 passed; secnet_transport 8/8; smoke PASS.

## 2026-12-21 (clipboard ownership, deterministic message restore)
- `clipboardOwnershipTracking`: PASS — external clipboard replacement releases ownership and cancels auto-clear (content survives); owned content auto-cleared after timeout; controller tests run under `QTEST_MAIN` with `QT_QPA_PLATFORM=offscreen`.
- `commTransportMessageIntegration`: deterministic after `CommunicationStoreSqlite::load` orders by `timestamp, rowid`.
- Config C (BENC v1.11.1 export + secnet 0.2.26): 0 warnings; CTest 4/4; controller_unit 30 passed, 0 failed, 0 skipped; secnet_transport 8/8; smoke PASS.

## 2026-12-21 (live two-controller loopback messaging)
- `liveTransportMessagingLoopback`: PASS — real TLS handshake (loopback), client `commSendMessage` -> client state Sent; server receives inbound via transport timer path -> Delivered, persisted and restored after lock/unlock. Retry loop for handshake scheduling races.
- Config C: CTest 4/4, controller_unit 31 passed 0 failed 0 skipped; secnet_transport 8/8; 0 warnings; 3 consecutive runs stable.

## 2026-12-21 (message retry/resend + state UI)
- `commTransportMessageIntegration` extended: offline `commRetryMessage` refused (stays Queued), unknown id refused.
- `liveTransportMessagingLoopback` extended: queued message retried over live session -> Sent; already-sent retry refused; second send -> Sent; server receives both (Delivered) restored after lock/unlock.
- Config A 4/4; B 3/3; C 4/4; controller_unit 31 passed; secnet_transport 8/8; 0 warnings.

## 2026-12-21 (T-028 file permission hardening)
- `atomicWriteAndLogPermissions`: PASS — writeFileAtomic and log file have no group/other permission bits; core_unit 44 passed.
- Config A 4/4; B 3/3; C 4/4; controller_unit 31; secnet_transport 8/8; 0 warnings.

## 2026-12-21 (BENC v2.0.0 migration)
- BENC v2.0.0 (tag v2.0.0, commit bc7f688) exported read-only via `git archive HEAD` to `/tmp/benc-200-src`, built/installed to `/tmp/benc-200-inst` (CMake package 2.0.0).
- Config C (BENC 2.0.0 + secnet 0.2.26): configure finds `benc 2.0.0` `benc::benc` and `libsecnet 0.2.26`; build 0 warnings; CTest 4/4.
  - `core_unit`: 45 passed, 0 failed, 0 skipped (incl. `bencEncryptDecryptRoundTrip` asserting container v7 path, `bencMlkemHybridRoundTrip` all parameter sets + key format + rejection cases).
  - `controller_unit`: 31 passed; `secnet_transport`: 8 passed; `gui_smoke`: PASS.
- Config A (no deps): 3/3; Config B (BENC 2.0.0 only): 3/3; 0 warnings.

## 2026-12-21 (T-031 ML-KEM key-file workflow)
- `mlkemKeyFileHybridWorkflow`: PASS — controller key generation (ML-KEM-768 base64 key files), overwrite refusal, invalid bits, identical paths, hybrid encrypt (container v7, mode 2, param set 768), wrong password and wrong secret key refusal with no output file, successful round-trip, password-only/hybrid cross-mode refusal.
- Config A 3/3; B 3/3; C 4/4; controller_unit 32 passed; core_unit 45 passed; 0 warnings.

## 2026-12-21 (Stage 2 large-file evidence)
- `largeFileTransferLoopback` (secnet_transport): PASS — 100 MiB TLS loopback file transfer, SHA-256 equal; max RSS 20,088 KB; 2.6 s.
- `fileEncryptionOver16MiB` (controller): PASS — 20 MiB password + hybrid ML-KEM encrypt/decrypt, SHA-256 equal; 65 MiB refused (no output); max RSS 64,940 KB.
- Config C (BENC 2.0.0 + secnet 0.2.26): CTest 4/4; secnet_transport 9 cases; controller_unit 33.

## 2026-12-21 (Stage 3 QR pairing)
- `pairingStateMachine` (core_unit): PASS — payload validation, token verify/replay/expiry/cancel/reject, one-time semantics.
- `qrCodeRoundTrip` (core_unit): PASS — OpenCV QR PNG encode/decode round-trip, malformed input rejection.
- `pairingControllerWorkflow` (controller_unit): PASS — offer TTL, QR save/import, wrong/malformed token ignored, one-time accept, ACK pairing, vault persistence, revoke.
- Config A 3/3; B 3/3; C 4/4 (core 47, controller 34, secnet 9, smoke); 0 warnings.

## 2026-12-21 (CI + sanitizers)
- GitHub Actions workflow `.github/workflows/ci.yml`: NOT RUN remotely in this environment (config only).
- Local ASan/UBSan Config A: build PASS; CTest 3/3.

## 2026-12-21 (platform guards + rebuilt deps)
- BENC v2.0.0 export `/tmp/benc-200-inst` and libsecnet v0.2.26 export `/tmp/sn26-inst` rebuilt (previous /tmp prefixes missing).
- Config A 3/3, B 3/3, C 4/4; core_unit 47; controller_unit 34; 0 warnings.

## 2026-12-21 (QML pairing binding fix, packaging)
- gui_smoke PASS with no QML TypeErrors (built + installed binary). CPack TGZ/DEB generated from Config C; install layout smoke PASS.

## 2026-12-21 (full ASan/UBSan)
- Config C (BENC 2.0.0 + secnet 0.2.26) Debug ASan/UBSan: build PASS; CTest 4/4; no sanitizer reports.

## 2026-12-21 (Stage B libsecnet v0.3.2)
- libsecnet v0.3.2 (tag v0.3.2, commit e167b04) built/installed from read-only export `/tmp/sn32-inst`; upstream CTest 22/22 PASS.
- Config C (BENC 2.0.0 + libsecnet 0.3.2 + OpenCV 4.10): configure finds `libsecnet 0.3.2` and `benc 2.0.0`; build 0 warnings; CTest 4/4.
  - `secnet_transport`: 12 passed (availability runtime version 0.3.2 assertion, TLS message/file, LAN discovery, relay/auth, pin mismatch, 100 MiB transfer, async pause/resume/cancel, IPv6 connect/listen, IPv6 discovery + dedupe).
  - `controller_unit`: 34 passed; `core_unit`: 47 passed; `gui_smoke`: PASS.

## 2026-12-21 (Stage D messaging reliability)
- `liveTransportMessagingLoopback`: PASS with envelope/ACK semantics (client Delivered only after ACK; duplicate inbound envelope ignored; persistence intact).
- `communicationModelBasics`: PASS with `appendMessageWithId` duplicate rejection.
- Config C: CTest 4/4; controller 34; core 47; secnet 12; 0 warnings.

## 2026-12-21 (tamper + fuzz sweep)
- `tamperedContainerRejectedAndFuzzSweep`: PASS (core_unit 48 passed).

## 2026-12-21 (SMS .bct payload)
- `smsBctPayloadWorkflow`: PASS — encrypt-to-fragments round-trip, fragment invariants, wrong password/duplicate/missing/corrupt rejection, empty input refusal.

## 2026-12-21 (Stage K sanitizers + packaging with libsecnet 0.3.2)
- Config C Debug ASan/UBSan: build PASS, CTest 4/4.
- TSan Config A: build PASS; CTest 2/3 fail due to races inside uninstrumented Qt/libdbus; no Securitor-source race frame. NOT counted as passing.
- CPack TGZ/DEB generated; installed binary smoke PASS.

## 2026-12-21 (libsecnet v1.0.0)
- libsecnet v1.0.0 annotated tag (4636918) export built/installed `/tmp/sn100-inst`; upstream CTest 25/25.
- Config C (BENC 2.0.0 + secnet 1.0.0 + OpenCV): build 0 warnings; CTest 4/4; core 48; controller 37; secnet_transport 13 (incl. asyncFileTransferResumeAfterCancel); gui_smoke PASS.
- Old-version rejection: CMake with `/tmp/sn32-inst` (0.3.2) warns "libsecnet >= 1.0.0 not found", secnet disabled; no secnet_transport test registered.

## 2026-12-21 (encrypted crash recovery + libsecnet v1.0.0 ASan)
- `encryptedCrashRecovery`: PASS — sealed draft persisted, no plaintext in vault file, recover/discard/save-clear.
- Config C (BENC 2.0.0 + libsecnet 1.0.0 + OpenCV): CTest 4/4; controller 38; secnet 13; core 48; ASan/UBSan 4/4.

## 2026-12-21 (TSan isolation + CI)
- TSan Config A `core_tests`: clean (0 ThreadSanitizer warnings). `controller_tests` under TSan: warnings only in uninstrumented Qt/libdbus; no `src/` frame. External-tooling limitation documented, not suppressed.
- Remote GitHub Actions: initial runs failed at checkout (SHA-256 object format vs actions/checkout SHA-1; then corrected); workflow updated to init sha256 and fetch ref.

## 2026-12-21 (remote CI)
- GitHub Actions run 50919970728 at HEAD 3f4610c: SUCCESS all 3 jobs (linux-core, linux-full with BENC v2.0.0 + libsecnet v1.0.0, linux-sanitizers ASan/UBSan). Not a platform-runtime claim beyond Linux x86_64.

## 2026-12-21 (v1.0.0 packaging)
- Config C 4/4; `securitor --version` -> "Securitor 1.0.0"; CPack TGZ/DEB 1.0.0; install smoke PASS.

## 2026-12-21 (remote CI at de4890a)
- GitHub Actions run 50922439239: SUCCESS 3/3 jobs (linux-core, linux-full, linux-sanitizers).

## 2026-12-21 (async resume test determinism fix)
- `asyncFileTransferResumeAfterCancel`: 64 MiB payload; cancel issued only after `.part` has data; 3x standalone + 2x full Config C 4/4 PASS.

## 2026-12-21 (remote CI green at d55aea3)
- GitHub Actions run 50926274803: SUCCESS 3/3 jobs.

## 2026-12-21 (secret hygiene + Windows keyring syntax check)
- Config C 4/4 after buffer wipes; mingw syntax-only compile of Windows keyring path PASS (not a Windows build/runtime).

## 2026-12-21 (CI 4 jobs)
- GitHub Actions run 50929565613 at 8321498: SUCCESS 4/4 (core, full+install smoke, TSan core, ASan/UBSan).

## 2026-12-22 (cross-compile checks)
- mingw x86_64: 14/22 Qt-free core sources compile to objects; 8 need mingw sqlite3 headers. No link/runtime.
- aarch64: unavailable toolchain, not attempted.

## 2026-12-22 (recovery draft removal durability)
- `encryptedCrashRecovery` extended: after save + lock/unlock, fresh controller reports no recovery draft. Config C 4/4.

## 2026-12-22 (discard tab clears recovery draft)
- `encryptedCrashRecovery` extended: discard modified tab clears sealed recovery draft. Config C 4/4.

## 2026-12-22 (final local matrix at 7709922)
- Config A 3/3; Config B 3/3; Config C 4/4 (core 48, controller 38, secnet 13); 0 warnings; remote CI run 50934952930 4/4.

## 2026-12-22 (packaged DEB)
- Extracted DEB: `--version` 1.0.0, `--smoke` PASS with Qt 6.12.1 on LD_LIBRARY_PATH; note DEB Depends reflects host system Qt 6.10.2 (documented limitation).

## 2026-12-22 (self-contained Qt bundle)
- `-DSECURITOR_BUNDLE_QT=ON`: install + extracted DEB `--version`/`--smoke` PASS with empty `LD_LIBRARY_PATH`; CPack TGZ+DEB (52 MB) generated. Default build Config C 4/4, 0 warnings.

## 2026-12-22 (default packaging + Config A/B at e76d2df CMake)
- Default (non-bundled) CPack TGZ/DEB 1.0.0 generated (DEB shlibdeps ON); Config A 3/3, Config B 3/3, 0 warnings.

## 2026-12-22 (tab-switch recovery flush)
- `encryptedCrashRecovery` extended: tab switch flushes pending draft. Config C 4/4.

## 2026-12-22 (recovery draft retained until save/discard)
- `encryptedCrashRecovery` extended: recover + lock/unlock before save -> draft still present. Config C 4/4.

## 2026-12-22 (background-tab discard keeps active draft)
- `encryptedCrashRecovery` extended: background-tab discard preserves active-tab draft. Config C 4/4.

## 2026-12-22 (replaceAll schedules recovery)
- `encryptedCrashRecovery` extended: replaceAll triggers recovery draft. Config C 4/4.

## 2026-12-22 (pairing expiry + transfer state checks)
- `pairingStateMachine` extended (stateAtConst); Config C 4/4.

## 2026-12-22 (pairing expiry UI refresh)
- Config C 4/4; peer timer emits peerChanged on pairing state transition.

## 2026-12-22 (lock flushes recovery, stops peer session)
- `encryptedCrashRecovery` extended: lock with pending draft seals it. Config C 4/4.

## 2026-12-22 (peer state cleared on stop/lock)
- `revokedDeviceBlocksSending` extended: lock clears peer fingerprint/state. Config C 4/4.

## 2026-12-22 (message body bounds)
- `commTransportMessageIntegration` extended: empty/oversized message refusal. Config C 4/4.

## 2026-12-22 (identity/contact bounds)
- `communicationModelBasics`: bounds rejection. Config C 4/4.

## 2026-12-22 (plaintext write failure cleanup)
- `tamperedContainerRejectedAndFuzzSweep` extended; Config C 4/4.

## 2026-12-22 (SMS fragment total cap)
- `tamperedContainerRejectedAndFuzzSweep` extended with huge-total fragment; Config C 4/4.

## 2026-12-22 (editor content cap)
- `encryptedCrashRecovery` extended: 17 MiB paste refused. Config C 4/4.

## 2026-12-22 (auto-lock reschedule + stale label)
- `autoLockTimeoutLocksVault` PASS; Config C 4/4.

## 2026-12-22 (clipboard interval change)
- `clipboardOwnershipTracking` extended; Config C 4/4.

## 2026-12-22 (settings persist on change)
- `settingsPersistOnChange`: PASS — settings survive restart without explicit save. Config C 4/4.

## 2026-12-22 (workspace metadata rollback)
- `workspaceFailureInjectionMorePaths` extended: create folder / rename persist failure rolls back. Config C 4/4.

## 2026-12-22 (comm metadata rollback)
- `commMetadataPersistRollback`: PASS. Config C 4/4.

## 2026-12-22 (libsecnet v1.0.3)
- Export f98b2ba built `/tmp/sn103-inst`; upstream 27/27; Config C 4/4 (secnet 13, controller 40, core 48, smoke); 0 warnings.

## 2026-12-22 (vault document persist rollback)
- `workspaceFailureInjectionMorePaths` extended: saveDocumentToVault persist failure leaves no phantom doc. Config C 4/4.

## 2026-12-22 (vault document delete rollback)
- `workspaceFailureInjectionMorePaths` extended: removeVaultDocument persist failure restores row. Config C 4/4.

## 2026-12-22 (final matrix at 7311810 / code 74ab955)
- Config A 3/3; Config B 3/3; Config C 4/4; ASan/UBSan Config C 4/4 with libsecnet v1.0.3; 0 warnings; remote CI 50989603916 SUCCESS 4/4.

## 2026-12-22 (aboutToQuit vault flush)
- Config C 4/4; gui_smoke PASS with aboutToQuit lock.

## 2026-12-22 (pairing persistence rollback)
- `pairingControllerWorkflow` extended: revoke persist failure rolls back. Config C 4/4.

## 2026-12-22 (message persist-before-send)
- `commTransportMessageIntegration` extended: send persist failure refuses send. Config C 4/4.

## 2026-12-22 (lock clears peer log/session info)
- Config C 4/4.

## 2026-12-22 (encoding dirty + discard pending timer)
- `encryptedCrashRecovery` extended. Config C 4/4.

## 2026-12-22 (recovered draft preservation)
- `encryptedCrashRecovery` extended: unrelated save does not delete sealed recovered draft. Config C 4/4.

## 2026-12-22 (BENC v2.1.1 streaming)
- BENC v2.1.1 export (v2.1.1, 4a44c3a) built read-only to /tmp/benc-211-inst.
- Config C: build 0 warnings; CTest 4/4; core 49; controller 41; secnet 13; gui_smoke PASS.
- `bencStreamFileApi`: PASS (v8 magic benc|8|, sizes 0/1/4KiB/1MiB+17, 100 MiB roundtrip SHA-256 equal, wrong password, tampered/truncated rejected without output, v7 legacy decrypt, CLI 2.1.1 interop both directions). Max RSS 78,860 KB, 3.9 s for full test.
- `asyncFileOpProgressAndCancel`: PASS (12 MiB async encrypt/decrypt, cancel leaves no output).
- Config A 3/3, B 3/3.

## 2026-12-22 (BENC v2.1.1 CI + sanitizers)
- Remote CI run 51086190896 (5e2ffe4): SUCCESS 4/4.
- Config C ASan/UBSan (BENC 2.1.1 + libsecnet 1.0.3): build 0 warnings; CTest 4/4.

## 2026-12-22 (CI at ace995d)
- Run 51097335173: SUCCESS 4/4 jobs.

## 2026-12-22 (packaging + install at BENC v2.1.1 HEAD)
- Clean Config C build 0 warnings; CPack `securitor-1.0.0-Linux.tar.gz` + `.deb` generated; installed binary `--version` -> "Securitor 1.0.0"; `--smoke` PASS.

## 2026-12-22 (async hybrid streaming)
- `asyncFileOpProgressAndCancel` extended: hybrid async roundtrip + wrong-key no output. Config C 4/4.

## 2026-12-22 (async status wait fix)
- Config C 4/4 x2 PASS with BENC v2.1.1.

## 2026-12-22 (file-op timer stop + lock cancel)
- Config C 4/4.

## 2026-12-22 (BENC v2.1.2 + libsecnet v1.1.3 + Android keyring)
- libsecnet v1.1.3 export: upstream 31/31.
- Config C (BENC 2.1.2 + libsecnet 1.1.3 + OpenCV): CTest 4/4 (core 49, controller 41, secnet 13, smoke); Config A 3/3; B 3/3; 0 warnings.
- Android keyring branch syntax-checked with NDK clang (not linked/runtime).

## 2026-12-22 (CI 51182026396)
- Run 51182026396 at 144199a: SUCCESS 4/4 jobs (BENC v2.1.2 + libsecnet v1.1.3).

## 2026-12-22 (CI 51183891127)
- Run 51183891127 at 5def6ea: SUCCESS 4/4 jobs.

## 2026-12-22 (Windows cross-build)
- x86_64-w64-mingw32-g++ cross-build of Securitor (Qt 6.10.2 mingw_64, SQLite 3.45 amalgamation, BENC v2.1.2 static): `securitor.exe` produced. Wine runtime hung (not validated). Linux configs re-verified.

## 2026-12-22 (Android cross-build)
- Android arm64: `securitor` ELF aarch64 Android 28 built/linked (Qt Android 6.12, NDK r30, SQLite 3.45, BENC v2.1.2 static). No APK/emulator runtime.

## 2026-12-22 (envelope id bounds)
- commTransportMessageIntegration extended: oversized/invalid peer id envelopes ignored. Config C 4/4.

## 2026-12-22 (Android APK build)
- APK `android-build/securitor.apk` built (x86_64, Qt Android 6.12, NDK r30, SQLite 3.45, BENC v2.1.2 static). Emulator runtime not validated (missing emulator shared lib, no kvm group). Linux Config A 3/3 and C 4/4 pass.

## 2026-12-22 (macOS probe)
- SQLite cross-compiled for macOS x86_64; osxcross linker missing libdispatch.so — macOS build blocked (no Securitor macOS artifact).

## 2026-12-22 (macOS cross-build)
- macOS x86_64: `securitor` Mach-O x86_64 built via osxcross + ld64.lld + Qt 6.10.2 macOS + SQLite 3.45 + BENC v2.1.2 static. No runtime validation.

## 2026-12-22 (Windows test exes)
- Windows core/controller test exes cross-built; Wine run crashes (not validated on Windows).

## 2026-12-22 (Android emulator probe)
- Fresh emulator in /tmp: AVD userdata requires 7.37 GB; insufficient free space; no kvm group. No Android runtime test performed.

## 2026-12-23 (Windows core tests under Wine)
- Static mingw `securitor_core_tests.exe` under Wine: 47 passed, 0 failed, 2 skipped. Not a native Windows validation; controller tests/GUI not validated.

## 2026-12-23 (libsecnet v1.1.7)
- Export 0ca28b9 upstream 31/31; Config C 4/4 (core 49, controller 41, secnet 14, smoke), 0 warnings.
- `asyncTransferFailureDoesNotReportCompletion`: PASS.

## 2026-12-23 (Windows Wine controller tests)
- Static mingw `securitor_controller_tests.exe` under Wine: 36 passed, 0 failed, 5 skipped; `securitor_core_tests.exe`: 47 passed, 0 failed, 2 skipped. Linux Config C 4/4.

## 2026-12-23 (BENC v2.1.11 + retry limit)
- BENC v2.1.11 export built /tmp/benc-2111-inst; Config C 4/4; runtime version assertion; retry-count persistence and 5-attempt limit tested.

## 2026-12-23 (libsecnet v1.1.8)
- Export 0b5105c upstream 31/31; Config C 4/4 (BENC 2.1.11 + libsecnet 1.1.8), 0 warnings.

## 2026-12-23 (CI at 1af304a)
- Run 51238627824: SUCCESS 4/4 jobs; gui_smoke PASS after password-field fixes.


## 2026-12-23 — BENC v2.1.11 + libsecnet v1.1.8 verification

- Config A 3/3, Config B 3/3, Config C 4/4 (core 48+1 skip, controller 41, secnet 14, gui_smoke), ASan/UBSan 4/4.
- CI run 51249375661 SUCCESS 4/4 jobs (BENC v2.1.11 + libsecnet v1.1.8).

## 2026-12-23 - CI at fda45b4 (verified HEAD record)

- Run 51287951329 at HEAD fda45b4: SUCCESS 4/4 jobs (linux-core, linux-full, linux-sanitizers, linux-tsan); later commits are docs/records only.
- Documentation and Circular sync: BENC v2.1.11, libsecnet v1.1.8, honest platform/keyring/threat-model statements, context.json and STATE.md refreshed. No code changes; no fresh local runtime run in this environment.

## 2026-12-26 � native Windows x64 local build

- Native Windows x64, MinGW-w64 GCC 15.1.0, Qt 6.12.1 (mingw_64), Ninja, SQLite 3.49.1, OpenSSL 3.4.1, BENC v2.1.11 (mingw build from read-only tag export), libsecnet v1.1.8 (mingw build from read-only tag export).
- Test certs require an `openssl` CLI on PATH (`C:\Program Files\Git\usr\bin\openssl.exe`, OpenSSL 4.1.0); without it controller/secnet cert tests fail at cert generation only.
- CTest 4/4 PASS: `core_unit` 48 passed / 1 skipped (`qrCodeRoundTrip`: OpenCV QR not built), `controller_unit` 40 passed / 1 skipped (`symlinkOutputRefused`: Windows link is shortcut), `secnet_transport` 14/14, `gui_smoke` PASS.
- `securitor.exe --version` -> `Securitor 1.0.0`. Not a CI run; single-host local run.
