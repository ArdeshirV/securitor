#pragma once

#include "securitor/core/database.hpp"

#include <string>

namespace securitor::core {

// Encrypted-at-rest SQLite storage.
//
// BENC exposes whole-container encryption only (no random-access page API), so
// the database lives in memory (SQLite :memory:, no disk WAL/journal/temp) and
// is persisted as a single BENC-encrypted snapshot written atomically.
//
// Security properties:
// - On-disk snapshot is a BENC container; not readable by ordinary SQLite tools.
// - No plaintext WAL/SHM/journal/temp files are created by SQLite.
// - Tampering / wrong password fail decryption (BENC authenticated container).
// - A corrupt/invalid snapshot is refused, never silently overwritten.
class SecureDatabase {
public:
    explicit SecureDatabase(std::string snapshotPath);
    ~SecureDatabase();

    // Opens and decrypts the snapshot (or creates an empty vault if absent).
    // If the snapshot exists and cannot be decrypted, returns false and leaves
    // the vault closed (fail-closed; the file is preserved).
    bool open(const std::string &password, std::string *error = nullptr);
    void close();

    bool isOpen() const { return db_.isOpen(); }
    bool isEmpty() const { return empty_; }

    // Encrypts the current in-memory image and writes it atomically.
    bool persist(std::string *error = nullptr);

    Database *db() { return &db_; }
    const Database *db() const { return &db_; }
    const std::string &path() const { return path_; }

private:
    std::string path_;
    std::string password_;
    Database db_;
    bool empty_ = false;
};

} // namespace securitor::core
