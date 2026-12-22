#pragma once

#include <cstdint>
#include <string>

#include "securitor/core/text_codec.hpp"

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
    bool isRecoveredDraft() const { return recoveredDraft_; }
    void setRecoveredDraft(bool v) { recoveredDraft_ = v; }
    const std::string &error() const { return error_; }
    LineEnding lineEnding() const { return lineEnding_; }
    TextEncoding encoding() const { return encoding_; }
    void setEncoding(TextEncoding e) { encoding_ = e; }
    void setLineEnding(LineEnding e) { lineEnding_ = e; }

    // Loads raw file text: detects and preserves its line ending, normalizes
    // in-memory content to LF, marks the document saved.
    void load(std::string rawContent);
    // Replaces normalized (LF) content and marks the document modified.
    void setContent(std::string content);
    // Returns content converted back to the document's detected line ending.
    std::string contentForDisk() const;
    // Fingerprint of the file on disk when last loaded/saved (0 if not tracked).
    uint64_t diskStamp() const { return diskStamp_; }
    void setDiskStamp(uint64_t stamp) { diskStamp_ = stamp; }
    static uint64_t statStamp(const std::string &path);
    void markModified() { state_ = DocumentState::Modified; }
    void markSaving();
    void markSaved();
    void markError(std::string error);
    DocumentStats stats() const;

    // Returns the byte offset of the start of a 1-based line number, or
    // content.size() when the line is past the end.
    static size_t lineStartOffset(const std::string &normalizedText, size_t lineNumber);
    // 1-based line and column for a byte offset in LF-normalized text.
    static void offsetToLineColumn(const std::string &normalizedText, size_t offset,
                                   size_t *line, size_t *column);
    static LineEnding detectLineEnding(const std::string &text);
    static std::string normalizeToLf(const std::string &text);
    static std::string convertFromLf(const std::string &text, LineEnding ending);
    static std::string fromDisk(const std::string &path, std::string *error);

private:
    std::string path_;
    bool recoveredDraft_ = false;
    std::string content_;
    DocumentState state_ = DocumentState::Saved;
    std::string error_;
    LineEnding lineEnding_ = LineEnding::LF;
    TextEncoding encoding_ = TextEncoding::Utf8;
    uint64_t diskStamp_ = 0;
};

} // namespace securitor::core
