#pragma once

#include "securitor/infrastructure/benc_adapter.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace securitor::infrastructure {

struct FileCryptoResult {
    bool ok = false;
    std::string error;
    uint64_t inputBytes = 0;
    uint64_t outputBytes = 0;
};

struct FileCryptoCallbacks {
    std::function<void(uint64_t done, uint64_t total)> progress;
    std::function<bool()> cancelled;
};

// File-level content encryption/decryption through BENC's public API only.
// - New files use BENC v2.1 streaming (container v8, incremental, bounded
//   memory) via benc_encrypt_file/benc_decrypt_file; no whole-file buffering.
// - Legacy v5/v6/v7 containers are still decrypted through the BENC memory API
//   (bounded by kMaxLegacyMemoryBytes, since the memory API requires whole-buffer).
// - Never overwrites an existing output unless overwriteApproved is true.
// - Output uses BENC's temp-file + atomic rename; failed/cancelled runs leave no output.
class FileEncryption {
public:
    // Legacy whole-buffer API cap (v5/v6/v7 containers only).
    static constexpr uint64_t kMaxLegacyMemoryBytes = 64ull * 1024 * 1024;

    static FileCryptoResult encryptFile(const std::string &inputPath,
                                        const std::string &outputPath,
                                        const std::string &password,
                                        bool overwriteApproved,
                                        const FileCryptoCallbacks &cb = {});

    static FileCryptoResult decryptFile(const std::string &inputPath,
                                        const std::string &outputPath,
                                        const std::string &password,
                                        bool overwriteApproved,
                                        const FileCryptoCallbacks &cb = {});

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
                                              bool overwriteApproved,
                                              const FileCryptoCallbacks &cb = {});
    static FileCryptoResult decryptFileHybrid(const std::string &inputPath,
                                              const std::string &outputPath,
                                              const std::string &password,
                                              const std::string &secretKeyPath,
                                              bool overwriteApproved,
                                              const FileCryptoCallbacks &cb = {});
};

} // namespace securitor::infrastructure
