#pragma once

#include <string>

namespace securitor::core {

// Tracks sensitive content that Securitor placed on the system clipboard so it
// can be cleared safely later. Clearing is only permitted when the clipboard
// still holds exactly the content we copied (never erases newer user content).
class ClipboardGuard {
public:
    void remember(const std::string &content);
    void forget();
    bool owned() const { return owned_; }
    // True only if current still equals what we copied and clearing is allowed.
    bool shouldClear(const std::string &current) const;
    // Returns true and clears state if clearing is appropriate for `current`.
    bool takeIfOwned(const std::string &current);

private:
    std::string content_;
    bool owned_ = false;
};

} // namespace securitor::core
