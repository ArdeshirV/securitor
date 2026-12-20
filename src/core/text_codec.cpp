#include "securitor/core/text_codec.hpp"

#include <cstdint>
#include <cstring>

namespace securitor::core {

namespace {

bool validUtf8(const std::string &s, size_t offset) {
    size_t i = offset;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { ++i; continue; }
        size_t len = 0;
        if ((c & 0xE0) == 0xC0) len = 2;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xF8) == 0xF0) len = 4;
        else return false;
        if (i + len > s.size()) return false;
        for (size_t k = 1; k < len; ++k) {
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        }
        i += len;
    }
    return true;
}

void appendUtf8(std::string &out, uint32_t cp) {
    if (cp <= 0x7F) out += static_cast<char>(cp);
    else if (cp <= 0x7FF) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::string utf16ToUtf8(const std::string &raw, size_t offset, bool bigEndian) {
    std::string out;
    size_t i = offset;
    while (i + 1 < raw.size()) {
        uint16_t u = bigEndian
            ? (static_cast<uint16_t>(static_cast<unsigned char>(raw[i])) << 8) |
              static_cast<unsigned char>(raw[i + 1])
            : (static_cast<uint16_t>(static_cast<unsigned char>(raw[i + 1])) << 8) |
              static_cast<unsigned char>(raw[i]);
        i += 2;
        if (u >= 0xD800 && u <= 0xDBFF && i + 1 < raw.size()) {
            uint16_t lo = bigEndian
                ? (static_cast<uint16_t>(static_cast<unsigned char>(raw[i])) << 8) |
                  static_cast<unsigned char>(raw[i + 1])
                : (static_cast<uint16_t>(static_cast<unsigned char>(raw[i + 1])) << 8) |
                  static_cast<unsigned char>(raw[i]);
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                uint32_t cp = 0x10000 + ((static_cast<uint32_t>(u - 0xD800) << 10) |
                                         static_cast<uint32_t>(lo - 0xDC00));
                // Encode 4-byte UTF-8.
                out += static_cast<char>(0xF0 | (cp >> 18));
                out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (cp & 0x3F));
                i += 2;
                continue;
            }
        }
        appendUtf8(out, u);
    }
    return out;
}

} // namespace

TextEncoding TextCodec::detect(const std::string &raw) {
    if (raw.size() >= 2) {
        unsigned char b0 = static_cast<unsigned char>(raw[0]);
        unsigned char b1 = static_cast<unsigned char>(raw[1]);
        if (b0 == 0xFF && b1 == 0xFE) return TextEncoding::Utf16Le;
        if (b0 == 0xFE && b1 == 0xFF) return TextEncoding::Utf16Be;
    }
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB &&
        static_cast<unsigned char>(raw[2]) == 0xBF) {
        return TextEncoding::Utf8;
    }
    if (validUtf8(raw, 0)) return TextEncoding::Utf8;
    return TextEncoding::Latin1;
}

std::string TextCodec::decode(const std::string &raw, TextEncoding *detected) {
    TextEncoding e = detect(raw);
    if (detected) *detected = e;
    switch (e) {
    case TextEncoding::Utf16Le:
        return utf16ToUtf8(raw, 2, false);
    case TextEncoding::Utf16Be:
        return utf16ToUtf8(raw, 2, true);
    case TextEncoding::Latin1: {
        std::string out;
        out.reserve(raw.size());
        for (unsigned char c : raw) appendUtf8(out, c);
        return out;
    }
    case TextEncoding::Utf8:
    default:
        if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB &&
            static_cast<unsigned char>(raw[2]) == 0xBF) {
            return raw.substr(3);
        }
        return raw;
    }
}

std::string TextCodec::encode(const std::string &utf8Text, TextEncoding encoding) {
    switch (encoding) {
    case TextEncoding::Utf16Le: {
        std::string out;
        out += '\xFF';
        out += '\xFE';
        for (size_t i = 0; i < utf8Text.size();) {
            unsigned char c = static_cast<unsigned char>(utf8Text[i]);
            uint32_t cp = 0;
            size_t len = 1;
            if (c < 0x80) { cp = c; len = 1; }
            else if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
            else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
            else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
            if (i + len > utf8Text.size()) len = 1;
            for (size_t k = 1; k < len; ++k) {
                cp = (cp << 6) | (static_cast<unsigned char>(utf8Text[i + k]) & 0x3F);
            }
            i += len;
            if (cp >= 0x10000) {
                cp -= 0x10000;
                uint16_t hi = static_cast<uint16_t>(0xD800 + (cp >> 10));
                uint16_t lo = static_cast<uint16_t>(0xDC00 + (cp & 0x3FF));
                for (uint16_t u : {hi, lo}) {
                    out += static_cast<char>(u & 0xFF);
                    out += static_cast<char>(u >> 8);
                }
            } else {
                uint16_t u = static_cast<uint16_t>(cp);
                out += static_cast<char>(u & 0xFF);
                out += static_cast<char>(u >> 8);
            }
        }
        return out;
    }
    case TextEncoding::Utf16Be: {
        std::string le = encode(utf8Text, TextEncoding::Utf16Le);
        std::string out;
        out += '\xFE';
        out += '\xFF';
        for (size_t i = 2; i + 1 < le.size(); i += 2) {
            out += le[i + 1];
            out += le[i];
        }
        return out;
    }
    case TextEncoding::Latin1: {
        std::string out;
        for (size_t i = 0; i < utf8Text.size();) {
            unsigned char c = static_cast<unsigned char>(utf8Text[i]);
            uint32_t cp = 0;
            size_t len = 1;
            if (c < 0x80) { cp = c; }
            else if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
            else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
            else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
            if (i + len > utf8Text.size()) len = 1;
            for (size_t k = 1; k < len; ++k) {
                cp = (cp << 6) | (static_cast<unsigned char>(utf8Text[i + k]) & 0x3F);
            }
            i += len;
            out += static_cast<char>(cp <= 0xFF ? cp : '?');
        }
        return out;
    }
    case TextEncoding::Utf8:
    default:
        return utf8Text;
    }
}

bool TextCodec::lossless(const std::string &utf8Text, TextEncoding encoding) {
    if (encoding != TextEncoding::Latin1) return true;
    for (size_t i = 0; i < utf8Text.size();) {
        unsigned char c = static_cast<unsigned char>(utf8Text[i]);
        uint32_t cp = 0;
        size_t len = 1;
        if (c < 0x80) { cp = c; }
        else if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
        else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
        else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
        if (i + len > utf8Text.size()) len = 1;
        for (size_t k = 1; k < len; ++k) {
            cp = (cp << 6) | (static_cast<unsigned char>(utf8Text[i + k]) & 0x3F);
        }
        i += len;
        if (cp > 0xFF) return false;
    }
    return true;
}

const char *TextCodec::name(TextEncoding e) {
    switch (e) {
    case TextEncoding::Utf8: return "utf-8";
    case TextEncoding::Utf16Le: return "utf-16le";
    case TextEncoding::Utf16Be: return "utf-16be";
    case TextEncoding::Latin1: return "latin1";
    }
    return "utf-8";
}

bool TextCodec::fromName(const std::string &n, TextEncoding *out) {
    if (!out) return false;
    if (n == "utf-8" || n == "utf8") { *out = TextEncoding::Utf8; return true; }
    if (n == "utf-16le" || n == "utf16le") { *out = TextEncoding::Utf16Le; return true; }
    if (n == "utf-16be" || n == "utf16be") { *out = TextEncoding::Utf16Be; return true; }
    if (n == "latin1" || n == "iso-8859-1") { *out = TextEncoding::Latin1; return true; }
    return false;
}

} // namespace securitor::core
