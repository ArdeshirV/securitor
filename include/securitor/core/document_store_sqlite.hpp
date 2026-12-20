#pragma once

#include "securitor/core/database.hpp"

#include <string>
#include <vector>

namespace securitor::core {

// Persists document content and metadata inside the encrypted vault database.
// Content is stored in the in-memory SQLite vault and only ever written to disk
// as part of the BENC-encrypted snapshot (see SecureDatabase).
class DocumentStoreSqlite {
public:
    struct DocumentRecord {
        std::string id;
        std::string name;
        std::string format;   // txt | md | rtf
        std::string encoding; // utf-8 | utf-16le | utf-16be | latin1
        std::string lineEnding; // lf | crlf | cr
        std::string content;  // UTF-8, LF-normalized
    };

    explicit DocumentStoreSqlite(Database *shared);
    ~DocumentStoreSqlite();

    bool initialize(std::string *error = nullptr);
    // Insert or update (by id). Empty id => generate new; returns id.
    std::string save(DocumentRecord record, std::string *error = nullptr);
    bool load(const std::string &id, DocumentRecord *out, std::string *error = nullptr) const;
    bool remove(const std::string &id, std::string *error = nullptr);
    std::vector<DocumentRecord> list(std::string *error = nullptr) const;

private:
    Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
