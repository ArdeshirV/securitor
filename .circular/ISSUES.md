# Issues

| ID | Priority | Problem | Status |
|---|---|---|---|
| B-003 | P0 | BENC v1.10.0 `benc_chacha20_xor` reads uninitialized keystream for final partial block. Verified; Securitor probe now deterministic differential test. Patched temp copy fixes. | OPEN (upstream) |
| I-01 | P2 | RTF formatting beyond text/paragraphs/tabs/Unicode not preserved (no tables/images/styles). | ACCEPTED LIMITATION |
| I-02 | P2 | Workspace in-memory only; no encrypted persistence (B-003). | BLOCKED |
| I-03 | P2 | libsecnet discovery/relay APIs not wired to UI. | OPEN |
| I-04 | P2 | Loopback only verified for TLS transport; no LAN/WAN. | NOT VERIFIED |
| I-05 | P3 | Platform adapters pending; Linux desktop entry/icon + CPack TGZ/DEB done (verified). | PARTIAL |
| I-10 | P2 | External modification guard implemented (refuse overwrite unless forced). | CLOSED |
| I-06 | P3 | Clipboard encrypt/clear not implemented (B-003). | BLOCKED |
| I-07 | P2 | libsecnet CMake package target `secnet::secnet` now preferred (verified 0.1.1), legacy fallback retained. | CLOSED |
| I-08 | P2 | Editor encoding selection implemented (UTF-8/UTF-16LE/BE/Latin-1 detect + save + lossless guard). | CLOSED |
| I-09 | P2 | Fingerprint confirmation + reconnect + certificate-pinned connect + pairing code implemented; QR pairing not implemented. | PARTIAL |
