#pragma once

#include <string>

namespace securitor::core {

enum class TextEncoding { Utf8, Utf16Le, Utf16Be, Latin1 };

// Encoding detection/decoding to internal UTF-8 (LF-normalized) text and
// encoding back to bytes for disk. No lossy silent substitution: Latin-1 is
// used only when the data is not valid UTF-8 and has no UTF-16 BOM.
class TextCodec {
public:
    static TextEncoding detect(const std::string &raw);
    // Decodes raw bytes (with optional BOM) into UTF-8 text.
    static std::string decode(const std::string &raw, TextEncoding *detected = nullptr);
    // Encodes UTF-8 text into the requested encoding (adds BOM for UTF-16).
    static std::string encode(const std::string &utf8Text, TextEncoding encoding);
    // True if utf8Text can be represented in encoding without replacement.
    static bool lossless(const std::string &utf8Text, TextEncoding encoding);
    static const char *name(TextEncoding e);
    static bool fromName(const std::string &name, TextEncoding *out);
};

} // namespace securitor::core
