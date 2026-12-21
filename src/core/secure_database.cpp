#include "securitor/core/secure_database.hpp"

#include "securitor/core/settings.hpp"
#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/infrastructure/file_store.hpp"

#include <algorithm>
#include <filesystem>

namespace securitor::core {

SecureDatabase::SecureDatabase(std::string snapshotPath)
    : path_(std::move(snapshotPath)) {}

SecureDatabase::~SecureDatabase() { close(); }

bool SecureDatabase::open(const std::string &password, std::string *error) {
    if (password.empty()) {
        if (error) *error = "password must not be empty";
        return false;
    }
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        if (error) *error = "BENC content encryption unavailable: " + caps.detail;
        return false;
    }
    password_ = password;
    if (!db_.openInMemory(error)) return false;

    std::string blob;
    if (infrastructure::FileStore::exists(path_)) {
        std::string readErr;
        if (!infrastructure::FileStore::readText(path_, &blob, &readErr)) {
            if (error) *error = "cannot read vault: " + readErr;
            db_.close();
            return false;
        }
        if (blob.empty()) {
            if (error) *error = "vault file is empty";
            db_.close();
            return false;
        }
        // Legacy migration: an earlier build stored a plaintext SQLite file at
        // this path. Detect the SQLite header, import into the encrypted vault,
        // and atomically replace the plaintext file.
        if (blob.size() >= 16 && blob.compare(0, 16, "SQLite format 3\0", 16) == 0) {
            Database legacy(path_);
            std::string legacyErr;
            if (!legacy.open(&legacyErr)) {
                if (error) *error = "cannot open legacy plaintext database: " + legacyErr;
                db_.close();
                return false;
            }
            std::string image;
            if (!legacy.serialize(&image, error)) {
                db_.close();
                return false;
            }
            legacy.close();
            if (!db_.deserialize(image, error)) {
                db_.close();
                return false;
            }
            empty_ = false;
            if (!persist(error)) {
                db_.close();
                return false;
            }
            // Remove legacy SQLite sidecar files so no plaintext WAL/SHM remains.
            std::error_code ec;
            std::filesystem::remove(path_ + "-wal", ec);
            std::filesystem::remove(path_ + "-shm", ec);
            std::filesystem::remove(path_ + "-journal", ec);
            return true;
        }
        std::vector<uint8_t> ct(blob.begin(), blob.end());
        auto dec = infrastructure::BencAdapter::decryptMemory(ct, password);
        if (!dec.ok) {
            if (error) *error = "vault unlock failed: " + dec.error;
            db_.close();
            return false;
        }
        std::string image(dec.plaintext.begin(), dec.plaintext.end());
        if (!db_.deserialize(image, error)) {
            db_.close();
            return false;
        }
        empty_ = false;
    } else {
        empty_ = true;
    }
    return true;
}

void SecureDatabase::close() {
    if (db_.isOpen()) db_.close();
    if (!password_.empty()) {
        std::fill(password_.begin(), password_.end(), '\0');
        password_.clear();
    }
    empty_ = true;
}

bool SecureDatabase::seal(const std::string &plain, std::string *out,
                          std::string *error) const {
    if (!out) { if (error) *error = "null output"; return false; }
    if (!db_.isOpen() || password_.empty()) {
        if (error) *error = "vault is locked";
        return false;
    }
    if (failSealForTest_) {
        if (error) *error = "simulated seal failure";
        return false;
    }
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        if (error) *error = "BENC content encryption unavailable";
        return false;
    }
    std::vector<uint8_t> pt(plain.begin(), plain.end());
    auto enc = infrastructure::BencAdapter::encryptMemory(pt, password_);
    if (!enc.ok) {
        if (error) *error = "seal failed: " + enc.error;
        return false;
    }
    out->assign(enc.ciphertext.begin(), enc.ciphertext.end());
    return true;
}

bool SecureDatabase::unseal(const std::string &sealed, std::string *out,
                            std::string *error) const {
    if (!out) { if (error) *error = "null output"; return false; }
    if (!db_.isOpen() || password_.empty()) {
        if (error) *error = "vault is locked";
        return false;
    }
    if (failUnsealForTest_) {
        if (error) *error = "simulated unseal failure";
        return false;
    }
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        if (error) *error = "BENC content encryption unavailable";
        return false;
    }
    std::vector<uint8_t> ct(sealed.begin(), sealed.end());
    auto dec = infrastructure::BencAdapter::decryptMemory(ct, password_);
    if (!dec.ok) {
        if (error) *error = "unseal failed: " + dec.error;
        return false;
    }
    out->assign(dec.plaintext.begin(), dec.plaintext.end());
    return true;
}

bool SecureDatabase::persist(std::string *error) {
    if (failPersistForTest_) {
        if (error) *error = "simulated persist failure";
        return false;
    }
    if (!db_.isOpen()) {
        if (error) *error = "vault not open";
        return false;
    }
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        if (error) *error = "BENC content encryption unavailable: " + caps.detail;
        return false;
    }
    std::string image;
    if (!db_.serialize(&image, error)) return false;
    std::vector<uint8_t> plain(image.begin(), image.end());
    auto enc = infrastructure::BencAdapter::encryptMemory(plain, password_);
    if (!enc.ok) {
        if (error) *error = "vault encryption failed: " + enc.error;
        return false;
    }
    const std::string blob(enc.ciphertext.begin(), enc.ciphertext.end());
    if (!infrastructure::FileStore::writeTextAtomic(path_, blob, error)) return false;
    empty_ = false;
    return true;
}

bool SecureDatabase::captureImage(std::string *out, std::string *error) {
    if (!db_.isOpen()) {
        if (error) *error = "vault not open";
        return false;
    }
    return db_.serialize(out, error);
}

bool SecureDatabase::restoreImage(const std::string &image, std::string *error) {
    if (!db_.isOpen()) {
        if (error) *error = "vault not open";
        return false;
    }
    if (image.empty()) {
        if (error) *error = "empty vault image";
        return false;
    }
    return db_.deserialize(image, error);
}

} // namespace securitor::core
