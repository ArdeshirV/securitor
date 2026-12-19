#include "securitor/core/markdown_renderer.hpp"

#include <sstream>
#include <vector>

namespace securitor::core {

namespace {

bool startsWith(const std::string &s, const std::string &prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool allowedUrl(const std::string &url) {
    return startsWith(url, "http://") || startsWith(url, "https://");
}

std::string renderInline(const std::string &text);

std::string renderInline(const std::string &text) {
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        // Inline code
        if (text[i] == '`') {
            size_t end = text.find('`', i + 1);
            if (end != std::string::npos) {
                out += "<code>";
                out += MarkdownRenderer::escapeHtml(text.substr(i + 1, end - i - 1));
                out += "</code>";
                i = end + 1;
                continue;
            }
        }
        // Links [label](url)
        if (text[i] == '[') {
            size_t close = text.find(']', i + 1);
            if (close != std::string::npos && close + 1 < text.size() && text[close + 1] == '(') {
                size_t end = text.find(')', close + 2);
                if (end != std::string::npos) {
                    std::string label = text.substr(i + 1, close - i - 1);
                    std::string url = text.substr(close + 2, end - close - 2);
                    if (allowedUrl(url)) {
                        out += "<a href=\"";
                        out += MarkdownRenderer::escapeHtml(url);
                        out += "\">";
                        out += MarkdownRenderer::escapeHtml(label);
                        out += "</a>";
                    } else {
                        out += MarkdownRenderer::escapeHtml(label);
                    }
                    i = end + 1;
                    continue;
                }
            }
        }
        // Bold
        if (text[i] == '*' && i + 1 < text.size() && text[i + 1] == '*') {
            size_t end = text.find("**", i + 2);
            if (end != std::string::npos && end > i + 2) {
                out += "<b>";
                out += MarkdownRenderer::escapeHtml(text.substr(i + 2, end - i - 2));
                out += "</b>";
                i = end + 2;
                continue;
            }
        }
        // Italic
        if (text[i] == '*') {
            size_t end = text.find('*', i + 1);
            if (end != std::string::npos && end > i + 1) {
                out += "<i>";
                out += MarkdownRenderer::escapeHtml(text.substr(i + 1, end - i - 1));
                out += "</i>";
                i = end + 1;
                continue;
            }
        }
        out += MarkdownRenderer::escapeHtml(std::string(1, text[i]));
        ++i;
    }
    return out;
}

std::string joinLines(const std::vector<std::string> &lines, size_t from, size_t to) {
    std::string out;
    for (size_t i = from; i < to; ++i) {
        if (!out.empty()) out += " ";
        out += lines[i];
    }
    return out;
}

} // namespace

std::string MarkdownRenderer::escapeHtml(const std::string &text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::string MarkdownRenderer::toHtml(const std::string &markdown) {
    std::vector<std::string> lines;
    {
        std::istringstream is(markdown);
        std::string line;
        while (std::getline(is, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
    }

    std::ostringstream html;
    size_t i = 0;
    while (i < lines.size()) {
        const std::string &line = lines[i];

        // Fenced code block
        if (startsWith(line, "```")) {
            html << "<pre><code>";
            ++i;
            while (i < lines.size() && !startsWith(lines[i], "```")) {
                html << escapeHtml(lines[i]);
                if (i + 1 < lines.size()) html << "\n";
                ++i;
            }
            if (i < lines.size()) ++i;
            html << "</code></pre>";
            continue;
        }

        // Heading
        if (!line.empty() && line[0] == '#') {
            size_t level = 0;
            while (level < line.size() && level < 6 && line[level] == '#') ++level;
            if (level < line.size() && line[level] == ' ') {
                html << "<h" << level << ">"
                     << renderInline(line.substr(level + 1)) << "</h" << level << ">";
                ++i;
                continue;
            }
        }

        // Horizontal rule
        if (line == "---" || line == "***") {
            html << "<hr/>";
            ++i;
            continue;
        }

        // Unordered list
        if (startsWith(line, "- ") || startsWith(line, "* ")) {
            html << "<ul>";
            while (i < lines.size() && (startsWith(lines[i], "- ") || startsWith(lines[i], "* "))) {
                html << "<li>" << renderInline(lines[i].substr(2)) << "</li>";
                ++i;
            }
            html << "</ul>";
            continue;
        }

        // Ordered list
        if (line.size() > 2 && line[0] >= '0' && line[0] <= '9' && line.find(". ") != std::string::npos) {
            size_t dot = line.find(". ");
            bool digits = dot > 0;
            for (size_t k = 0; k < dot; ++k) digits = digits && line[k] >= '0' && line[k] <= '9';
            if (digits) {
                html << "<ol>";
                while (i < lines.size()) {
                    size_t d = lines[i].find(". ");
                    if (d == std::string::npos || d == 0) break;
                    bool ok = true;
                    for (size_t k = 0; k < d; ++k) ok = ok && lines[i][k] >= '0' && lines[i][k] <= '9';
                    if (!ok) break;
                    html << "<li>" << renderInline(lines[i].substr(d + 2)) << "</li>";
                    ++i;
                }
                html << "</ol>";
                continue;
            }
        }

        // Blank line
        if (line.find_first_not_of(" \t") == std::string::npos) {
            ++i;
            continue;
        }

        // Paragraph
        size_t start = i;
        while (i < lines.size() && !lines[i].empty() &&
               !startsWith(lines[i], "```") && !startsWith(lines[i], "# ") &&
               !startsWith(lines[i], "- ") && !startsWith(lines[i], "* ") &&
               lines[i] != "---" && lines[i] != "***") {
            ++i;
        }
        html << "<p>" << renderInline(joinLines(lines, start, i)) << "</p>";
    }
    return html.str();
}

} // namespace securitor::core
