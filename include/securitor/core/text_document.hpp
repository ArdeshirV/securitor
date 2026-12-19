#pragma once

#include <string>

namespace securitor::core {

enum class DocumentState { Saved, Modified, Saving, Error };
enum class LineEnding { LF, CRLF, CR };

struct DocumentStats {
    size_t lines = 0;
    size_t words = 0;
    size_t characters = 0;
};

class TextDocument {
public:
    explicit TextDocument(std::string path = {});

    const std::string &path() const { return path_; }
    const std::string &content() const { return content_; }
    DocumentState state() const { return state_; }
    const std::string &error() const { return error_; }
    LineEnding lineEnding() const { return lineEnding_; }

    void setContent(std::string content);
    void markSaving();
    void markSaved();
    void markError(std::string error);
    DocumentStats stats() const;

    static LineEnding detectLineEnding(const std::string &text);
    static std::string fromDisk(const std::string &path, std::string *error);

private:
    std::string path_;
    std::string content_;
    DocumentState state_ = DocumentState::Saved;
    std::string error_;
    LineEnding lineEnding_ = LineEnding::LF;
};

} // namespace securitor::core
