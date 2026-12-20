#include "securitor/core/text_document.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <chrono>

namespace securitor::core {

TextDocument::TextDocument(std::string path) : path_(std::move(path)) {}

void TextDocument::load(std::string rawContent) {
    lineEnding_ = detectLineEnding(rawContent);
    content_ = normalizeToLf(rawContent);
    state_ = DocumentState::Saved;
    error_.clear();
}

void TextDocument::setContent(std::string content) {
    content_ = std::move(content);
    state_ = DocumentState::Modified;
    error_.clear();
}

std::string TextDocument::contentForDisk() const {
    if (lineEnding_ == LineEnding::LF) return content_;
    return convertFromLf(content_, lineEnding_);
}

std::string TextDocument::normalizeToLf(const std::string &text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out += '\n';
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

std::string TextDocument::convertFromLf(const std::string &text, LineEnding ending) {
    if (ending == LineEnding::LF) return text;
    const char *nl = ending == LineEnding::CRLF ? "\r\n" : "\r";
    std::string out;
    out.reserve(text.size() + text.size() / 16);
    for (char c : text) {
        if (c == '\n') out += nl;
        else out += c;
    }
    return out;
}

uint64_t TextDocument::statStamp(const std::string &path) {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) return 0;
    const auto mt = std::filesystem::last_write_time(path, ec);
    if (ec) return 0;
    const auto secs = std::chrono::duration_cast<std::chrono::seconds>(mt.time_since_epoch()).count();
    return (static_cast<uint64_t>(secs) << 20) ^ static_cast<uint64_t>(sz);
}

void TextDocument::markSaving() {
    state_ = DocumentState::Saving;
    error_.clear();
}

void TextDocument::markSaved() {
    state_ = DocumentState::Saved;
    error_.clear();
}

void TextDocument::markError(std::string error) {
    state_ = DocumentState::Error;
    error_ = std::move(error);
}

DocumentStats TextDocument::stats() const {
    DocumentStats s;
    s.characters = content_.size();
    bool inWord = false;
    size_t lines = content_.empty() ? 0 : 1;
    for (unsigned char c : content_) {
        if (c == '\n') ++lines;
        bool space = std::isspace(c) != 0;
        if (!space && !inWord) {
            ++s.words;
            inWord = true;
        } else if (space) {
            inWord = false;
        }
    }
    s.lines = lines;
    return s;
}

size_t TextDocument::lineStartOffset(const std::string &normalizedText, size_t lineNumber) {
    if (lineNumber <= 1) return 0;
    size_t line = 1;
    for (size_t i = 0; i < normalizedText.size(); ++i) {
        if (normalizedText[i] == '\n') {
            if (++line == lineNumber) return i + 1;
        }
    }
    return normalizedText.size();
}

void TextDocument::offsetToLineColumn(const std::string &normalizedText, size_t offset,
                                      size_t *line, size_t *column) {
    size_t l = 1, c = 1;
    const size_t limit = offset > normalizedText.size() ? normalizedText.size() : offset;
    for (size_t i = 0; i < limit; ++i) {
        if (normalizedText[i] == '\n') {
            ++l;
            c = 1;
        } else {
            ++c;
        }
    }
    if (line) *line = l;
    if (column) *column = c;
}

LineEnding TextDocument::detectLineEnding(const std::string &text) {
    size_t crlf = 0, lf = 0, cr = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++crlf;
                ++i;
            } else {
                ++cr;
            }
        } else if (text[i] == '\n') {
            ++lf;
        }
    }
    if (crlf > 0 && crlf >= lf && crlf >= cr) return LineEnding::CRLF;
    if (cr > lf) return LineEnding::CR;
    return LineEnding::LF;
}

std::string TextDocument::fromDisk(const std::string &path, std::string *error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open file";
        return {};
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    return buf.str();
}

} // namespace securitor::core
