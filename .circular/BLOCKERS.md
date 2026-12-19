# Blockers

## B-001 — BENC public API not exported/committed
- Affected dependency: BENC (`ArdeshirV/benc`), libbenc VERSION 1.9.5, HEAD `2f21172`, inspected 2026-12-19.
- Required capability: content encrypt/decrypt memory API (`benc_encrypt`, `benc_decrypt`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free*`, opts init, status/error strings).
- Existing inspected state:
  - `libbenc/include/benc/benc.h` declares the API (untracked/ignored by BENC `.gitignore` pattern `benc` — `git check-ignore` confirms `libbenc/include/benc/benc.h`).
  - `git ls-files libbenc` shows no `include/` files tracked.
  - `libbenc/src/benc.c` contains only CLI implementation; `nm -g libbenc/dist/native/libbenc.a` after building showed only `benc_main`, `benc_random`, codec/tar/kem internals — NONE of the public API symbols.
  - `benc_fs.h` (file/dir API documented in README) is absent from `include/benc/`.
- Evidence command: `nm -g libbenc/dist/native/libbenc.a | grep -E "benc_(encrypt|decrypt|buf_free|container_info|selftest|version|abi_version|encrypt_opts_init)"` → empty.
- Why Securitor cannot proceed: cannot implement content encryption without verified BENC public API; duplicating crypto is forbidden.
- Expected input: a BENC release whose tracked public headers and built library export the declared API (and filesystem API if streaming file operations are required).
- Impact: Milestone 4 (BENC integration), encrypted workspace, file encryption, SMS/communication payload encryption blocked.
- Independent work continues: core, UI shell, editor, settings, tests, persistence foundation, platform adapters not requiring crypto.

## B-002 — libsecnet missing networking capabilities (expected, in-progress dependency)
- Affected dependency: libsecnet 0.1.0, committed HEAD `27496ff` (verified build + CTest 2/2 PASS in temp export).
- Missing required capabilities: TLS/secure session, discovery, peer identity/session management, message/file transfer, resume, relay/NAT, async event loop.
- Available verified: core context API, framing header codec, POSIX TCP listen/connect/send/recv.
- Impact: Milestone 7-9 communication features blocked; independent Securitor work continues.
- Note: dependency working tree had uncommitted WIP that fails to build (`src/core/time.c`, `test_async.c`); Securitor uses only committed HEAD interface and reports feature unavailability honestly.
