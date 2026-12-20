#pragma once

#include "securitor/core/recent_files.hpp"
#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

class RecentFilesStoreSqlite {
public:
    explicit RecentFilesStoreSqlite(std::string dbPath);
    // Shares an already-opened Database (e.g. an encrypted in-memory vault).
    explicit RecentFilesStoreSqlite(Database *shared);
    ~RecentFilesStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(RecentFiles *out, std::string *error = nullptr) const;
    bool save(const RecentFiles &recent, std::string *error = nullptr) const;

private:
    Database ownDb_;
    mutable Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
