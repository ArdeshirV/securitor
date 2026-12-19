#pragma once

#include <string>
#include <vector>

namespace securitor::core {

struct SearchOptions {
    bool caseSensitive = false;
    bool wholeWord = false;
    bool regex = false;
};

struct SearchRange {
    size_t start = 0;
    size_t length = 0;
};

class DocumentSearch {
public:
    // Returns true and fills out on match. start is the position to search from.
    // If wrap is true, search continues from the other end when reaching the boundary.
    static bool find(const std::string &text, const std::string &pattern,
                     const SearchOptions &opts, size_t start, bool forward,
                     bool wrap,
                     SearchRange *out, std::string *error = nullptr);

    static size_t replaceAll(std::string *text, const std::string &pattern,
                             const std::string &replacement,
                             const SearchOptions &opts, std::string *error = nullptr);

    // Find all matches in the text. Returns vector of SearchRange.
    static std::vector<SearchRange> findAll(const std::string &text, const std::string &pattern,
                                            const SearchOptions &opts, std::string *error = nullptr);
};

} // namespace securitor::core
