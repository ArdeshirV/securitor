#include "securitor/core/document_search.hpp"

#include <cctype>
#include <regex>
#include <vector>

namespace securitor::core {

namespace {

bool isWordChar(unsigned char c) {
    return std::isalnum(c) || c == '_';
}

bool isWholeWord(const std::string &text, size_t start, size_t len) {
    if (start > 0 && isWordChar(static_cast<unsigned char>(text[start - 1]))) return false;
    size_t end = start + len;
    if (end < text.size() && isWordChar(static_cast<unsigned char>(text[end]))) return false;
    return true;
}

std::string lower(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// Returns the next UTF-8 character boundary after pos (always > pos).
size_t nextUtf8Boundary(const std::string &text, size_t pos) {
    if (pos >= text.size()) return text.size() + 1;
    unsigned char c = static_cast<unsigned char>(text[pos]);
    size_t len = 1;
    if ((c & 0xE0) == 0xC0) len = 2;
    else if ((c & 0xF0) == 0xE0) len = 3;
    else if ((c & 0xF8) == 0xF0) len = 4;
    if (pos + len > text.size()) len = 1;
    return pos + len;
}

} // namespace

bool DocumentSearch::find(const std::string &text, const std::string &pattern,
                          const SearchOptions &opts, size_t start, bool forward,
                          bool wrap,
                          SearchRange *out, std::string *error) {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    if (pattern.empty()) {
        if (error) *error = "empty search pattern";
        return false;
    }
    if (opts.regex) {
        try {
            auto flags = std::regex::ECMAScript;
            if (!opts.caseSensitive) flags |= std::regex::icase;
            std::regex re(pattern, flags);
            auto regexSearchOnce = [&](size_t from, size_t to, bool fwd) -> bool {
        if (fwd) {
            size_t pos = from <= text.size() ? from : text.size();
            for (auto it = std::sregex_iterator(text.begin() + static_cast<long>(pos), text.end(), re);
                 it != std::sregex_iterator(); ++it) {
                size_t p = static_cast<size_t>(it->position()) + pos;
                size_t l = static_cast<size_t>(it->length());
                if (p > to) break;
                if (opts.wholeWord && !isWholeWord(text, p, l)) continue;
                out->start = p;
                out->length = l;
                return true;
            }
            return false;
        } else {
            SearchRange best;
            bool found = false;
            size_t limit = from < text.size() ? from : text.size();
            for (auto it = std::sregex_iterator(text.begin(), text.end(), re);
                 it != std::sregex_iterator(); ++it) {
                size_t p = static_cast<size_t>(it->position());
                size_t l = static_cast<size_t>(it->length());
                if (p >= to && p + l <= limit) {
                    if (opts.wholeWord && !isWholeWord(text, p, l)) continue;
                    best.start = p;
                    best.length = l;
                    found = true;
                }
                if (p >= limit) break;
            }
            if (found) *out = best;
            return found;
        }
    };

    if (!wrap) {
        return regexSearchOnce(start, text.size(), forward);
    }

    // Wrap search for regex
    if (forward) {
        if (regexSearchOnce(start, text.size(), true)) return true;
        return regexSearchOnce(0, start, true);
    } else {
        if (regexSearchOnce(0, start, false)) return true;
        return regexSearchOnce(start, text.size(), false);
    }
        } catch (const std::regex_error &e) {
            if (error) *error = std::string("invalid regular expression: ") + e.what();
            return false;
        }
    }

    std::string hay = opts.caseSensitive ? text : lower(text);
    std::string needle = opts.caseSensitive ? pattern : lower(pattern);
    auto searchOnce = [&hay, &needle, &opts, &text, out](size_t from, size_t to, bool fwd) -> bool {
        if (fwd) {
            size_t pos = from <= hay.size() ? from : hay.size();
            while (pos <= to) {
                size_t p = hay.find(needle, pos);
                if (p == std::string::npos || p > to) return false;
                if (!opts.wholeWord || isWholeWord(text, p, needle.size())) {
                    out->start = p;
                    out->length = needle.size();
                    return true;
                }
                pos = p + 1;
            }
            return false;
        } else {
            // Backward search: find the LAST occurrence strictly before 'to' and at or after 'from'
            // (match at 'to' is not "previous" - it's at the cursor)
            size_t upperBound = to < text.size() ? to : text.size();
            size_t lowerBound = from < text.size() ? from : 0;
            size_t lastMatch = std::string::npos;
            size_t p = hay.find(needle);
            while (p != std::string::npos) {
                if (p >= lowerBound && p < upperBound && (!opts.wholeWord || isWholeWord(text, p, needle.size()))) {
                    lastMatch = p;
                    }
                if (p >= upperBound) break;
                p = hay.find(needle, p + 1);
            }
            if (lastMatch != std::string::npos) {
                out->start = lastMatch;
                out->length = needle.size();
                return true;
            }
            return false;
        }
    };

    if (!wrap) {
        return searchOnce(start, text.size(), forward);
    }

    // Wrap search
    if (forward) {
        // Search from start to end
        if (searchOnce(start, text.size(), true)) return true;
        // Wrap to beginning
        return searchOnce(0, start, true);
    } else {
        // Search from start to beginning
        if (searchOnce(0, start, false)) return true;
        // Wrap to end
        return searchOnce(start, text.size(), false);
    }
}

size_t DocumentSearch::replaceAll(std::string *text, const std::string &pattern,
                                  const std::string &replacement,
                                  const SearchOptions &opts, std::string *error) {
    if (!text) return 0;
    if (pattern.empty()) {
        if (error) *error = "empty search pattern";
        return 0;
    }
    size_t count = 0;
    if (opts.regex) {
        try {
            auto flags = std::regex::ECMAScript;
            if (!opts.caseSensitive) flags |= std::regex::icase;
            std::regex re(pattern, flags);
            if (opts.wholeWord) {
                std::string result;
                auto begin = std::sregex_iterator(text->begin(), text->end(), re);
                size_t last = 0;
                for (auto it = begin; it != std::sregex_iterator(); ++it) {
                    size_t p = static_cast<size_t>(it->position());
                    size_t l = static_cast<size_t>(it->length());
                    if (!isWholeWord(*text, p, l)) continue;
                    result.append(*text, last, p - last);
                    result.append(replacement);
                    last = p + l;
                    ++count;
                }
                result.append(*text, last, text->size() - last);
                *text = result;
            } else {
                std::string result;
                size_t last = 0;
                for (auto it = std::sregex_iterator(text->begin(), text->end(), re);
                     it != std::sregex_iterator(); ++it) {
                    size_t p = static_cast<size_t>(it->position());
                    size_t l = static_cast<size_t>(it->length());
                    if (it->length() == 0) continue;
                    result.append(*text, last, p - last);
                    result.append(replacement);
                    last = p + l;
                    ++count;
                }
                result.append(*text, last, text->size() - last);
                if (count > 0) *text = result;
            }
        } catch (const std::regex_error &e) {
            if (error) *error = std::string("invalid regular expression: ") + e.what();
            return 0;
        }
        return count;
    }

    std::string hay = opts.caseSensitive ? *text : lower(*text);
    std::string needle = opts.caseSensitive ? pattern : lower(pattern);
    std::string result;
    size_t pos = 0;
    while (pos <= hay.size()) {
        size_t p = hay.find(needle, pos);
        if (p == std::string::npos) {
            result.append(*text, pos, text->size() - pos);
            break;
        }
        if (opts.wholeWord && !isWholeWord(*text, p, needle.size())) {
            result.append(*text, pos, p - pos + 1);
            pos = p + 1;
            continue;
        }
        result.append(*text, pos, p - pos);
        result.append(replacement);
        pos = p + needle.size();
        ++count;
    }
    if (count > 0) *text = result;
        return count;
    }

std::vector<SearchRange> DocumentSearch::findAll(const std::string &text, const std::string &pattern,
                                                 const SearchOptions &opts, std::string *error) {
    std::vector<SearchRange> matches;
    if (pattern.empty()) {
        if (error) *error = "empty search pattern";
        return matches;
    }

    SearchRange range;
    std::string err;
    size_t start = 0;
    while (start <= text.size()) {
        bool ok = find(text, pattern, opts, start, true, false, &range, &err);
        if (!ok) break;
        matches.push_back(range);
        if (range.length == 0) {
            // Zero-length match: advance one UTF-8 character to guarantee progress.
            size_t next = nextUtf8Boundary(text, range.start);
            if (next <= start) next = start + 1;
            start = next;
        } else {
            size_t next = range.start + range.length;
            if (next <= start) break;
            start = next;
        }
        if (start > text.size()) break;
    }
    return matches;
}

} // namespace securitor::core
