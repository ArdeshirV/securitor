#include "securitor/core/document_store_sqlite.hpp"

#include <cstdio>
#include <random>

namespace securitor::core {

namespace {

std::string newId() {
    static thread_local std::mt19937_64 rng([] {
        std::random_device rd;
        return (static_cast<uint64_t>(rd()) << 32) ^ rd();
    }());
    char buf[33];
    std::snprintf(buf, sizeof buf, "%016llx%016llx",
                  static_cast<unsigned long long>(rng()),
                  static_cast<unsigned long long>(rng()));
    return std::string(buf, 32);
}

} // namespace

DocumentStoreSqlite::DocumentStoreSqlite(Database *shared) : db_(shared) {}

DocumentStoreSqlite::~DocumentStoreSqlite() = default;

bool DocumentStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_) {
        if (error) *error = "null database";
        return false;
    }
    if (!db_->isOpen() && !db_->open(error)) return false;
    const char *schema = R"(
        CREATE TABLE IF NOT EXISTS vault_documents (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            format TEXT NOT NULL,
            encoding TEXT NOT NULL,
            line_ending TEXT NOT NULL,
            content TEXT NOT NULL
        );
    )";
    if (!db_->exec(schema, error)) return false;
    initialized_ = true;
    return true;
}

std::string DocumentStoreSqlite::save(DocumentRecord record, std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return {};
    }
    if (record.name.empty()) {
        if (error) *error = "document name must not be empty";
        return {};
    }
    if (record.id.empty()) record.id = newId();
    if (record.format.empty()) record.format = "txt";
    if (record.encoding.empty()) record.encoding = "utf-8";
    if (record.lineEnding.empty()) record.lineEnding = "lf";
    if (!db_->beginTransaction(error)) return {};
    bool ok = true;
    auto stmt = db_->prepare(
        "INSERT INTO vault_documents(id, name, format, encoding, line_ending, content) "
        "VALUES(?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET name=excluded.name, "
        "format=excluded.format, encoding=excluded.encoding, line_ending=excluded.line_ending, "
        "content=excluded.content;", error);
    if (!stmt.bind(1, record.id) || !stmt.bind(2, record.name) || !stmt.bind(3, record.format) ||
        !stmt.bind(4, record.encoding) || !stmt.bind(5, record.lineEnding) ||
        !stmt.bind(6, record.content)) {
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
    if (!ok) return {};
    return record.id;
}

bool DocumentStoreSqlite::load(const std::string &id, DocumentRecord *out, std::string *error) const {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    auto stmt = db_->prepare(
        "SELECT id, name, format, encoding, line_ending, content FROM vault_documents WHERE id=?;",
        error);
    if (!stmt.bind(1, id)) {
        if (error) *error = "bind failed";
        return false;
    }
    if (!stmt.step(error)) {
        if (stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
        } else if (error) {
            *error = "document not found";
        }
        return false;
    }
    out->id = stmt.getText(0);
    out->name = stmt.getText(1);
    out->format = stmt.getText(2);
    out->encoding = stmt.getText(3);
    out->lineEnding = stmt.getText(4);
    out->content = stmt.getText(5);
    return true;
}

bool DocumentStoreSqlite::remove(const std::string &id, std::string *error) {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    auto stmt = db_->prepare("DELETE FROM vault_documents WHERE id=?;", error);
    bool ok = stmt.bind(1, id);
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

std::vector<DocumentStoreSqlite::DocumentRecord> DocumentStoreSqlite::list(std::string *error) const {
    std::vector<DocumentRecord> out;
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return out;
    }
    auto stmt = db_->prepare(
        "SELECT id, name, format FROM vault_documents ORDER BY name;", error);
    bool first = stmt.step(error);
    if (!first && stmt.hasError()) {
        if (error && error->empty()) *error = stmt.lastError();
        return out;
    }
    if (first) {
        do {
            DocumentRecord r;
            r.id = stmt.getText(0);
            r.name = stmt.getText(1);
            r.format = stmt.getText(2);
            if (!r.id.empty()) out.push_back(std::move(r));
        } while (stmt.step(error));
    }
    return out;
}

} // namespace securitor::core
