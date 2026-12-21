# Blockers

## B-001 — RESOLVED: BENC public API available
- Superseded by BENC v2.0.0 integration (see B-004/B-005 resolutions below).

## B-002 — RESOLVED: libsecnet builds and is integrated
- libsecnet v0.2.26 (tag `v0.2.26`, commit `8e44e22`) integrated via `secnet::secnet` CMake package; Securitor `secnet_transport` 8/8 and controller live two-controller loopback pass.
- Remaining: real LAN/WAN and physical two-device validation (environment blocker, not library API).

## B-003 — RESOLVED: BENC ChaCha20 partial-block defect fixed upstream
- Fixed in BENC v1.11.0; v2.0.0 includes the fix and passes functional probe. The obsolete ChaCha20 probe was removed from `BencAdapter` and replaced with a functional encrypt/decrypt/v7 probe.

## B-004 — RESOLVED: BENC FIPS 203 ML-KEM released in v2.0.0
- BENC v2.0.0 (tag `v2.0.0`, commit `bc7f688`) implements FIPS 203 ML-KEM-512/768/1024 via vendored mlkem-native v2.1.0, removes the legacy Kyber API, and writes container format v7.
- Securitor migrated (Stage 1): `BencAdapter` uses `<benc/benc_mlkem.h>` (`mlkemGenerateKeyPair`, hybrid encrypt/decrypt, key parse/encode), CMake requires `find_package(benc 2.0.0 CONFIG)` / `BENC_VERSION_MAJOR == 2`, container version 7 verified, legacy Kyber v5/v6 containers rejected with a clear unsupported-format message.
- Evidence: `bencMlkemHybridRoundTrip` (all three parameter sets, key encoding, wrong password/key rejection, mismatched key rejection, legacy rejection) PASS; Config A 3/3, B 3/3, C 4/4; 0 warnings.
- Remaining product work (not blocked): user-facing PQ key-file workflow (key generation / key file selection in controller + UI) is backlog T-031.

## B-005 — RESOLVED: BENC working tree/HEAD consistent at v2.0.0
- BENC HEAD `bc7f688` (origin/main clean) builds from read-only `git archive HEAD` export into `/tmp/benc-200-inst`; `benc_encrypt` works; container v7; ML-KEM API present.
- Local BENC working tree contains README-only edits (not part of the build); Securitor never builds inside or modifies the dependency repository.

## B-006 — BENC v2.0.0 has no public streaming/file API (OPEN)
- Affected dependency: BENC (`ArdeshirV/benc`) v2.0.0 memory API (`benc_encrypt`, `benc_decrypt`, `benc_encrypt_into`, `benc_decrypt_into`, progress callback in opts) takes whole input/output buffers; no public streaming/chunked file API and no random-access container encryption is exposed by public headers. The BENC CLI has file operations but is not a linkable library API.
- Impact: Securitor `FileEncryption::encryptFile/decryptFile` and workspace file encryption load whole files into memory; workspace files > 16 MiB are refused.
- Securitor does not implement a private chunked container format or duplicate crypto. Note: `benc_encrypt_opts.progress` exists in the header but the v2.0.0 memory API (`benc_encrypt`/`benc_decrypt`) does not invoke it in the inspected source (grep: progress is only used by CLI/tar/codec paths), so progress/cancellation for memory encryption cannot be relied on from the public memory API. `benc_limits` can bound input/output sizes.
- Upstream needed: public streaming/file encryption API (or documented bounded-memory API). Continue independent work.

## B-007 — Real two-device LAN validation pending (environment)
- No second physical device/network available in this environment. Automated loopback integration tests and documented manual validation procedure provided; physical validation not performed.
