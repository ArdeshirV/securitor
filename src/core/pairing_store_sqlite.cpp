#include "securitor/core/pairing_store_sqlite.hpp"

namespace securitor::core {

PairingStoreSqlite::PairingStoreSqlite(Database *shared) : db_(shared) {}

PairingStoreSqlite::~PairingStoreSqlite() = default;

bool PairingStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_) {
        if (error) *error = "null database";
        return false;
    }
    if (!db_->isOpen() && !db_->open(error)) return false;
    const char *schema = R"(
        CREATE TABLE IF NOT EXISTS paired_devices (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            endpoint TEXT NOT NULL,
            fingerprint TEXT NOT NULL,
            paired_at INTEGER NOT NULL DEFAULT 0
        );
    )";
    if (!db_->exec(schema, error)) return false;
    initialized_ = true;
    return true;
}

bool PairingStoreSqlite::load(std::vector<PairedDevice> *out, std::string *error) const {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    out->clear();
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    auto stmt = db_->prepare(
        "SELECT id, name, endpoint, fingerprint, paired_at FROM paired_devices ORDER BY paired_at, rowid;",
        error);
    bool first = stmt.step(error);
    if (!first) {
        if (stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        return true;
    }
    do {
        PairedDevice d;
        d.id = stmt.getText(0);
        d.name = stmt.getText(1);
        d.endpoint = stmt.getText(2);
        d.fingerprint = stmt.getText(3);
        d.pairedAt = stmt.getInt64(4);
        if (!d.id.empty()) out->push_back(std::move(d));
    } while (stmt.step(error));
    if (stmt.hasError()) {
        if (error && error->empty()) *error = stmt.lastError();
        return false;
    }
    return true;
}

bool PairingStoreSqlite::save(const std::vector<PairedDevice> &devices, std::string *error) const {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    bool ok = db_->exec("DELETE FROM paired_devices;", error);
    for (const auto &d : devices) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO paired_devices(id, name, endpoint, fingerprint, paired_at) "
            "VALUES(?, ?, ?, ?, ?);", error);
        if (!stmt.bind(1, d.id) || !stmt.bind(2, d.name) || !stmt.bind(3, d.endpoint) ||
            !stmt.bind(4, d.fingerprint) || !stmt.bind(5, d.pairedAt)) {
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
