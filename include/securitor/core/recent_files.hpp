#pragma once

#include <string>
#include <vector>

namespace securitor::core {

struct RecentFile {
    std::string path;
    std::string type;
    bool pinned = false;
};

// Stores only metadata (path/type/pin); never document content or secrets.
class RecentFiles {
public:
    explicit RecentFiles(size_t maxEntries = 50) : maxEntries_(maxEntries) {}

    void add(std::string path, std::string type = "TXT");
    void remove(const std::string &path);
    void clear();
    bool setPinned(const std::string &path, bool pinned);

    const std::vector<RecentFile> &entries() const { return entries_; }
    std::vector<RecentFile> search(const std::string &query) const;
    std::string serialize() const;
    static bool deserialize(const std::string &data, RecentFiles *out, size_t maxEntries = 50);

private:
    friend class RecentFilesStoreSqlite;
    size_t maxEntries_;
    std::vector<RecentFile> entries_;
};

} // namespace securitor::core
