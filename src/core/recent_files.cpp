#include "securitor/core/recent_files.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace securitor::core {

namespace {

std::string lower(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

void RecentFiles::add(std::string path, std::string type) {
    if (path.empty()) return;
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&](const RecentFile &f) { return f.path == path; }),
                   entries_.end());
    RecentFile f;
    f.path = std::move(path);
    f.type = std::move(type);
    entries_.insert(entries_.begin(), std::move(f));
    // Respect max while retaining pinned entries.
    if (entries_.size() > maxEntries_) {
        for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
            if (entries_.size() <= maxEntries_) break;
            if (!it->pinned) {
                entries_.erase(std::next(it).base());
                break;
            }
        }
    }
}

void RecentFiles::remove(const std::string &path) {
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&](const RecentFile &f) { return f.path == path; }),
                   entries_.end());
}

void RecentFiles::clear() { entries_.clear(); }

bool RecentFiles::setPinned(const std::string &path, bool pinned) {
    for (auto &f : entries_) {
        if (f.path == path) {
            f.pinned = pinned;
            return true;
        }
    }
    return false;
}

std::vector<RecentFile> RecentFiles::search(const std::string &query) const {
    if (query.empty()) return entries_;
    std::string q = lower(query);
    std::vector<RecentFile> out;
    for (const auto &f : entries_) {
        if (lower(f.path).find(q) != std::string::npos ||
            lower(f.type).find(q) != std::string::npos) {
            out.push_back(f);
        }
    }
    return out;
}

std::string RecentFiles::serialize() const {
    std::ostringstream os;
    for (const auto &f : entries_) {
        if (f.path.find('\n') != std::string::npos || f.type.find('\n') != std::string::npos) continue;
        os << (f.pinned ? "1" : "0") << "\t" << f.type << "\t" << f.path << "\n";
    }
    return os.str();
}

bool RecentFiles::deserialize(const std::string &data, RecentFiles *out, size_t maxEntries) {
    if (!out) return false;
    RecentFiles r(maxEntries);
    std::istringstream is(data);
    std::string line;
    while (std::getline(is, line)) {
        if (line.empty()) continue;
        auto t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        auto t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        RecentFile f;
        f.pinned = line.substr(0, t1) == "1";
        f.type = line.substr(t1 + 1, t2 - t1 - 1);
        f.path = line.substr(t2 + 1);
        if (!f.path.empty() && r.entries_.size() < maxEntries) r.entries_.push_back(std::move(f));
    }
    *out = std::move(r);
    return true;
}

} // namespace securitor::core
