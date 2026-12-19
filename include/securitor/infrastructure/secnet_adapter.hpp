#pragma once

#include <string>

namespace securitor::infrastructure {

struct SecnetStatus {
    bool compiled = false;
    std::string version;
    std::string detail;
    bool tlsAvailable = false;
    bool discoveryAvailable = false;
};

class SecnetAdapter {
public:
    static SecnetStatus status();
};

} // namespace securitor::infrastructure
