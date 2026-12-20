#pragma once

#include "securitor/core/text_document.hpp"

#include <string>
#include <vector>

namespace securitor::core {

struct DocumentInfo {
    std::string path;
    DocumentState state = DocumentState::Saved;
    std::string error;
    size_t characters = 0;
    size_t lines = 0;
};

class DocumentSession {
public:
    DocumentSession() = default;

    int openDocument(std::string path, std::string content);
    int newDocument();
    bool close(int index);
    bool setActive(int index);
    int activeIndex() const { return active_; }
    size_t count() const { return docs_.size(); }
    bool empty() const { return docs_.empty(); }

    TextDocument *active();
    const TextDocument *active() const;
    TextDocument *at(int index);
    const TextDocument *at(int index) const;

    bool setActiveContent(std::string content);
    bool markActiveSaving();
    bool markActiveSaved();
    bool markActiveError(std::string error);
    bool setActivePath(std::string path);
    bool setActiveEncoding(TextEncoding e);
    bool setActiveLineEnding(LineEnding e);
    bool openVaultDocument(std::string id, std::string name, std::string content, TextEncoding enc, LineEnding le);

    std::vector<DocumentInfo> infos() const;

private:
    std::vector<TextDocument> docs_;
    int active_ = -1;
};

} // namespace securitor::core
