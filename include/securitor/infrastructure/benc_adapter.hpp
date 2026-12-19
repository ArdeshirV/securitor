#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace securitor::infrastructure {

enum class EncryptionAvailability { Available, Unavailable, NotIntegrated };

struct BencCapabilities {
    EncryptionAvailability memoryApi = EncryptionAvailability::NotIntegrated;
    EncryptionAvailability fileApi = EncryptionAvailability::NotIntegrated;
    std::string version;
    std::string detail;
};

// Result of a BENC encryption operation.
struct BencEncryptResult {
    std::vector<uint8_t> ciphertext;
    bool ok = false;
    std::string error;
};

// Result of a BENC decryption operation.
struct BencDecryptResult {
    std::vector<uint8_t> plaintext;
    bool ok = false;
    std::string error;
};

// Adapter boundary for BENC content encryption.
// BENC v1.10.0+ public API is now available. All content encryption/decryption
// goes through this adapter; Securitor never implements duplicate crypto.
class BencAdapter {
public:
    static BencCapabilities capabilities();

    // Encrypt memory buffer using password-based mode.
    static BencEncryptResult encryptMemory(const std::vector<uint8_t> &plaintext,
                                           const std::string &password);

    // Decrypt memory buffer using password-based mode.
    static BencDecryptResult decryptMemory(const std::vector<uint8_t> &ciphertext,
                                           const std::string &password);

    // Encrypt a UTF-8 string.
    static BencEncryptResult encryptString(const std::string &plaintext,
                                           const std::string &password);

    // Decrypt a UTF-8 string.
    static BencDecryptResult decryptString(const std::string &ciphertext,
                                           const std::string &password);

    // Get info about a BENC container without decrypting.
    struct ContainerInfo {
        bool ok = false;
        std::string error;
        int containerVersion = 0;
        int format = 0;      // 0=binary, 1=text
        int mode = 0;        // 0=password, 1=pq, 2=hybrid
        int compression = 0; // 0=none, 1=lzma2, 2=zstd
        int level = 0;
        uint32_t iterations = 0;
        uint64_t payloadSize = 0;
        bool hasName = false;
        std::string name;
    };
    static ContainerInfo containerInfo(const std::vector<uint8_t> &container);
};

} // namespace securitor::infrastructure
