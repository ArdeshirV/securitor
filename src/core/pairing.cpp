#include "securitor/core/pairing.hpp"

#include <cctype>
#include <vector>

namespace securitor::core {

namespace {

std::vector<std::string> split(const std::string &s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

bool parsePositiveInt(const std::string &s, int64_t *out) {
    if (s.empty()) return false;
    int64_t v = 0;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
        v = v * 10 + (c - '0');
        if (v > 1000000000000LL) return false;
    }
    *out = v;
    return true;
}

std::string toLower(const std::string &s) {
    std::string out = s;
    for (char &c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool validHost(const std::string &host) {
    if (host.empty() || host.size() > 253) return false;
    for (char c : host) {
        if (c == '|' || c == '\n' || c == '\r' || static_cast<unsigned char>(c) < 0x20) return false;
    }
    return true;
}

} // namespace

bool PairingManager::validToken(const std::string &token) {
    if (token.size() != kTokenHexLen) return false;
    for (char c : token) {
        const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!hex) return false;
    }
    return true;
}

bool PairingManager::constantTimeEquals(const std::string &a, const std::string &b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return diff == 0;
}

std::string PairingManager::buildPayload(const std::string &host, int port,
                                         const std::string &token, int64_t expiresAt) {
    return "SECURITOR-PAIR|v1|" + host + "|" + std::to_string(port) + "|" + token + "|" +
           std::to_string(expiresAt);
}

bool PairingManager::parsePayload(const std::string &payload, std::string *host, int *port,
                                  std::string *token, int64_t *expiresAt, std::string *error) {
    auto fail = [&](const char *msg) {
        if (error) *error = msg;
        return false;
    };
    if (payload.empty()) return fail("pairing payload is empty");
    if (payload.size() > 1024) return fail("pairing payload is too large");
    const auto parts = split(payload, '|');
    if (parts.size() != 6) return fail("malformed pairing payload");
    if (parts[0] != "SECURITOR-PAIR") return fail("unrecognized pairing payload scheme");
    if (parts[1] != "v1") return fail("unsupported pairing payload version");
    if (!validHost(parts[2])) return fail("invalid pairing host");
    int64_t p = 0;
    if (!parsePositiveInt(parts[3], &p) || p < 1 || p > 65535) return fail("invalid pairing port");
    if (!validToken(parts[4])) return fail("invalid pairing token");
    int64_t exp = 0;
    if (!parsePositiveInt(parts[5], &exp) || exp <= 0) return fail("invalid pairing expiry");
    if (host) *host = parts[2];
    if (port) *port = static_cast<int>(p);
    if (token) *token = toLower(parts[4]);
    if (expiresAt) *expiresAt = exp;
    return true;
}

bool PairingManager::createOffer(const std::string &host, int port, const std::string &token,
                                 int64_t nowSeconds, int ttlSeconds) {
    if (!validHost(host) || port < 1 || port > 65535 || !validToken(token)) return false;
    if (ttlSeconds <= 0 || ttlSeconds > 3600) return false;
    token_ = toLower(token);
    host_ = host;
    port_ = port;
    expiresAt_ = nowSeconds + ttlSeconds;
    payload_ = buildPayload(host_, port_, token_, expiresAt_);
    state_ = State::OfferActive;
    return true;
}

void PairingManager::cancelOffer() {
    if (state_ == State::OfferActive || state_ == State::AwaitingPeer) {
        state_ = State::Cancelled;
        token_.clear();
    }
}

bool PairingManager::importPayload(const std::string &payload, int64_t nowSeconds,
                                   std::string *error) {
    std::string host, token;
    int port = 0;
    int64_t exp = 0;
    if (!parsePayload(payload, &host, &port, &token, &exp, error)) {
        state_ = State::Rejected;
        return false;
    }
    if (exp <= nowSeconds) {
        if (error) *error = "pairing payload has expired";
        state_ = State::Expired;
        return false;
    }
    host_ = host;
    port_ = port;
    token_ = token;
    expiresAt_ = exp;
    payload_ = payload;
    state_ = State::Imported;
    return true;
}

bool PairingManager::acceptToken(const std::string &token, int64_t nowSeconds,
                                 std::string *error) {
    if (state_ != State::OfferActive) {
        if (error) *error = state_ == State::Paired ? "pairing offer already used"
                                                    : "no active pairing offer";
        return false;
    }
    if (nowSeconds >= expiresAt_) {
        if (error) *error = "pairing offer has expired";
        state_ = State::Expired;
        token_.clear();
        return false;
    }
    if (!constantTimeEquals(toLower(token), token_)) {
        if (error) *error = "invalid pairing token";
        return false;
    }
    // One-time use: consume the offer.
    token_.clear();
    state_ = State::AwaitingPeer;
    return true;
}

void PairingManager::markPaired(int64_t nowSeconds) {
    if (state_ == State::Imported && nowSeconds < expiresAt_) state_ = State::Paired;
    else if (state_ == State::AwaitingPeer) state_ = State::Paired;
}

void PairingManager::reject(int64_t nowSeconds) {
    (void)nowSeconds;
    state_ = State::Rejected;
    token_.clear();
}

PairingManager::State PairingManager::stateAtConst(int64_t nowSeconds) const {
    if ((state_ == State::OfferActive || state_ == State::Imported) && nowSeconds >= expiresAt_)
        return State::Expired;
    return state_;
}

PairingManager::State PairingManager::stateAt(int64_t nowSeconds) {
    if ((state_ == State::OfferActive || state_ == State::Imported) && nowSeconds >= expiresAt_) {
        state_ = State::Expired;
        token_.clear();
    }
    return state_;
}

} // namespace securitor::core
