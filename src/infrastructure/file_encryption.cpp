#include "securitor/infrastructure/file_encryption.hpp"

#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/infrastructure/file_store.hpp"
#include "securitor/core/settings.hpp"

#include <filesystem>
#include <fstream>
#include <cstring>
#include <vector>

namespace securitor::infrastructure {

namespace {

FileCryptoResult fail(const std::string &msg) {
    FileCryptoResult r;
    r.error = msg;
    return r;
}

bool readAllBytes(const std::string &path, std::vector<uint8_t> *out, uint64_t *sizeOut, std::string *error) {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) {
        if (error) *error = "cannot stat input: " + ec.message();
        return false;
    }
    if (sz > FileEncryption::kMaxLegacyMemoryBytes) {
        if (error) *error = "input exceeds maximum in-memory size limit";
        return false;
    }
    if (sizeOut) *sizeOut = static_cast<uint64_t>(sz);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open input file";
        return false;
    }
    out->assign(static_cast<size_t>(sz), 0);
    if (sz > 0) {
        in.read(reinterpret_cast<char *>(out->data()), static_cast<std::streamsize>(sz));
        if (!in) {
            if (error) *error = "failed to read input file";
            return false;
        }
    }
    return true;
}

// Ciphertext uses atomic write; plaintext is written directly (no plaintext
// temporary file is created on disk) to the user-approved output path.
FileCryptoResult writeOutput(const std::string &outputPath, const std::vector<uint8_t> &data,
                             uint64_t inputBytes, bool atomic) {
    std::error_code ec;
    std::filesystem::path p(outputPath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        if (ec) return fail("cannot create output directory: " + ec.message());
    }
    if (atomic) {
        std::string err;
        const std::string text(reinterpret_cast<const char *>(data.data()), data.size());
        if (!core::writeFileAtomic(outputPath, text, &err)) return fail("write failed: " + err);
    } else {
        // Plaintext is never staged in a temporary file (user-approved output
        // path only); on any write failure remove the partial destination so
        // no truncated plaintext is left behind.
        std::ofstream out(outputPath, std::ios::binary | std::ios::trunc);
        if (!out) return fail("cannot open output file for writing");
        bool writeOk = true;
        if (!data.empty()) {
            out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
            if (!out) writeOk = false;
        }
        out.flush();
        if (!out) writeOk = false;
        const auto written = out.tellp();
        out.close();
        if (writeOk && (written < 0 || static_cast<uint64_t>(written) != data.size())) writeOk = false;
        if (!writeOk) {
            std::error_code rmEc;
            std::filesystem::remove(outputPath, rmEc);
            return fail("failed to write output file (partial output removed)");
        }
    }
    FileCryptoResult r;
    r.ok = true;
    r.inputBytes = inputBytes;
    r.outputBytes = data.size();
    return r;
}

// Best-effort secret wipe for plaintext buffers (not guaranteed for swapped/SSD).
void wipe(std::vector<uint8_t> &buf) {
    volatile uint8_t *p = buf.data();
    for (size_t i = 0; i < buf.size(); ++i) p[i] = 0;
    buf.clear();
}

void wipeStr(std::string &s) {
    volatile char *p = s.data();
    for (size_t i = 0; i < s.size(); ++i) p[i] = 0;
    s.clear();
}

bool checkOutput(const std::string &inputPath, const std::string &outputPath,
                 bool overwriteApproved, FileCryptoResult *err, bool *allowed) {
    if (outputPath.empty()) {
        *err = fail("output path is empty");
        return false;
    }
    std::error_code ec;
    if (std::filesystem::equivalent(inputPath, outputPath, ec) && !ec) {
        *err = fail("output path must differ from input path");
        return false;
    }
    // Never write through a symlink (avoids overwriting an unrelated target).
    if (std::filesystem::is_symlink(std::filesystem::symlink_status(outputPath, ec))) {
        *err = fail("output path is a symbolic link; refusing to write through it");
        return false;
    }
    if (std::filesystem::exists(outputPath, ec)) {
        if (!overwriteApproved) {
            *err = fail("output file already exists; explicit overwrite approval required");
            return false;
        }
    }
    *allowed = true;
    return true;
}

// v8 streaming containers start with "benc|8|"; other containers use the
// memory API (v5/v6/v7) and are bounded by kMaxLegacyMemoryBytes.
bool isStreamContainer(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    char hdr[7] = {};
    in.read(hdr, 7);
    return in.gcount() == 7 && std::memcmp(hdr, "benc|8|", 7) == 0;
}

} // namespace

FileCryptoResult FileEncryption::encryptFile(const std::string &inputPath,
                                             const std::string &outputPath,
                                             const std::string &password,
                                             bool overwriteApproved,
                                             const FileCryptoCallbacks &cb) {
    if (password.empty()) return fail("password must not be empty");
    // Validate paths first (trust boundary), independent of backend availability.
    FileCryptoResult cfgErr;
    bool allowed = false;
    if (!checkOutput(inputPath, outputPath, overwriteApproved, &cfgErr, &allowed) || !allowed) {
        return cfgErr;
    }
    auto caps = BencAdapter::capabilities();
    if (caps.memoryApi != EncryptionAvailability::Available) {
        return fail("BENC content encryption is unavailable: " + caps.detail);
    }
    if (!BencAdapter::streamApiAvailable()) {
        // Older BENC without streaming: fall back to bounded memory API.
        std::vector<uint8_t> plain;
        uint64_t inBytes = 0;
        std::string err;
        if (!readAllBytes(inputPath, &plain, &inBytes, &err)) return fail(err);
        auto enc = BencAdapter::encryptMemory(plain, password);
        wipe(plain);
        if (!enc.ok) return fail("encryption failed: " + enc.error);
        return writeOutput(outputPath, enc.ciphertext, inBytes, true);
    }
    // BENC v2.1 streaming (container v8): bounded memory, atomic temp+rename.
    BencStreamCallbacks bcb;
    bcb.progress = cb.progress;
    bcb.cancelled = cb.cancelled;
    auto r = BencAdapter::encryptFileStream(inputPath, outputPath, password,
                                             overwriteApproved, bcb);
    if (!r.ok) return fail(std::string(r.cancelled ? "encryption cancelled: " : "encryption failed: ") + r.error);
    FileCryptoResult fr;
    fr.ok = true;
    std::error_code ec;
    fr.inputBytes = static_cast<uint64_t>(std::filesystem::file_size(inputPath, ec));
    fr.outputBytes = static_cast<uint64_t>(std::filesystem::file_size(outputPath, ec));
    return fr;
}

FileCryptoResult FileEncryption::decryptFile(const std::string &inputPath,
                                             const std::string &outputPath,
                                             const std::string &password,
                                             bool overwriteApproved,
                                             const FileCryptoCallbacks &cb) {
    if (password.empty()) return fail("password must not be empty");
    // Validate paths first (trust boundary), independent of backend availability.
    FileCryptoResult cfgErr;
    bool allowed = false;
    if (!checkOutput(inputPath, outputPath, overwriteApproved, &cfgErr, &allowed) || !allowed) {
        return cfgErr;
    }
    auto caps = BencAdapter::capabilities();
    if (caps.memoryApi != EncryptionAvailability::Available) {
        return fail("BENC content encryption is unavailable: " + caps.detail);
    }
    if (BencAdapter::streamApiAvailable() && isStreamContainer(inputPath)) {
        BencStreamCallbacks bcb;
        bcb.progress = cb.progress;
        bcb.cancelled = cb.cancelled;
        auto r = BencAdapter::decryptFileStream(inputPath, outputPath, password,
                                                 overwriteApproved, bcb);
        if (!r.ok) return fail(std::string(r.cancelled ? "decryption cancelled: " : "decryption failed: ") + r.error);
        FileCryptoResult fr;
        fr.ok = true;
        std::error_code ec;
        fr.inputBytes = static_cast<uint64_t>(std::filesystem::file_size(inputPath, ec));
        fr.outputBytes = static_cast<uint64_t>(std::filesystem::file_size(outputPath, ec));
        return fr;
    }
    // Legacy v5/v6/v7 container: whole-buffer memory API (bounded).
    std::vector<uint8_t> cipher;
    uint64_t inBytes = 0;
    std::string err;
    if (!readAllBytes(inputPath, &cipher, &inBytes, &err)) return fail(err);
    auto dec = BencAdapter::decryptMemory(cipher, password);
    wipe(cipher);
    if (!dec.ok) return fail("decryption failed: " + dec.error);
    FileCryptoResult r = writeOutput(outputPath, dec.plaintext, inBytes, false);
    wipe(dec.plaintext);
    return r;
}

bool FileEncryption::parseKeyFile(const std::string &path, std::vector<uint8_t> *key,
                                  bool isPublic, std::string *error, MlkemParamSet *psOut) {
    if (!key) {
        if (error) *error = "null key output";
        return false;
    }
    key->clear();
    std::error_code ec;
    const auto sz = std::filesystem::file_size(path, ec);
    if (ec) {
        if (error) *error = "cannot stat key file: " + ec.message();
        return false;
    }
    if (sz == 0) {
        if (error) *error = "key file is empty";
        return false;
    }
    if (sz > 64 * 1024) {
        if (error) *error = "key file is too large";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open key file";
        return false;
    }
    std::string raw(static_cast<size_t>(sz), '\0');
    in.read(raw.data(), static_cast<std::streamsize>(sz));
    if (!in) {
        if (error) *error = "cannot read key file";
        return false;
    }
    MlkemParamSet ps{};
    const bool parsed = BencAdapter::parseMlkemKey(raw, &ps, key, isPublic);
    if (!isPublic) wipeStr(raw);
    if (!parsed) {
        if (error) *error = std::string("invalid ML-KEM ") + (isPublic ? "public" : "secret") +
                            " key file (expected FIPS 203 key, raw binary or base64)";
        return false;
    }
    if (psOut) *psOut = ps;
    return true;
}

FileCryptoResult FileEncryption::encryptFileHybrid(const std::string &inputPath,
                                                   const std::string &outputPath,
                                                   const std::string &password,
                                                   const std::string &publicKeyPath,
                                                   bool overwriteApproved,
                                                   const FileCryptoCallbacks &cb) {
    if (password.empty()) return fail("password must not be empty");
    FileCryptoResult cfgErr;
    bool allowed = false;
    if (!checkOutput(inputPath, outputPath, overwriteApproved, &cfgErr, &allowed) || !allowed) {
        return cfgErr;
    }
    auto caps = BencAdapter::capabilities();
    if (caps.memoryApi != EncryptionAvailability::Available) {
        return fail("BENC content encryption is unavailable: " + caps.detail);
    }
    if (!caps.mlkemAvailable) {
        return fail("BENC FIPS 203 ML-KEM is unavailable (BENC 2.0.0 required): " + caps.detail);
    }
    std::vector<uint8_t> publicKey;
    std::string keyErr;
    MlkemParamSet ps{};
    if (!parseKeyFile(publicKeyPath, &publicKey, true, &keyErr, &ps)) return fail(keyErr);

    if (BencAdapter::streamApiAvailable()) {
        BencStreamCallbacks bcb;
        bcb.progress = cb.progress;
        bcb.cancelled = cb.cancelled;
        auto r = BencAdapter::encryptFileStreamHybrid(inputPath, outputPath, password,
                                                       publicKey, ps, overwriteApproved, bcb);
        if (!r.ok) return fail(std::string(r.cancelled ? "encryption cancelled: " : "encryption failed: ") + r.error);
        FileCryptoResult fr;
        fr.ok = true;
        std::error_code ec;
        fr.inputBytes = static_cast<uint64_t>(std::filesystem::file_size(inputPath, ec));
        fr.outputBytes = static_cast<uint64_t>(std::filesystem::file_size(outputPath, ec));
        return fr;
    }
    std::vector<uint8_t> plain;
    uint64_t inBytes = 0;
    std::string err;
    if (!readAllBytes(inputPath, &plain, &inBytes, &err)) return fail(err);

    auto enc = BencAdapter::encryptMemoryHybrid(plain, password, publicKey, ps);
    wipe(plain);
    if (!enc.ok) return fail("encryption failed: " + enc.error);

    return writeOutput(outputPath, enc.ciphertext, inBytes, true);
}

FileCryptoResult FileEncryption::decryptFileHybrid(const std::string &inputPath,
                                                   const std::string &outputPath,
                                                   const std::string &password,
                                                   const std::string &secretKeyPath,
                                                   bool overwriteApproved,
                                                   const FileCryptoCallbacks &cb) {
    if (password.empty()) return fail("password must not be empty");
    FileCryptoResult cfgErr;
    bool allowed = false;
    if (!checkOutput(inputPath, outputPath, overwriteApproved, &cfgErr, &allowed) || !allowed) {
        return cfgErr;
    }
    auto caps = BencAdapter::capabilities();
    if (caps.memoryApi != EncryptionAvailability::Available) {
        return fail("BENC content encryption is unavailable: " + caps.detail);
    }
    if (!caps.mlkemAvailable) {
        return fail("BENC FIPS 203 ML-KEM is unavailable (BENC 2.0.0 required): " + caps.detail);
    }
    std::vector<uint8_t> secretKey;
    std::string keyErr;
    if (!parseKeyFile(secretKeyPath, &secretKey, false, &keyErr)) return fail(keyErr);

    if (BencAdapter::streamApiAvailable() && isStreamContainer(inputPath)) {
        BencStreamCallbacks bcb;
        bcb.progress = cb.progress;
        bcb.cancelled = cb.cancelled;
        auto r = BencAdapter::decryptFileStreamHybrid(inputPath, outputPath, password,
                                                       secretKey, overwriteApproved, bcb);
        if (!r.ok) return fail(std::string(r.cancelled ? "decryption cancelled: " : "decryption failed: ") + r.error);
        FileCryptoResult fr;
        fr.ok = true;
        std::error_code ec;
        fr.inputBytes = static_cast<uint64_t>(std::filesystem::file_size(inputPath, ec));
        fr.outputBytes = static_cast<uint64_t>(std::filesystem::file_size(outputPath, ec));
        return fr;
    }

    std::vector<uint8_t> cipher;
    uint64_t inBytes = 0;
    std::string err;
    if (!readAllBytes(inputPath, &cipher, &inBytes, &err)) return fail(err);

    auto info = BencAdapter::containerInfo(cipher);
    if (!info.ok) return fail("decryption failed: " + info.error);
    if (info.mode != 2) {
        return fail("container is not a hybrid (password + ML-KEM) container");
    }

    auto dec = BencAdapter::decryptMemoryHybrid(cipher, password, secretKey);
    wipe(cipher);
    if (!dec.ok) return fail("decryption failed: " + dec.error);

    FileCryptoResult r = writeOutput(outputPath, dec.plaintext, inBytes, false);
    wipe(dec.plaintext);
    return r;
}

} // namespace securitor::infrastructure
