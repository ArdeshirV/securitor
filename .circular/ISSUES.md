# Issues

| ID | Priority | Problem | Status |
|---|---|---|---|
| B-003 | P0 | BENC ChaCha20 partial-block defect. FIXED upstream in v1.11.0 (ed56487); verified probe/selftest/round-trip. | RESOLVED |
| I-01 | P2 | RTF formatting beyond text/paragraphs/tabs/Unicode not preserved (no tables/images/styles). | ACCEPTED LIMITATION |
| I-02 | P2 | Workspace in-memory only; no encrypted persistence (B-003). | BLOCKED |
| I-03 | P2 | libsecnet discovery/relay APIs not wired to UI. | OPEN |
| I-04 | P2 | Loopback only verified for TLS transport; no LAN/WAN. | NOT VERIFIED |
| I-05 | P3 | Platform adapters pending; Linux desktop entry/icon + CPack TGZ/DEB + keyring done. | PARTIAL |
| I-10 | P2 | External modification guard implemented (refuse overwrite unless forced). | CLOSED |
| I-06 | P2 | Clipboard safe-clear guard implemented (ownership compare, timer, lock clear); copy-to-clipboard from editor still manual. | PARTIAL |
| I-07 | P2 | libsecnet CMake package target `secnet::secnet` now preferred (verified 0.1.1), legacy fallback retained. | CLOSED |
| I-08 | P2 | Editor encoding selection implemented (UTF-8/UTF-16LE/BE/Latin-1 detect + save + lossless guard). | CLOSED |
| I-09 | P2 | Fingerprint confirmation + reconnect + certificate-pinned connect + pairing code implemented; QR pairing not implemented. | PARTIAL |

| I-11 | P2 | Linux keyring (Secret Service) integration for vault password. | RESOLVED |