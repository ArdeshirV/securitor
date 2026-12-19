#pragma once

#include <string>

namespace securitor::infrastructure {

enum class EncryptionAvailability { Available, Unavailable, NotIntegrated };

struct BencCapabilities {
    EncryptionAvailability memoryApi = EncryptionAvailability::NotIntegrated;
    EncryptionAvailability fileApi = EncryptionAvailability::NotIntegrated;
    std::string version;
    std::string detail;
};

// Adapter boundary for BENC content encryption.
// While BENC's public API is blocked (see .circular/BLOCKERS.md B-001),
// capabilities report honestly and operations return unavailable.
class BencAdapter {
public:
    static BencCapabilities capabilities();
};

} // namespace securitor::infrastructure
