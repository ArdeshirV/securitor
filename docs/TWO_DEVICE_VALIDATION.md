# Two-Device LAN Validation Procedure

Status: **PENDING** — no second physical device/network is available in the
current environment (blocker B-007). Automated loopback tests cover the same
code paths (`secnet_transport`, `liveTransportMessagingLoopback`,
`pairingControllerWorkflow`) but do not prove real LAN interoperability.

## Prerequisites (both devices)
- Securitor built with `BENC_PREFIX` (BENC 2.1.1) and `SECNET_PREFIX` (libsecnet 1.0.3).
- Devices on the same LAN (first run), then on two different networks (second run, see "Across networks").
- TLS certificate/key for the listener (self-signed or local CA) and the CA certificate available on the client.
- Peer SHA-256 fingerprint exchanged out-of-band (e.g. read aloud / printed) for verification.

## Procedure
1. **Unlock** both vaults (password). Confirm `BENC v7` status on the Files page.
2. **Listener (Device A)**: Communications page → start listen with cert/key on a LAN port (e.g. 47888). Note its peer SHA-256 fingerprint.
3. **Client (Device B)**: connect to A's LAN IP/port with the CA cert and server name; verify A's fingerprint via "Verify Fingerprint" and/or "Connect & Pin" with the out-of-band fingerprint. Expect `Connected` on both.
4. **Pairing**: Device A → "Create Pairing Offer" with advertised host + port; "Save QR" (or copy payload). Device B → "Import QR" (or paste payload) → "Send Pairing Hello". Device A shows `Paired`; Device B receives ACK and shows `Paired`; paired device appears in both lists with endpoint + fingerprint.
5. **Messaging**: from B send 3 messages; confirm states `Sent` on B and `Delivered` on A; verify message bodies on disk are not plaintext (vault is BENC-sealed).
6. **Retry**: disconnect B, send message (stays `Queued`), reconnect (listener re-armed), "Retry" → `Sent`; confirm no duplicate delivery on A. Retry an already-sent message is refused.
7. **File transfer**: send a small file and a 100 MiB file from B to A (receiver dir on A); compare SHA-256 on both sides.
8. **Interruption/recovery**: disconnect mid-transfer or kill/restart listener; confirm errors are visible, no partial file is reported as complete, and reconnect works without duplicate messages.
9. **Revoke**: revoke the paired device on either side; confirm it disappears and persists after lock/unlock.
10. **Invalid inputs**: tamper with QR payload (wrong token/expired pasted payload/malformed) — must be rejected without pairing; wrong secret key fails.
11. **Session cleanup**: disconnect/stop both; lock vaults; confirm clipboard cleared and auto-lock works.

## Across networks
Repeat steps 1–9 via the authenticated relay (`peerStartRelay` on A, `peerConnectRelay` on B with room + shared secret) — wrong secret must be rejected; or via a routable endpoint. Record network environment (NAT/no NAT, ports).

## Evidence to record in `.circular/TESTS.md`
- Device models/OS versions, network topology, commit hash, BENC/libsecnet versions.
- Per-step results (PASS/FAIL), message order and state, SHA-256 of transferred files, errors observed, timestamps.

## Known limitations relevant to validation
- Workspace import is capped at 16 MiB (whole sealed vault snapshot); File Encryption streams via BENC v2.1 (container v8), legacy v5/v6/v7 decrypt capped at 64 MiB.
- QR payload exchange requires a TLS connection for the token hello; LAN discovery is unauthenticated and must not be used as trust.
