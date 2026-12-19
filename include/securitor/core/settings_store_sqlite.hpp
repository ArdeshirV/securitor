#pragma once

#include "securitor/core/settings.hpp"
#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

// SQLite-backed settings store with atomic transactions.
class SettingsStoreSqlite {
public:
    explicit SettingsStoreSqlite(std::string dbPath);
    ~SettingsStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(Settings *out, std::string *error = nullptr) const;
    bool save(const Settings &settings, std::string *error = nullptr) const;

private:
    mutable Database db_;
    bool initialized_ = false;
};

} // namespace securitor::core
