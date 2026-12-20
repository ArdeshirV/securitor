#pragma once

#include <string>
#include <vector>

namespace securitor::core {

// Transport-agnostic SMS payload fragmentation and reassembly.
// Payloads are opaque text (e.g. a BENC .bct container); this layer never
// implements encryption or SMS transport itself.
class SmsPayload {
public:
    static constexpr size_t kMaxSmsChars = 160;
    static constexpr size_t kHeaderReserve = 48;

    // Splits payload into fragments of at most maxFragmentChars.
    // Returns false on empty payload or unusable fragment size.
    static bool fragment(const std::string &payload, size_t maxFragmentChars,
                         std::vector<std::string> *out, std::string *error = nullptr);

    struct Result {
        bool ok = false;
        std::string payload;
        std::string error;
        bool missing = false;
        bool duplicate = false;
        bool corrupt = false;
        bool incomplete = false;
    };

    // Reassembles fragments into the original payload. Detects missing,
    // duplicate, out-of-order, corrupted and incomplete fragment sets.
    static Result reassemble(const std::vector<std::string> &fragments);

    // True when a string looks like a fragment produced by fragment().
    static bool isFragment(const std::string &text);
};

} // namespace securitor::core
