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

} // namespace

bool DocumentSearch::find(const std::string &text, const std::string &pattern,
                          const SearchOptions &opts, size_t start, bool forward,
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
            if (forward) {
                size_t pos = start <= text.size() ? start : text.size();
                for (auto it = std::sregex_iterator(text.begin() + static_cast<long>(pos), text.end(), re);
                     it != std::sregex_iterator(); ++it) {
                    size_t p = static_cast<size_t>(it->position()) + pos;
                    size_t l = static_cast<size_t>(it->length());
                    if (opts.wholeWord && !isWholeWord(text, p, l)) continue;
                    out->start = p;
                    out->length = l;
                    return true;
                }
                return false;
            }
            SearchRange best;
            bool found = false;
            size_t limit = start < text.size() ? start : text.size();
            for (auto it = std::sregex_iterator(text.begin(), text.end(), re);
                 it != std::sregex_iterator(); ++it) {
                size_t p = static_cast<size_t>(it->position());
                size_t l = static_cast<size_t>(it->length());
                if (p + l > limit) break;
                if (opts.wholeWord && !isWholeWord(text, p, l)) continue;
                best.start = p;
                best.length = l;
                found = true;
            }
            if (found) *out = best;
            return found;
        } catch (const std::regex_error &e) {
            if (error) *error = std::string("invalid regular expression: ") + e.what();
            return false;
        }
    }

    std::string hay = opts.caseSensitive ? text : lower(text);
    std::string needle = opts.caseSensitive ? pattern : lower(pattern);
    if (forward) {
        size_t pos = start <= hay.size() ? start : hay.size();
        while (pos <= hay.size()) {
            size_t p = hay.find(needle, pos);
            if (p == std::string::npos) return false;
            if (!opts.wholeWord || isWholeWord(text, p, needle.size())) {
                out->start = p;
                out->length = needle.size();
                return true;
            }
            pos = p + 1;
        }
        return false;
    }
    size_t limit = start < text.size() ? start : text.size();
    size_t searchEnd = limit;
    bool found = false;
    SearchRange best;
    size_t p = hay.find(needle);
    while (p != std::string::npos) {
        if (p + needle.size() <= limit && (!opts.wholeWord || isWholeWord(text, p, needle.size()))) {
            best.start = p;
            best.length = needle.size();
            found = true;
        }
        if (p >= searchEnd) break;
        p = hay.find(needle, p + 1);
    }
    if (found) *out = best;
    return found;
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

} // namespace securitor::core
