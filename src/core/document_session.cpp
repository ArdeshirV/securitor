#include "securitor/core/document_session.hpp"

namespace securitor::core {

int DocumentSession::openDocument(std::string path, std::string content) {
    TextDocument doc(path);
    doc.load(std::move(content));
    docs_.push_back(std::move(doc));
    active_ = static_cast<int>(docs_.size()) - 1;
    return active_;
}

int DocumentSession::newDocument() {
    docs_.emplace_back();
    active_ = static_cast<int>(docs_.size()) - 1;
    return active_;
}

bool DocumentSession::close(int index) {
    if (index < 0 || index >= static_cast<int>(docs_.size())) return false;
    docs_.erase(docs_.begin() + index);
    if (docs_.empty()) {
        active_ = -1;
    } else if (active_ > index) {
        --active_;
    } else if (active_ == index) {
        if (active_ >= static_cast<int>(docs_.size())) active_ = static_cast<int>(docs_.size()) - 1;
    }
    return true;
}

bool DocumentSession::setActive(int index) {
    if (index < 0 || index >= static_cast<int>(docs_.size())) return false;
    active_ = index;
    return true;
}

TextDocument *DocumentSession::active() {
    if (active_ < 0 || active_ >= static_cast<int>(docs_.size())) return nullptr;
    return &docs_[static_cast<size_t>(active_)];
}

const TextDocument *DocumentSession::active() const {
    if (active_ < 0 || active_ >= static_cast<int>(docs_.size())) return nullptr;
    return &docs_[static_cast<size_t>(active_)];
}

TextDocument *DocumentSession::at(int index) {
    if (index < 0 || index >= static_cast<int>(docs_.size())) return nullptr;
    return &docs_[static_cast<size_t>(index)];
}

const TextDocument *DocumentSession::at(int index) const {
    if (index < 0 || index >= static_cast<int>(docs_.size())) return nullptr;
    return &docs_[static_cast<size_t>(index)];
}

bool DocumentSession::setActiveContent(std::string content) {
    auto *doc = active();
    if (!doc) return false;
    doc->setContent(std::move(content));
    return true;
}

bool DocumentSession::markActiveSaving() {
    auto *doc = active();
    if (!doc) return false;
    doc->markSaving();
    return true;
}

bool DocumentSession::markActiveSaved() {
    auto *doc = active();
    if (!doc) return false;
    doc->markSaved();
    return true;
}

bool DocumentSession::markActiveError(std::string error) {
    auto *doc = active();
    if (!doc) return false;
    doc->markError(std::move(error));
    return true;
}

bool DocumentSession::setActivePath(std::string path) {
    auto *doc = active();
    if (!doc) return false;
    // Keep detected line ending and in-memory content; only path changes.
    TextDocument next(path);
    next.load(TextDocument::convertFromLf(doc->content(), doc->lineEnding()));
    *doc = std::move(next);
    return true;
}

bool DocumentSession::setActiveLineEnding(LineEnding e) {
    auto *doc = active();
    if (!doc) return false;
    doc->setLineEnding(e);
    return true;
}

bool DocumentSession::openVaultDocument(std::string id, std::string name, std::string content,
                                        TextEncoding enc, LineEnding le) {
    TextDocument doc("vault://" + id + "/" + name);
    doc.setContent(std::move(content));
    doc.setEncoding(enc);
    doc.setLineEnding(le);
    doc.markSaved();
    docs_.push_back(std::move(doc));
    active_ = static_cast<int>(docs_.size()) - 1;
    return true;
}

bool DocumentSession::setActiveEncoding(TextEncoding e) {
    auto *doc = active();
    if (!doc) return false;
    doc->setEncoding(e);
    return true;
}

std::vector<DocumentInfo> DocumentSession::infos() const {
    std::vector<DocumentInfo> out;
    out.reserve(docs_.size());
    for (const auto &d : docs_) {
        DocumentInfo info;
        info.path = d.path();
        info.state = d.state();
        info.error = d.error();
        auto st = d.stats();
        info.characters = st.characters;
        info.lines = st.lines;
        out.push_back(std::move(info));
    }
    return out;
}

} // namespace securitor::core
