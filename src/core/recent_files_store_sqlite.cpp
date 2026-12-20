#include "securitor/core/recent_files_store_sqlite.hpp"

#include <string>

namespace securitor::core {

RecentFilesStoreSqlite::RecentFilesStoreSqlite(std::string dbPath)
    : ownDb_(std::move(dbPath)), db_(&ownDb_) {}

RecentFilesStoreSqlite::RecentFilesStoreSqlite(Database *shared) : db_(shared) {}

RecentFilesStoreSqlite::~RecentFilesStoreSqlite() = default;

bool RecentFilesStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_->isOpen() && !db_->open(error)) return false;

    std::string schema = R"(
        CREATE TABLE IF NOT EXISTS recent_files (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            path TEXT NOT NULL UNIQUE,
            type TEXT NOT NULL,
            pinned INTEGER NOT NULL DEFAULT 0,
            added_at INTEGER NOT NULL DEFAULT (strftime('%s','now'))
        );
    )";
    if (!db_->exec(schema, error)) return false;

    initialized_ = true;
    return true;
}

bool RecentFilesStoreSqlite::load(RecentFiles *out, std::string *error) const {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    RecentFiles r;
    auto stmt = db_->prepare(
        "SELECT path, type, pinned FROM recent_files ORDER BY added_at DESC;", error);
    bool first = stmt.step(error);
    if (!first) {
        if (stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        *out = std::move(r); // no rows
        return true;
    }

    do {
        RecentFile f;
        f.path = stmt.getText(0);
        f.type = stmt.getText(1);
        f.pinned = stmt.getBool(2);
        r.entries_.push_back(std::move(f));
    } while (stmt.step(error));

    if (stmt.hasError()) {
        if (error && error->empty()) *error = stmt.lastError();
        return false;
    }
    *out = std::move(r);
    return true;
}

bool RecentFilesStoreSqlite::save(const RecentFiles &recent, std::string *error) const {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;

    bool ok = true;
    // Delete all and re-insert for simplicity (small dataset)
    if (!db_->exec("DELETE FROM recent_files;", error)) ok = false;

    for (size_t i = 0; ok && i < recent.entries().size(); ++i) {
        const auto &f = recent.entries()[i];
        auto stmt = db_->prepare(
            "INSERT INTO recent_files(path, type, pinned, added_at) VALUES(?, ?, ?, ?);", error);
        if (!stmt.bind(1, f.path) || !stmt.bind(2, f.type) ||
            !stmt.bind(3, f.pinned ? 1 : 0) ||
            !stmt.bind(4, int64_t(recent.entries().size() - i))) {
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

} // namespace securitor::core
