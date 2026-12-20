#pragma once

#include "securitor/core/settings.hpp"
#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

// SQLite-backed settings store with atomic transactions.
class SettingsStoreSqlite {
public:
    explicit SettingsStoreSqlite(std::string dbPath);
    // Shares an already-opened Database (e.g. an encrypted in-memory vault).
    explicit SettingsStoreSqlite(Database *shared);
    ~SettingsStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(Settings *out, std::string *error = nullptr) const;
    bool save(const Settings &settings, std::string *error = nullptr) const;

private:
    mutable Database ownDb_;
    mutable Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
