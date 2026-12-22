#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace securitor::infrastructure {

enum class EncryptionAvailability { Available, Unavailable, NotIntegrated };

struct BencCapabilities {
    EncryptionAvailability memoryApi = EncryptionAvailability::NotIntegrated;
    EncryptionAvailability fileApi = EncryptionAvailability::NotIntegrated;
    // FIPS 203 ML-KEM (BENC 2.0.0+, container v7) availability.
    bool mlkemAvailable = false;
    std::string version;
    std::string detail;
};

// FIPS 203 parameter sets (values match BENC_MLKEM_*).
enum class MlkemParamSet : int {
    K512 = 512,
    K768 = 768,
    K1024 = 1024,
};

// Streaming/file encryption-cryption result (BENC v2.1.x, container v8).
struct BencStreamResult {
    bool ok = false;
    bool cancelled = false;
    std::string error;
};

struct BencStreamCallbacks {
    std::function<void(uint64_t done, uint64_t total)> progress;
    std::function<bool()> cancelled;
};

struct BencMlkemKeyPair {
    std::vector<uint8_t> publicKey;
    std::vector<uint8_t> secretKey;
    bool ok = false;
    std::string error;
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

    // --- BENC 2.0.0 FIPS 203 ML-KEM (container v7) ---
    // Generate an ML-KEM key pair using BENC's platform RNG.
    static BencMlkemKeyPair mlkemGenerateKeyPair(MlkemParamSet ps);
    // Encrypt with ML-KEM public key + password (BENC_MODE_HYBRID).
    static BencEncryptResult encryptMemoryHybrid(const std::vector<uint8_t> &plaintext,
                                                 const std::string &password,
                                                 const std::vector<uint8_t> &publicKey,
                                                 MlkemParamSet ps);
    // Decrypt a hybrid container with password + ML-KEM secret key.
    static BencDecryptResult decryptMemoryHybrid(const std::vector<uint8_t> &ciphertext,
                                                 const std::string &password,
                                                 const std::vector<uint8_t> &secretKey);
    // Parse a key file: raw binary, or base64 text keys (BENC keygen output).
    static bool parseMlkemKey(const std::string &raw, MlkemParamSet *ps,
                              std::vector<uint8_t> *key, bool isPublic);
    // Serialize key as base64 text (BENC CLI default format).
    static std::string encodeMlkemKey(const std::vector<uint8_t> &key);

    // --- BENC v2.1.x streaming/file API (container v8, bounded memory) ---
    static bool streamApiAvailable();
    static BencStreamResult encryptFileStream(const std::string &inPath,
                                              const std::string &outPath,
                                              const std::string &password,
                                              bool overwriteApproved,
                                              const BencStreamCallbacks &cb = {});
    static BencStreamResult decryptFileStream(const std::string &inPath,
                                              const std::string &outPath,
                                              const std::string &password,
                                              bool overwriteApproved,
                                              const BencStreamCallbacks &cb = {});
    static BencStreamResult encryptFileStreamHybrid(const std::string &inPath,
                                                    const std::string &outPath,
                                                    const std::string &password,
                                                    const std::vector<uint8_t> &publicKey,
                                                    MlkemParamSet ps,
                                                    bool overwriteApproved,
                                                    const BencStreamCallbacks &cb = {});
    static BencStreamResult decryptFileStreamHybrid(const std::string &inPath,
                                                    const std::string &outPath,
                                                    const std::string &password,
                                                    const std::vector<uint8_t> &secretKey,
                                                    bool overwriteApproved,
                                                    const BencStreamCallbacks &cb = {});

    // Get info about a BENC container without decrypting.
    struct ContainerInfo {
        bool ok = false;
        std::string error;
        int containerVersion = 0;
        int format = 0;      // 0=binary, 1=text
        int mode = 0;        // 0=password, 1=pq, 2=hybrid
        int mlkemParamSet = 0; // 512/768/1024 or 0 when KEM unused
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
