#pragma once

#include <cstdint>
#include <string>

namespace securitor::core {

// Secure device pairing state machine (no long-term secrets in the payload).
// The pairing payload carries only the host endpoint, a short-lived one-time
// token and its expiry; identity is bound by the TLS certificate fingerprint
// shown/verified separately and the token is exchanged over the TLS session.
class PairingManager {
public:
    enum class State { Idle, OfferActive, Imported, AwaitingPeer, Paired, Expired, Rejected, Cancelled };

    static constexpr int kDefaultTtlSeconds = 120;
    static constexpr size_t kTokenHexLen = 32; // 16 random bytes

    // Host: create a one-time offer. `token` must be 32 lowercase/uppercase hex chars.
    bool createOffer(const std::string &host, int port, const std::string &token,
                     int64_t nowSeconds, int ttlSeconds = kDefaultTtlSeconds);
    void cancelOffer();

    // Client: import a scanned QR/pasted payload. Validates format, endpoint,
    // token and expiry (payload is rejected when already expired).
    bool importPayload(const std::string &payload, int64_t nowSeconds, std::string *error = nullptr);

    // Host: validate a token received from a connecting peer. One-time use:
    // a successful accept consumes the offer. Failure does not consume it
    // unless the offer is expired.
    bool acceptToken(const std::string &token, int64_t nowSeconds, std::string *error = nullptr);

    // Client: record that the host acknowledged the token.
    void markPaired(int64_t nowSeconds);
    void reject(int64_t nowSeconds);

    // Refresh the state against the clock (OfferActive/Imported -> Expired).
    State stateAt(int64_t nowSeconds);
    State stateAtConst(int64_t nowSeconds) const;

    State state() const { return state_; }
    const std::string &token() const { return token_; }
    const std::string &host() const { return host_; }
    int port() const { return port_; }
    int64_t expiresAt() const { return expiresAt_; }
    std::string payload() const { return payload_; }

    static std::string buildPayload(const std::string &host, int port,
                                    const std::string &token, int64_t expiresAt);
    static bool parsePayload(const std::string &payload, std::string *host, int *port,
                             std::string *token, int64_t *expiresAt, std::string *error = nullptr);
    static bool validToken(const std::string &token);
    static bool constantTimeEquals(const std::string &a, const std::string &b);

private:
    State state_ = State::Idle;
    std::string token_;
    std::string host_;
    int port_ = 0;
    int64_t expiresAt_ = 0;
    std::string payload_;
};

} // namespace securitor::core
