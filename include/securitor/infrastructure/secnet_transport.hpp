#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace securitor::infrastructure {

struct SecnetTlsParams {
    std::string caFile;       // client: CA bundle path (PEM)
    std::string certFile;     // server (or mTLS client) certificate
    std::string keyFile;      // server (or mTLS client) private key
    std::string serverName;   // optional SNI / expected host name
    std::string pinnedFingerprint; // optional SHA-256 hex pin
    bool requireClientCert = false; // server: require and verify a client certificate
};

struct SecnetDiscoveredPeer {
    std::string peerId;
    std::string host;
    uint16_t port = 0;
    uint64_t lastSeenMs = 0;
};

struct SecnetTransferProgress {
    uint64_t transferred = 0;
    uint64_t total = 0;
    std::string state; // Created/Negotiating/Active/Paused/Verifying/Completed/Cancelled/Failed
    bool active = false;
};

struct SecnetEvent {
    enum class Type { State, Message, FileReceived, Error, PeerDiscovered, FileProgress };
    Type type = Type::State;
    std::string message;      // state name, received text, or error text
    std::string detail;       // e.g. peer fingerprint
    int code = 0;
};

// Qt-free libsecnet client/server transport.
// A single worker thread owns the secnet_context_t and every handle so the UI
// thread never performs blocking network I/O (libsecnet is single-threaded per
// context). Events are delivered through an internal queue drained by pollEvents().
class SecnetTransport {
public:
    SecnetTransport();
    ~SecnetTransport();
    SecnetTransport(const SecnetTransport &) = delete;
    SecnetTransport &operator=(const SecnetTransport &) = delete;

    static bool available();
    static std::string unavailableReason();

    bool start(std::string *error = nullptr);
    void stop();
    bool running() const;

    // Server: listen on port (bindHost default "0.0.0.0"; "::" / "::1" for IPv6,
    // link-local hosts may carry a "%ifname" zone). Accepts one connection and
    // establishes TLS.
    bool listen(uint16_t port, const SecnetTlsParams &tls, std::string *error = nullptr,
                const std::string &bindHost = "0.0.0.0");
    // Client: connect, create peer, start TLS 1.3 and establish a session.
    bool connect(const std::string &host, uint16_t port, const SecnetTlsParams &tls,
                 uint32_t timeoutMs = 5000, std::string *error = nullptr);

    bool sendMessage(const std::string &text, std::string *error = nullptr,
                     const std::string &correlationId = {});
    bool receiveMessage(uint32_t timeoutMs = 5000, std::string *error = nullptr);

    // File transfer: sender runs one file send; receiver waits for one file to
    // be saved into destDir (existing directory).
    bool sendFile(const std::string &path, uint32_t timeoutMs = 30000,
                  std::string *error = nullptr);
    bool receiveFile(const std::string &destDir, uint32_t timeoutMs = 30000,
                     std::string *error = nullptr);

    // Async file transfer (libsecnet 0.3.2 non-blocking API driven on the
    // worker thread). Completion is reported only when libsecnet reaches its
    // COMPLETED state (which includes SHA-256 verification); never on write.
    bool sendFileAsync(const std::string &path, uint32_t timeoutMs = 300000,
                       std::string *error = nullptr);
    bool receiveFileAsync(const std::string &destDir, uint32_t timeoutMs = 300000,
                          std::string *error = nullptr);
    bool pauseTransfer(std::string *error = nullptr);
    bool resumeTransfer(std::string *error = nullptr);
    bool cancelTransfer(std::string *error = nullptr);
    SecnetTransferProgress transferProgress() const;
    bool transferActive() const;

    // LAN discovery (IPv4 UDP broadcast). Discovery is not authentication.
    bool startDiscovery(uint16_t discoveryPort, uint16_t servicePort, const std::string &peerId,
                        bool enableBroadcast = true, std::string *error = nullptr);
    void stopDiscovery();
    std::vector<SecnetDiscoveredPeer> discoveredPeers() const;

    // Relay (opaque byte forwarding; TLS remains end-to-end between peers).
    bool startRelay(uint16_t port, const std::string &authSecret = {}, std::string *error = nullptr);
    void stopRelay();
    // Connect to a relay room. tlsIsServer selects the TLS role of this endpoint.
    bool connectRelay(const std::string &relayHost, uint16_t relayPort,
                      const std::string &room, const SecnetTlsParams &tls,
                      bool tlsIsServer, const std::string &authSecret = {},
                      uint32_t timeoutMs = 5000, std::string *error = nullptr);

    void disconnect();

    std::vector<SecnetEvent> pollEvents();
    std::string state() const;
    std::string fingerprint() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace securitor::infrastructure
