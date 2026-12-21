#include "securitor/core/workspace_store_sqlite.hpp"

namespace securitor::core {

WorkspaceStoreSqlite::WorkspaceStoreSqlite(Database *shared) : db_(shared) {}

WorkspaceStoreSqlite::~WorkspaceStoreSqlite() = default;

bool WorkspaceStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_) {
        if (error) *error = "null database";
        return false;
    }
    if (!db_->isOpen() && !db_->open(error)) return false;
    const char *schema = R"(
        CREATE TABLE IF NOT EXISTS workspace_nodes (
            id TEXT PRIMARY KEY,
            parent_id TEXT NOT NULL,
            name TEXT NOT NULL,
            is_folder INTEGER NOT NULL,
            size INTEGER NOT NULL DEFAULT 0,
            modified INTEGER NOT NULL DEFAULT 0,
            encrypted INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS workspace_content (
            node_id TEXT PRIMARY KEY,
            container BLOB NOT NULL
        );
    )";
    if (!db_->exec(schema, error)) return false;
    initialized_ = true;
    return true;
}

bool WorkspaceStoreSqlite::load(WorkspaceModel *model, std::string *error) const {
    if (!model) {
        if (error) *error = "null output";
        return false;
    }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    auto stmt = db_->prepare(
        "SELECT id, parent_id, name, is_folder, size, modified, encrypted FROM workspace_nodes;",
        error);
    bool first = stmt.step(error);
    if (!first) {
        if (stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        return true; // empty -> keep default root
    }
    std::vector<WorkspaceNode> nodes;
    do {
        WorkspaceNode n;
        n.id = stmt.getText(0);
        n.parentId = stmt.getText(1);
        n.name = stmt.getText(2);
        n.type = stmt.getBool(3) ? NodeType::Folder : NodeType::File;
        n.size = static_cast<uint64_t>(stmt.getInt64(4));
        n.modified = stmt.getInt64(5);
        n.encrypted = stmt.getBool(6);
        if (!n.id.empty()) nodes.push_back(std::move(n));
    } while (stmt.step(error));
    if (stmt.hasError()) {
        if (error && error->empty()) *error = stmt.lastError();
        return false;
    }
    if (nodes.empty()) return true;
    return model->restore(nodes, error);
}

bool WorkspaceStoreSqlite::save(const WorkspaceModel &model, std::string *error) const {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    bool ok = db_->exec("DELETE FROM workspace_nodes;", error);
    for (const auto &n : model.snapshot()) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO workspace_nodes(id, parent_id, name, is_folder, size, modified, encrypted) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);", error);
        if (!stmt.bind(1, n.id) || !stmt.bind(2, n.parentId) || !stmt.bind(3, n.name) ||
            !stmt.bind(4, n.type == NodeType::Folder ? 1 : 0) ||
            !stmt.bind(5, static_cast<int64_t>(n.size)) ||
            !stmt.bind(6, n.modified) ||
            !stmt.bind(7, n.encrypted ? 1 : 0)) {
            ok = false;
            break;
        }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

bool WorkspaceStoreSqlite::saveContent(const std::string &nodeId, const std::string &sealed,
                                       std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    if (failNextWrite_) {
        failNextWrite_ = false;
        db_->rollback(nullptr);
        if (error) *error = "simulated sqlite write failure";
        return false;
    }
    bool ok = true;
    auto stmt = db_->prepare(
        "INSERT INTO workspace_content(node_id, container) VALUES(?, ?) "
        "ON CONFLICT(node_id) DO UPDATE SET container=excluded.container;", error);
    if (!stmt.bind(1, nodeId) || !stmt.bindBlob(2, sealed)) {
        ok = false;
    } else {
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

bool WorkspaceStoreSqlite::loadContent(const std::string &nodeId, std::string *sealed,
                                       std::string *error) const {
    if (!sealed) { if (error) *error = "null output"; return false; }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    auto stmt = db_->prepare("SELECT container FROM workspace_content WHERE node_id=?;", error);
    if (!stmt.bind(1, nodeId)) { if (error) *error = "bind failed"; return false; }
    if (!stmt.step(error)) {
        if (stmt.hasError()) { if (error && error->empty()) *error = stmt.lastError(); }
        else if (error) *error = "content not found";
        return false;
    }
    *sealed = stmt.getBlob(0);
    return true;
}

bool WorkspaceStoreSqlite::removeContent(const std::string &nodeId, std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    if (failNextWrite_) {
        failNextWrite_ = false;
        db_->rollback(nullptr);
        if (error) *error = "simulated sqlite write failure";
        return false;
    }
    auto stmt = db_->prepare("DELETE FROM workspace_content WHERE node_id=?;", error);
    bool ok = stmt.bind(1, nodeId);
    if (ok) {
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

bool WorkspaceStoreSqlite::saveWithContent(const WorkspaceModel &model,
                                           const std::string &nodeId,
                                           const std::string &sealed, std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    bool ok = true;
    auto fail = [&]() {
        ok = false;
    };
    if (!db_->exec("DELETE FROM workspace_nodes;", error)) fail();
    if (ok && failNextWrite_) {
        failNextWrite_ = false;
        db_->rollback(nullptr);
        if (error) *error = "simulated sqlite write failure";
        return false;
    }
    for (const auto &n : model.snapshot()) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO workspace_nodes(id, parent_id, name, is_folder, size, modified, encrypted) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);", error);
        if (!stmt.bind(1, n.id) || !stmt.bind(2, n.parentId) || !stmt.bind(3, n.name) ||
            !stmt.bind(4, n.type == NodeType::Folder ? 1 : 0) ||
            !stmt.bind(5, static_cast<int64_t>(n.size)) || !stmt.bind(6, n.modified) ||
            !stmt.bind(7, n.encrypted ? 1 : 0)) { fail(); break; }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) fail();
    }
    if (ok) {
        auto stmt = db_->prepare(
            "INSERT INTO workspace_content(node_id, container) VALUES(?, ?) "
            "ON CONFLICT(node_id) DO UPDATE SET container=excluded.container;", error);
        if (!stmt.bind(1, nodeId) || !stmt.bindBlob(2, sealed)) fail();
        else {
            stmt.step(error);
            if (!stmt.lastStepSuccess()) fail();
        }
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

bool WorkspaceStoreSqlite::removeWithContent(const WorkspaceModel &model,
                                             const std::vector<std::string> &contentIds,
                                             std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    bool ok = true;
    if (!db_->exec("DELETE FROM workspace_nodes;", error)) ok = false;
    if (ok && failNextWrite_) {
        failNextWrite_ = false;
        db_->rollback(nullptr);
        if (error) *error = "simulated sqlite write failure";
        return false;
    }
    for (const auto &n : model.snapshot()) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO workspace_nodes(id, parent_id, name, is_folder, size, modified, encrypted) "
            "VALUES(?, ?, ?, ?, ?, ?, ?);", error);
        if (!stmt.bind(1, n.id) || !stmt.bind(2, n.parentId) || !stmt.bind(3, n.name) ||
            !stmt.bind(4, n.type == NodeType::Folder ? 1 : 0) ||
            !stmt.bind(5, static_cast<int64_t>(n.size)) || !stmt.bind(6, n.modified) ||
            !stmt.bind(7, n.encrypted ? 1 : 0)) { ok = false; break; }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    for (const auto &cid : contentIds) {
        if (!ok) break;
        auto stmt = db_->prepare("DELETE FROM workspace_content WHERE node_id=?;", error);
        if (!stmt.bind(1, cid)) { ok = false; break; }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

} // namespace securitor::core
