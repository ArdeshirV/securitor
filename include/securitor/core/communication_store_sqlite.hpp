#pragma once

#include "securitor/core/communication_model.hpp"
#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

// Persists non-content communication metadata (identities, contacts, conversation
// structure). Message bodies are intentionally NOT stored here: they must be
// encrypted through BENC, which is currently fail-closed (B-003).
// NOTE: this metadata is stored unencrypted in the local SQLite database.
class CommunicationStoreSqlite {
public:
    explicit CommunicationStoreSqlite(std::string dbPath);
    // Shares an already-opened Database (e.g. an encrypted in-memory vault).
    explicit CommunicationStoreSqlite(Database *shared);
    ~CommunicationStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(CommunicationModel *model, std::string *error = nullptr) const;
    bool save(const CommunicationModel &model, std::string *error = nullptr) const;

private:
    Database ownDb_;
    mutable Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
