#pragma once
#include <cstdint>

#include <string>

namespace securitor::core {

// Simple RTF-to-text and text-to-RTF conversion.
// Supports a practical subset: Unicode, basic font/color/size, paragraphs,
// bold/italic/underline, lists. Unsupported constructs are safely ignored.
class RtfConverter {
public:
    // Extract plain text from RTF. Returns empty string on fatal parse error.
    // On success, returns plain text with LF line endings.
    static std::string toPlainText(const std::string &rtf, std::string *error = nullptr);

    // Convert plain text (LF line endings) to RTF.
    // Returns minimal valid RTF document containing the text.
    static std::string toRtf(const std::string &plainText, std::string *error = nullptr);

    // Heuristic: does the data look like RTF (starts with {\rtf)?
    static bool looksLikeRtf(const std::string &data);

private:
    static void appendEscaped(std::string &out, char c);
    static void appendUnicode(std::string &out, uint32_t codepoint);
};

} // namespace securitor::core
