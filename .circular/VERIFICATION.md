# Verification

Authoritative evidence is `TESTS.md` and `JOURNAL.md`.
Latest (2026-12-21, verified HEAD `16f97c4` / code `82e2345`):
- Dependencies: BENC v2.0.0 (tag `v2.0.0`, commit `bc7f688`) exported/built to `/tmp/benc-200-inst`; libsecnet v0.2.26 (tag `v0.2.26`, commit `8e44e22`) exported/built to `/tmp/sn26-inst`; neither dependency repo modified.
- Config A (no deps): build PASS 0 warnings; CTest 3/3.
- Config B (BENC 2.0.0): build PASS 0 warnings; CTest 3/3.
- Config C (BENC 2.0.0 + libsecnet 0.2.26 + OpenCV 4.10 QR): build PASS 0 warnings; CTest 4/4 (core_unit 47, controller_unit 34, secnet_transport 9, gui_smoke).
- Full Config C Debug ASan/UBSan (`-fsanitize=address,undefined`, `ASAN_OPTIONS=detect_leaks=0`): build PASS, CTest 4/4, no sanitizer reports.
- QML smoke clean (built and installed binary, no TypeErrors). CPack TGZ + DEB generated; install layout smoke PASS.
- Commit history for this stage: `d2c798a` (BENC 2.0.0 migration), `2dd45df` (ML-KEM key workflow), `6dd95a2` (large-file evidence), `dbc550e` (QR pairing), `a002444` (CI), `3160a2a` (platform guard), `d0a36a0` (validation/threat docs), `82e2345` (QML properties), `16f97c4` (sanitizer record).
- Remote: `origin/main == HEAD` (fetch-verified after each push; intermittent DNS retried).
- Dependency repos untouched. Tooling note: export `LD_LIBRARY_PATH=<Qt>/lib` for rcc/tests; clean build directories if Qt temp artifacts cause segfaults.
