#pragma once

#include "securitor/core/database.hpp"
#include "securitor/core/workspace_model.hpp"

#include <string>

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

private:
    Database *db_ = nullptr;
    bool initialized_ = false;
};

} // namespace securitor::core
