#include "securitor/core/sms_payload.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <random>
#include <sstream>
#include <vector>

namespace securitor::core {

namespace {

uint32_t crc32(const std::string &data) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char c : data) {
        crc ^= c;
        for (int i = 0; i < 8; ++i) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

std::string hex32(uint32_t v) {
    char buf[9];
    std::snprintf(buf, sizeof buf, "%08x", v);
    return std::string(buf);
}

std::string newMessageId() {
    static thread_local std::mt19937_64 rng([] {
        std::random_device rd;
        return (static_cast<uint64_t>(rd()) << 32) ^ rd();
    }());
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(rng()));
    return std::string(buf, 16);
}

struct Fragment {
    std::string id;
    int index = -1;
    int total = -1;
    uint32_t crc = 0;
    std::string data;
};

bool parseFragment(const std::string &text, Fragment *f) {
    // Format: SC1|<id>|<index>|<total>|<crc32>|<data>
    if (text.rfind("SC1|", 0) != 0) return false;
    std::string rest = text.substr(4);
    std::vector<std::string> parts;
    size_t start = 0;
    for (int k = 0; k < 4; ++k) {
        size_t p = rest.find('|', start);
        if (p == std::string::npos) return false;
        parts.push_back(rest.substr(start, p - start));
        start = p + 1;
    }
    if (parts.size() != 4) return false;
    if (parts[0].empty() || parts[0].size() > 32) return false;
    char *end = nullptr;
    long idx = std::strtol(parts[1].c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    long total = std::strtol(parts[2].c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    if (idx < 0 || total < 1 || total > 9999 || idx >= total) return false;
    unsigned long crc = std::strtoul(parts[3].c_str(), &end, 16);
    if (!end || *end != '\0') return false;
    f->id = parts[0];
    f->index = static_cast<int>(idx);
    f->total = static_cast<int>(total);
    f->crc = static_cast<uint32_t>(crc);
    f->data = rest.substr(start);
    if ((uint32_t)crc32(f->data) != f->crc) return false;
    return true;
}

} // namespace

bool SmsPayload::isFragment(const std::string &text) {
    Fragment f;
    return parseFragment(text, &f);
}

bool SmsPayload::fragment(const std::string &payload, size_t maxFragmentChars,
                          std::vector<std::string> *out, std::string *error) {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    out->clear();
    if (payload.empty()) {
        if (error) *error = "payload must not be empty";
        return false;
    }
    if (maxFragmentChars <= kHeaderReserve + 8) {
        if (error) *error = "fragment size too small";
        return false;
    }
    const size_t chunk = maxFragmentChars - kHeaderReserve;
    const size_t total = (payload.size() + chunk - 1) / chunk;
    if (total > 9999) {
        if (error) *error = "payload requires too many fragments";
        return false;
    }
    const std::string id = newMessageId();
    for (size_t i = 0; i < total; ++i) {
        const std::string part = payload.substr(i * chunk, chunk);
        std::string line = "SC1|" + id + "|" + std::to_string(i) + "|" +
                           std::to_string(total) + "|" + hex32(crc32(part)) + "|" + part;
        if (line.size() > maxFragmentChars) {
            if (error) *error = "computed fragment exceeds requested size";
            out->clear();
            return false;
        }
        out->push_back(std::move(line));
    }
    return true;
}

SmsPayload::Result SmsPayload::reassemble(const std::vector<std::string> &fragments) {
    Result r;
    if (fragments.empty()) {
        r.error = "no fragments provided";
        r.missing = true;
        r.incomplete = true;
        return r;
    }
    if (fragments.size() > 9999) {
        r.error = "too many fragments";
        r.corrupt = true;
        return r;
    }
    std::vector<Fragment> parsed;
    parsed.reserve(fragments.size());
    for (const auto &text : fragments) {
        Fragment f;
        if (!parseFragment(text, &f)) {
            r.error = "corrupt or malformed fragment";
            r.corrupt = true;
            return r;
        }
        parsed.push_back(std::move(f));
    }
    const std::string id = parsed.front().id;
    const int total = parsed.front().total;
    for (const auto &f : parsed) {
        if (f.id != id || f.total != total) {
            r.error = "fragments belong to different messages";
            r.incomplete = true;
            return r;
        }
    }
    std::vector<std::string> parts(static_cast<size_t>(total));
    std::vector<bool> seen(static_cast<size_t>(total), false);
    for (const auto &f : parsed) {
        if (seen[static_cast<size_t>(f.index)]) {
            r.error = "duplicate fragment";
            r.duplicate = true;
            return r;
        }
        seen[static_cast<size_t>(f.index)] = true;
        parts[static_cast<size_t>(f.index)] = f.data;
    }
    for (int i = 0; i < total; ++i) {
        if (!seen[static_cast<size_t>(i)]) {
            r.error = "missing fragment";
            r.missing = true;
            r.incomplete = true;
            return r;
        }
    }
    std::string payload;
    for (const auto &p : parts) payload += p;
    r.ok = true;
    r.payload = std::move(payload);
    return r;
}

} // namespace securitor::core
