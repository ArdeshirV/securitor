#pragma once

#include "securitor/core/database.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace securitor::core {

struct PairedDevice {
    std::string id;
    std::string name;
    std::string endpoint;
    std::string fingerprint;
    int64_t pairedAt = 0;
};

// Persists completed pairings inside the encrypted vault database.
class PairingStoreSqlite {
public:
    explicit PairingStoreSqlite(Database *shared);
    ~PairingStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(std::vector<PairedDevice> *out, std::string *error = nullptr) const;
    bool save(const std::vector<PairedDevice> &devices, std::string *error = nullptr) const;

private:
    Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
