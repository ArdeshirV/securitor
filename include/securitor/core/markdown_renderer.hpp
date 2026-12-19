#pragma once

#include <string>

namespace securitor::core {

// Minimal, safe Markdown-to-HTML renderer for local preview.
// Raw HTML is always escaped; only http/https links are emitted.
class MarkdownRenderer {
public:
    static std::string toHtml(const std::string &markdown);
    static std::string escapeHtml(const std::string &text);
};

} // namespace securitor::core
