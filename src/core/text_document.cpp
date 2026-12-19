#include "securitor/core/text_document.hpp"

#include <cctype>
#include <fstream>
#include <sstream>

namespace securitor::core {

TextDocument::TextDocument(std::string path) : path_(std::move(path)) {}

void TextDocument::setContent(std::string content) {
    lineEnding_ = detectLineEnding(content);
    content_ = std::move(content);
    state_ = DocumentState::Modified;
    error_.clear();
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
