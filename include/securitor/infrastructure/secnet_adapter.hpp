#pragma once

#include <string>

namespace securitor::infrastructure {

struct SecnetStatus {
    bool compiled = false;
    std::string version;
    std::string detail;
    bool tlsAvailable = false;      // Securitor has not wired TLS transport yet
    bool discoveryAvailable = false; // dependency declares discovery API; not wired
    bool transferAvailable = false;  // dependency declares transfer API; not wired
};

class SecnetAdapter {
public:
    static SecnetStatus status();
};

} // namespace securitor::infrastructure
