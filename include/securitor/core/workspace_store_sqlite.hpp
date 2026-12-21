#pragma once

#include "securitor/core/database.hpp"
#include "securitor/core/workspace_model.hpp"

#include <string>
#include <vector>

namespace securitor::core {

// Persists the logical workspace hierarchy (opaque ids, names, parent links,
// sizes, encrypted flags) inside the encrypted vault database.
class WorkspaceStoreSqlite {
public:
    explicit WorkspaceStoreSqlite(Database *shared);
    ~WorkspaceStoreSqlite();

    bool initialize(std::string *error = nullptr);
    bool load(WorkspaceModel *model, std::string *error = nullptr) const;
    bool save(const WorkspaceModel &model, std::string *error = nullptr) const;

    // Per-file content: caller supplies a sealed container (BENC-encrypted).
    bool saveContent(const std::string &nodeId, const std::string &sealed,
                     std::string *error = nullptr);
    bool loadContent(const std::string &nodeId, std::string *sealed,
                     std::string *error = nullptr) const;
    bool removeContent(const std::string &nodeId, std::string *error = nullptr);

    // Atomic operations: workspace metadata + content row in one transaction.
    bool saveWithContent(const WorkspaceModel &model, const std::string &nodeId,
                         const std::string &sealed, std::string *error = nullptr);
    bool removeWithContent(const WorkspaceModel &model,
                           const std::vector<std::string> &contentIds,
                           std::string *error = nullptr);

    // Test-only: fail the next content write mid-transaction (one-shot).
    void setFailNextWriteForTest() { failNextWrite_ = true; }

private:
    Database *db_ = nullptr;
    bool initialized_ = false;
    bool failNextWrite_ = false;
};

} // namespace securitor::core
