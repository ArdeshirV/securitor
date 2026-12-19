#pragma once

#include "securitor/core/recent_files.hpp"
#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

class RecentFilesStoreSqlite {
public:
    explicit RecentFilesStoreSqlite(std::string dbPath);
    ~RecentFilesStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(RecentFiles *out, std::string *error = nullptr) const;
    bool save(const RecentFiles &recent, std::string *error = nullptr) const;

private:
    Database db_;
    bool initialized_ = false;
};

} // namespace securitor::core
