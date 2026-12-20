# Verification

Authoritative evidence is `TESTS.md`.
Latest (2026-12-20):
- Config A (no deps): build PASS, 0 warnings, CTest 3/3.
- Config B (BENC_ROOT): build PASS, 0 warnings, CTest 3/3 (BENC tests skip: probe detects B-003).
- Config C (SECNET_ROOT/SECNET_LIBRARY): build PASS, 0 warnings, CTest 4/4 (`secnet_transport` loopback TLS 1.3 message+file, `core_unit`, `controller_unit`, `gui_smoke`).
- libsecnet HEAD f284a9f: clean build, 12/12 tests.
- Dependency repos untouched.
