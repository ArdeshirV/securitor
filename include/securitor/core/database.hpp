#pragma once

#include <sqlite3.h>
#include <cstdint>
#include <string>

namespace securitor::core {

class Database {
public:
    Database() = default;
    explicit Database(std::string path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) noexcept;
    Database& operator=(Database&&) noexcept;

    bool open(std::string *error = nullptr);
    // In-memory database (no disk journal/WAL/temp files). Used for encrypted
    // snapshot storage: state is serialized and encrypted by the caller.
    bool openInMemory(std::string *error = nullptr);
    void close();
    bool isOpen() const { return db_ != nullptr; }

    bool exec(const std::string &sql, std::string *error = nullptr) const;

    class Statement {
    public:
        Statement() = default;
        ~Statement();
        Statement(const Statement&) = delete;
        Statement& operator=(const Statement&) = delete;
        Statement(Statement&&) noexcept;
        Statement& operator=(Statement&&) noexcept;

        bool bind(int index, const std::string &value);
        bool bindBlob(int index, const std::string &value);
        bool bind(int index, int64_t value);
        bool bind(int index, int value);
        bool bind(int index, double value);
        bool bindNull(int index);

        bool step(std::string *error = nullptr);
        bool done() const { return done_; }
        bool lastStepSuccess() const { return stmt_ != nullptr && error_.empty() && !lastStepFailed_; }
        bool hasError() const { return lastStepFailed_; }
        const std::string &lastError() const { return error_; }

        std::string getText(int col) const;
        std::string getBlob(int col) const;
        int64_t getInt64(int col) const;
        double getDouble(int col) const;
        bool getBool(int col) const;
        bool isNull(int col) const;
        int columnCount() const;

        void reset();

    private:
        friend class Database;
        explicit Statement(sqlite3_stmt *stmt) : stmt_(stmt) {}
        sqlite3_stmt *stmt_ = nullptr;
        bool done_ = false;
        bool lastStepFailed_ = false;
        std::string error_;
    };

    Statement prepare(const std::string &sql, std::string *error = nullptr) const;

    bool beginTransaction(std::string *error = nullptr) const;
    bool commit(std::string *error = nullptr) const;
    bool rollback(std::string *error = nullptr) const;

    int64_t lastInsertRowId() const;
    int changes() const;

    // Serialize the whole database to a byte image / restore from an image.
    bool serialize(std::string *out, std::string *error = nullptr) const;
    bool deserialize(const std::string &image, std::string *error = nullptr);

private:
    sqlite3 *db_ = nullptr;
    std::string path_;
    bool open_ = false;
};

} // namespace securitor::core
