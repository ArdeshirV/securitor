#include "securitor/core/database.hpp"

#include <sqlite3.h>
#include <cstring>
#include <stdexcept>

namespace securitor::core {

Database::Database(std::string path) : path_(std::move(path)) {}

Database::~Database() {
    if (open_) close();
}

Database::Database(Database&& other) noexcept
    : db_(other.db_), path_(std::move(other.path_)), open_(other.open_) {
    other.db_ = nullptr;
    other.open_ = false;
}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        if (open_) close();
        db_ = other.db_;
        path_ = std::move(other.path_);
        open_ = other.open_;
        other.db_ = nullptr;
        other.open_ = false;
    }
    return *this;
}

bool Database::open(std::string *error) {
    if (open_) return true;
    int rc = sqlite3_open_v2(path_.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        if (error) *error = sqlite3_errmsg(db_);
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        return false;
    }
    sqlite3_exec(db_, "PRAGMA journal_mode=WAL;", nullptr, nullptr, nullptr);
    sqlite3_exec(db_, "PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);
    open_ = true;
    return true;
}

bool Database::openInMemory(std::string *error) {
    if (open_) return true;
    int rc = sqlite3_open_v2(":memory:", &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        if (error) *error = sqlite3_errmsg(db_);
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        return false;
    }
    // Ensure SQLite never spills sensitive pages to disk.
    sqlite3_exec(db_, "PRAGMA temp_store=MEMORY;", nullptr, nullptr, nullptr);
    sqlite3_exec(db_, "PRAGMA journal_mode=MEMORY;", nullptr, nullptr, nullptr);
    sqlite3_exec(db_, "PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);
    open_ = true;
    return true;
}

bool Database::serialize(std::string *out, std::string *error) const {
    if (!out) { if (error) *error = "null output"; return false; }
    if (!open_) { if (error) *error = "database not open"; return false; }
    sqlite3_int64 size = 0;
    unsigned char *image = sqlite3_serialize(db_, "main", &size, 0);
    if (!image) {
        if (error) *error = sqlite3_errmsg(db_);
        return false;
    }
    out->assign(reinterpret_cast<const char *>(image), static_cast<size_t>(size));
    sqlite3_free(image);
    return true;
}

bool Database::deserialize(const std::string &image, std::string *error) {
    if (!open_) { if (error) *error = "database not open"; return false; }
    if (image.empty()) return true;
    unsigned char *copy = static_cast<unsigned char *>(sqlite3_malloc(static_cast<int>(image.size())));
    if (!copy) { if (error) *error = "out of memory"; return false; }
    std::memcpy(copy, image.data(), image.size());
    // SQLITE_DESERIALIZE_FREEONCLOSE transfers ownership to SQLite.
    int rc = sqlite3_deserialize(db_, "main", copy,
                                 static_cast<sqlite3_int64>(image.size()),
                                 static_cast<sqlite3_int64>(image.size()),
                                 SQLITE_DESERIALIZE_FREEONCLOSE | SQLITE_DESERIALIZE_RESIZEABLE);
    if (rc != SQLITE_OK) {
        if (error) *error = sqlite3_errmsg(db_);
        sqlite3_free(copy);
        return false;
    }
    return true;
}

void Database::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
    open_ = false;
}

bool Database::exec(const std::string &sql, std::string *error) const {
    if (!open_) {
        if (error) *error = "database not open";
        return false;
    }
    char *errmsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg);
    if (rc != SQLITE_OK) {
        if (error) *error = errmsg ? errmsg : "unknown SQLite error";
        sqlite3_free(errmsg);
        return false;
    }
    return true;
}

Database::Statement Database::prepare(const std::string &sql, std::string *error) const {
    if (!open_) {
        if (error) *error = "database not open";
        return Statement(nullptr);
    }
    sqlite3_stmt *stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        if (error) *error = sqlite3_errmsg(db_);
        return Statement(nullptr);
    }
    return Statement(stmt);
}

bool Database::beginTransaction(std::string *error) const {
    return exec("BEGIN TRANSACTION;", error);
}

bool Database::commit(std::string *error) const {
    return exec("COMMIT;", error);
}

bool Database::rollback(std::string *error) const {
    return exec("ROLLBACK;", error);
}

int64_t Database::lastInsertRowId() const {
    return db_ ? sqlite3_last_insert_rowid(db_) : 0;
}

int Database::changes() const {
    return db_ ? sqlite3_changes(db_) : 0;
}

Database::Statement::~Statement() {
    if (stmt_) sqlite3_finalize(stmt_);
}

Database::Statement::Statement(Statement&& other) noexcept : stmt_(other.stmt_), done_(other.done_) {
    other.stmt_ = nullptr;
    other.done_ = false;
}

Database::Statement& Database::Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {
        if (stmt_) sqlite3_finalize(stmt_);
        stmt_ = other.stmt_;
        done_ = other.done_;
        other.stmt_ = nullptr;
        other.done_ = false;
    }
    return *this;
}

bool Database::Statement::bind(int index, const std::string &value) {
    return sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

bool Database::Statement::bind(int index, int value) { return bind(index, static_cast<int64_t>(value)); }

bool Database::Statement::bind(int index, int64_t value) {
    return sqlite3_bind_int64(stmt_, index, value) == SQLITE_OK;
}

bool Database::Statement::bind(int index, double value) {
    return sqlite3_bind_double(stmt_, index, value) == SQLITE_OK;
}

bool Database::Statement::bindNull(int index) {
    return sqlite3_bind_null(stmt_, index) == SQLITE_OK;
}

bool Database::Statement::step(std::string *error) {
    lastStepFailed_ = false;
    if (!stmt_) {
        if (error) *error = "statement not prepared";
        error_ = "statement not prepared";
        lastStepFailed_ = true;
        return false;
    }
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) {
        done_ = false;
        error_.clear();
        return true;
    }
    if (rc == SQLITE_DONE) {
        done_ = true;
        error_.clear();
        return false;
    }
    error_ = sqlite3_errmsg(sqlite3_db_handle(stmt_));
    lastStepFailed_ = true;
    if (error) *error = error_;
    return false;
}

bool Database::Statement::bindBlob(int index, const std::string &value) {
    return sqlite3_bind_blob(stmt_, index, value.data(), static_cast<int>(value.size()),
                             SQLITE_TRANSIENT) == SQLITE_OK;
}

std::string Database::Statement::getBlob(int col) const {
    const void *data = sqlite3_column_blob(stmt_, col);
    const int len = sqlite3_column_bytes(stmt_, col);
    if (!data || len <= 0) return std::string();
    return std::string(static_cast<const char *>(data), static_cast<size_t>(len));
}

std::string Database::Statement::getText(int col) const {
    const unsigned char *text = sqlite3_column_text(stmt_, col);
    return text ? std::string(reinterpret_cast<const char*>(text)) : std::string();
}

int64_t Database::Statement::getInt64(int col) const {
    return sqlite3_column_int64(stmt_, col);
}

double Database::Statement::getDouble(int col) const {
    return sqlite3_column_double(stmt_, col);
}

bool Database::Statement::getBool(int col) const {
    return sqlite3_column_int(stmt_, col) != 0;
}

bool Database::Statement::isNull(int col) const {
    return sqlite3_column_type(stmt_, col) == SQLITE_NULL;
}

int Database::Statement::columnCount() const {
    return sqlite3_column_count(stmt_);
}

void Database::Statement::reset() {
    if (stmt_) {
        sqlite3_reset(stmt_);
        done_ = false;
        lastStepFailed_ = false;
        error_.clear();
    }
}

} // namespace securitor::core
