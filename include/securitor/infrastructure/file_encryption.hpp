#pragma once

#include "securitor/infrastructure/benc_adapter.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace securitor::infrastructure {

struct FileCryptoResult {
    bool ok = false;
    std::string error;
    uint64_t inputBytes = 0;
    uint64_t outputBytes = 0;
};

// File-level content encryption/decryption through BENC's public API only.
// - Never overwrites an existing output unless overwriteApproved is true.
// - Refuses inputs larger than kMaxInMemoryBytes (no streaming file API in BENC).
// - Ciphertext is written atomically; decryption writes the explicitly approved
//   plaintext output path. No other plaintext temporary files are created.
class FileEncryption {
public:
    static constexpr uint64_t kMaxInMemoryBytes = 64ull * 1024 * 1024;

    static FileCryptoResult encryptFile(const std::string &inputPath,
                                        const std::string &outputPath,
                                        const std::string &password,
                                        bool overwriteApproved);

    static FileCryptoResult decryptFile(const std::string &inputPath,
                                        const std::string &outputPath,
                                        const std::string &password,
                                        bool overwriteApproved);

    // Hybrid (password + FIPS 203 ML-KEM) file encryption. Key files use BENC's
    // key formats: raw binary or base64 text; the parameter set and key type are
    // inferred from size (public 800/1184/1568, secret 1632/2400/3168 bytes).
    static bool parseKeyFile(const std::string &path, std::vector<uint8_t> *key,
                             bool isPublic, std::string *error,
                             MlkemParamSet *psOut = nullptr);
    static FileCryptoResult encryptFileHybrid(const std::string &inputPath,
                                              const std::string &outputPath,
                                              const std::string &password,
                                              const std::string &publicKeyPath,
                                              bool overwriteApproved);
    static FileCryptoResult decryptFileHybrid(const std::string &inputPath,
                                              const std::string &outputPath,
                                              const std::string &password,
                                              const std::string &secretKeyPath,
                                              bool overwriteApproved);
};

} // namespace securitor::infrastructure
