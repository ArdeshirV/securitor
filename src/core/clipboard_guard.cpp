#include "securitor/core/clipboard_guard.hpp"

namespace securitor::core {

void ClipboardGuard::remember(const std::string &content) {
    content_ = content;
    owned_ = !content.empty();
}

void ClipboardGuard::forget() {
    if (!content_.empty()) {
        for (char &c : content_) c = '\0';
        content_.clear();
    }
    owned_ = false;
}

bool ClipboardGuard::shouldClear(const std::string &current) const {
    return owned_ && !content_.empty() && current == content_;
}

bool ClipboardGuard::takeIfOwned(const std::string &current) {
    if (!shouldClear(current)) {
        // Clipboard was replaced by someone else; stop tracking it.
        forget();
        return false;
    }
    forget();
    return true;
}

} // namespace securitor::core
