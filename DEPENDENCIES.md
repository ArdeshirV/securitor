# Dependencies

## BENC (`ArdeshirV/benc`)
- Local checkout: `/home/asohishn/Documents/Projects/C-C++/Plain C++/benc`
- Version: `libbenc/VERSION` = 1.9.5
- HEAD inspected: `2f211729930b7602cd667c9a82dad71c408f98a4`
- Public header inspected: `libbenc/include/benc/benc.h` (declares memory API: `benc_encrypt`, `benc_decrypt`, `benc_encrypt_string`, `benc_decrypt_string`, `benc_container_info`, `benc_buf_free`, etc.).
- **Finding (2026-12-19):** `libbenc/include/` is untracked/ignored by BENC's `.gitignore` (`benc` pattern matched `benc/`), and the committed library source `libbenc/src/benc.c` defines only `benc_main` and `benc_random`. Building `libbenc/dist/native/libbenc.a` produced zero of the declared public API symbols (`nm -g` verified NONE).
- **Consequence:** Securitor cannot integrate BENC content encryption. Blocker recorded in `.circular/BLOCKERS.md` (B-001).
- Filesystem APIs (`benc_fs.h`) documented in README are also absent from the header directory.
- Note: building in the BENC checkout generated `libbenc/build/` and `libbenc/dist/`; these generated outputs were removed (no tracked/source files changed). Avoid building inside dependency repos.

## libsecnet (`ArdeshirV/secnet`)
- Local checkout: `/home/asohishn/Documents/Projects/C-C++/Plain C++/secnet`
- Version: 0.1.0 (`SECNET_VERSION_STRING`), ABI 1
- HEAD inspected: `27496ff`
- Verified from committed HEAD (exported via `git archive HEAD` to a temporary directory, built out-of-tree):
  - Library builds cleanly; CTest 2/2 PASS (`core_unit`, `tcp_integration`).
  - Public API includes version/config/context/events, `secnet_frame_encode/decode`, TCP `listen/accept/connect/send/recv/close`.
  - NOT available in HEAD: TLS, peer/session management, discovery, file transfer, relay, async event loop, threading.
- Working tree currently contains uncommitted WIP touching CMake/sources/tests and does not build (`src/core/time.c` missing feature macro under `-std=c11`, `test_async.c` needs POSIX macros). Securitor does not depend on or modify that WIP.
- Securitor adapter: `src/infrastructure/secnet_adapter.*` optional, reports capability/availability honestly; no network features implemented yet.

## Update process
When the user authorizes a dependency update, inspect the new public interface, update only Securitor's adapter/build configuration and tests, and record verification in `.circular/TESTS.md`. Never edit dependency repositories.
