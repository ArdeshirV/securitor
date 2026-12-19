#pragma once

#include <cstdint>
#include <string>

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
};

} // namespace securitor::infrastructure
