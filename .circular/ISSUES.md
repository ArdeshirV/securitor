# Issues

| ID | Priority | Problem | Status |
|---|---|---|---|
| B-003 | P0 | BENC v1.10.0 `benc_chacha20_xor` reads uninitialized keystream for final partial block (<64-byte-multiple payloads). Verified; patched temp copy fixes. | OPEN (upstream) |
| I-01 | P2 | RTF formatting beyond text/paragraphs/tabs/Unicode not preserved (no tables/images/styles). | ACCEPTED LIMITATION |
| I-02 | P2 | Workspace in-memory only; no encrypted persistence (B-003). | BLOCKED |
| I-03 | P2 | libsecnet discovery/relay APIs not wired to UI. | OPEN |
| I-04 | P2 | Loopback only verified for TLS transport; no LAN/WAN. | NOT VERIFIED |
| I-05 | P3 | No platform adapters (Android Keystore, Keychain, Windows packaging). | NOT STARTED |
| I-06 | P3 | Clipboard encrypt/clear not implemented (B-003). | BLOCKED |
| I-07 | P2 | libsecnet CMake package target `secnet::secnet` not yet used; manual SECNET_ROOT/SECNET_LIBRARY path only. | OPEN |
| I-08 | P2 | Editor encoding selection not implemented. | OPEN |
| I-09 | P2 | Peer pairing/fingerprint confirmation workflow minimal. | OPEN |
