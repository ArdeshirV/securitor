#include "securitor/core/rtf_converter.hpp"
#include "securitor/core/text_document.hpp"

#include <cctype>
#include <vector>

namespace securitor::core {

namespace {

bool parseControlWord(const std::string &s, size_t &i, std::string *name, int *param) {
    if (i >= s.size() || s[i] != '\\') return false;
    ++i;
    if (i >= s.size()) return false;

    if (s[i] == '\'') {
        if (i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i+1])) &&
            std::isxdigit(static_cast<unsigned char>(s[i+2]))) {
            *name = "hexchar";
            *param = std::stoi(s.substr(i+1, 2), nullptr, 16);
            i += 3;
            return true;
        }
        return false;
    }
    if (!std::isalpha(static_cast<unsigned char>(s[i])) && s[i] != '-') {
        // Single-character control symbol (\~, \_, \-, \*, \{, \}, \\, \:, ...)
        *name = std::string(1, s[i]);
        *param = -1;
        ++i;
        return true;
    }

    size_t start = i;
    bool neg = false;
    if (s[i] == '-') { neg = true; ++i; }
    while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) ++i;
    if (i == start) return false;
    *name = s.substr(start, i - start);

    int value = 0;
    bool hasParam = false;
    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
        value = value * 10 + (s[i] - '0');
        ++i;
        hasParam = true;
    }
    if (neg) value = -value;
    *param = hasParam ? value : -1;

    if (i < s.size() && s[i] == ' ') ++i;
    return true;
}

} // namespace

bool RtfConverter::looksLikeRtf(const std::string &data) {
    return data.size() >= 5 && data[0] == '{' && data[1] == '\\' && data[2] == 'r' && data[3] == 't' && data[4] == 'f';
}

void RtfConverter::appendEscaped(std::string &out, char c) {
    switch (c) {
    case '\\': out += "\\\\"; break;
    case '{': out += "\\{"; break;
    case '}': out += "\\}"; break;
    default: out += c; break;
    }
}

void RtfConverter::appendUnicode(std::string &out, uint32_t cp) {
    if (cp <= 0x7F) out += static_cast<char>(cp);
    else if (cp <= 0x7FF) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp <= 0xFFFF) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
}

std::string RtfConverter::toPlainText(const std::string &rtf, std::string *error) {
    if (!looksLikeRtf(rtf)) {
        if (error) *error = "not an RTF document (missing {\\rtf header)";
        return {};
    }

    // Destination groups contain metadata (fonts, colors, styles, info) that is
    // not document text and must be skipped as a whole group.
    static const char *const kSkipDestinations[] = {
        "fonttbl", "colortbl", "stylesheet", "info", "pict", "object", "header",
        "headerl", "headerr", "headerf", "footer", "footerl", "footerr", "footerf",
        "footnote", "annotation", "field", "listtable", "listoverridetable",
        "rsidtbl", "generator", "latentstyles", "themedata", "colorschememapping",
        "datastore", "filetbl", "revtbl", "bkmkstart", "xmlnstbl", "stylesheet",
        "pn", "pnseclvl", "list", "listlevel", "fldinst", "shp", "shpinst",
        "pict", "nonshppict", "objdata", "themedata", "operator", "author",
        "title", "subject", "keywords", "comment", "company", "creatim", "revtim",
        "printim", "version", "edmins", "nofpages", "nofwords", "nofchars"
    };
    auto isSkipDestination = [](const std::string &cw) {
        for (const char *d : kSkipDestinations) {
            if (cw == d) return true;
        }
        return false;
    };

    std::string out;
    out.reserve(rtf.size() / 4);

    struct Group {
        bool skip = false;
        bool first = true; // no control word seen yet in this group
    };
    std::vector<Group> groups;
    groups.push_back(Group{});
    std::vector<int> ucSkip;   // \ucN fallback char count per group
    ucSkip.push_back(1);

    size_t i = 0;

    while (i < rtf.size()) {
        char c = rtf[i];
        if (c == '{') {
            Group g;
            g.skip = groups.back().skip;
            g.first = true;
            groups.push_back(g);
            ucSkip.push_back(ucSkip.back());
            ++i;
            continue;
        }
        if (c == '}') {
            if (groups.size() > 1) {
                groups.pop_back();
                ucSkip.pop_back();
            }
            ++i;
            continue;
        }
        if (c == '\\') {
            std::string cw;
            int param = -1;
            if (parseControlWord(rtf, i, &cw, &param)) {
                Group &cur = groups.back();
                bool firstInGroup = cur.first;
                cur.first = false;

                if (firstInGroup && (cw == "*" || isSkipDestination(cw))) {
                    cur.skip = true;
                    continue;
                }
                if (cur.skip) continue;

                if (cw == "par" || cw == "line") out += '\n';
                else if (cw == "tab") out += '\t';
                else if (cw == "~" || cw == "_") out += ' ';
                else if (cw == "-") {}
                else if (cw == "{" || cw == "}" || cw == "\\") out += cw[0];
                else if (cw == "hexchar") { if (param >= 0 && param <= 255) appendEscaped(out, static_cast<char>(param)); }
                else if (cw == "uc") { if (param >= 0 && !ucSkip.empty()) ucSkip.back() = param; }
                else if (cw == "u") {
                    if (param >= 0) {
                        appendUnicode(out, static_cast<uint32_t>(param));
                        // Skip the \ucN fallback characters following \uN.
                        int skip = ucSkip.empty() ? 1 : ucSkip.back();
                        while (skip > 0 && i < rtf.size() && rtf[i] != '\\' &&
                               rtf[i] != '{' && rtf[i] != '}') {
                            ++i;
                            --skip;
                        }
                    }
                }
                continue;
            } else { ++i; if (!groups.back().skip) out += '\\'; continue; }
        }
        if (!groups.back().skip && c != '\r' && c != '\n') out += c;
        ++i;
    }
    return TextDocument::normalizeToLf(out);
}

std::string RtfConverter::toRtf(const std::string &plainText, std::string *error) {
    if (plainText.empty()) return "{\\rtf1\\ansi\\deff0 {\\fonttbl {\\f0 DejaVu Sans;}} \\f0 \\fs24 }";
    std::string out;
    out.reserve(plainText.size() * 2 + 512);
    out += "{\\rtf1\\ansi\\deff0";
    out += "{\\fonttbl{\\f0 DejaVu Sans;}}";
    out += "{\\colortbl;\\red0\\green0\\blue0;}";
    out += "\\f0\\fs24 ";

    // Process UTF-8 string properly - decode codepoints
    for (size_t i = 0; i < plainText.size(); ) {
        unsigned char c = static_cast<unsigned char>(plainText[i]);
        uint32_t codepoint = 0;
        size_t seqLen = 0;

        if (c < 0x80) {
            codepoint = c;
            seqLen = 1;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= plainText.size()) { if (error) *error = "incomplete UTF-8 sequence"; return {}; }
            codepoint = ((c & 0x1F) << 6) | (static_cast<unsigned char>(plainText[i+1]) & 0x3F);
            seqLen = 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= plainText.size()) { if (error) *error = "incomplete UTF-8 sequence"; return {}; }
            codepoint = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(plainText[i+1]) & 0x3F) << 6) | (static_cast<unsigned char>(plainText[i+2]) & 0x3F);
            seqLen = 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= plainText.size()) { if (error) *error = "incomplete UTF-8 sequence"; return {}; }
            codepoint = ((c & 0x07) << 18) | ((static_cast<unsigned char>(plainText[i+1]) & 0x3F) << 12) | ((static_cast<unsigned char>(plainText[i+2]) & 0x3F) << 6) | (static_cast<unsigned char>(plainText[i+3]) & 0x3F);
            seqLen = 4;
        } else {
            if (error) *error = "invalid UTF-8 sequence";
            return {};
        }

        if (codepoint == '\n') {
            out += "\\par ";
        } else if (codepoint == '\r') {
            // Skip
        } else if (codepoint == '\\' || codepoint == '{' || codepoint == '}') {
            out += '\\';
            out += static_cast<char>(codepoint);
        } else if (codepoint >= 0x80) {
            out += "\\u";
            out += std::to_string(codepoint);
            out += "?";
        } else {
            out += static_cast<char>(codepoint);
        }

        i += seqLen;
    }
    out += "}";
    return out;
}

} // namespace securitor::core
