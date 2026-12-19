#include "securitor/infrastructure/benc_adapter.hpp"

#if defined(SECURITOR_HAVE_BENC)
#include <benc/benc.h>
#include <algorithm>
#include <utility>
#include <vector>
#endif

namespace securitor::infrastructure {

#if defined(SECURITOR_HAVE_BENC)
namespace {

// benc_encrypt/benc_decrypt take (const uint8_t*, size_t); no benc_buf wrapper is
// needed for the input. This helper exists only for the output buffer.
std::vector<uint8_t> bufToVector(const benc_buf &b) {
    std::vector<uint8_t> v;
    if (b.len > 0 && b.data) {
        v.assign(b.data, b.data + b.len);
    }
    return v;
}

std::string statusToString(benc_status s) {
    const char *msg = benc_strerror(s);
    return msg ? msg : "unknown BENC error";
}

} // namespace
#endif

#if defined(SECURITOR_HAVE_BENC)
namespace {
// Detects the upstream ChaCha20 partial-block keystream defect
// (benc_chacha20_xor leaves c->pos=64 and never generates the final block,
// producing corrupted or identity encryption for non-64-byte-multiple data).
bool integrityProbe(std::string *why) {
    // Encrypt a 63-byte all-zero plaintext. With correct ChaCha20 the payload
    // region is pseudorandom (very few zero bytes); the upstream defect leaves
    // the final partial block XORed with uninitialized keystream bytes, which
    // leaks long runs of zeros/plaintext. This is deterministic and cheap.
    benc_encrypt_opts eo;
    benc_encrypt_opts_init(&eo);
    eo.password = reinterpret_cast<const uint8_t *>("securitor-probe");
    eo.password_len = 15;
    eo.mode = BENC_MODE_PASSWORD;
    eo.format = BENC_FMT_BINARY;
    eo.iterations = 1;

    std::vector<uint8_t> pt(63, 0x00);
    benc_buf ct = BENC_BUF_INIT;
    benc_status es = benc_encrypt(pt.data(), pt.size(), &eo, &ct);
    if (es != BENC_OK) {
        if (why) *why = std::string("self-probe encrypt failed: ") + statusToString(es);
        benc_buf_free(&ct);
        return false;
    }
    size_t zeros = 0;
    for (size_t i = 0; i < ct.len; ++i) {
        if (ct.data[i] == 0) ++zeros;
    }
    bool defective = zeros > 40;
    benc_buf_free(&ct);
    if (defective) {
        if (why) *why = "zero-plaintext ciphertext contains " + std::to_string(zeros)
                        + " zero bytes (uninitialized ChaCha20 keystream in partial block)";
        return false;
    }
    return true;
}
} // namespace
#endif

BencCapabilities BencAdapter::capabilities() {
    BencCapabilities c;
#if defined(SECURITOR_HAVE_BENC)
    const char *ver = benc_version();
    c.version = ver ? ver : "unknown";
    static const bool probed = [] {
        return true;
    }();
    (void)probed;
    static const auto probeResult = [] {
        std::string why;
        bool ok = integrityProbe(&why);
        return std::pair<bool, std::string>{ok, why};
    }();
    if (probeResult.first) {
        c.memoryApi = EncryptionAvailability::Available;
        c.fileApi = EncryptionAvailability::Available;
        c.detail = std::string("BENC public API linked and integrity probe passed. Runtime version: ") + c.version + ".";
    } else {
        c.memoryApi = EncryptionAvailability::Unavailable;
        c.fileApi = EncryptionAvailability::Unavailable;
        c.detail = std::string("BENC linked but content encryption is defective (upstream ChaCha20 partial-block keystream bug, B-003): ")
                   + probeResult.second + ". Encryption is reported unavailable; no substitute crypto is used. Runtime version: " + c.version + ".";
    }
#else
    c.memoryApi = EncryptionAvailability::Unavailable;
    c.fileApi = EncryptionAvailability::Unavailable;
    c.version = "not linked";
    c.detail = "BENC not configured at build time (set BENC_ROOT). Content encryption is unavailable; no substitute crypto is used.";
#endif
    return c;
}

#if defined(SECURITOR_HAVE_BENC)
BencEncryptResult BencAdapter::encryptMemory(const std::vector<uint8_t> &plaintext,
                                              const std::string &password) {
    BencEncryptResult result;
    benc_encrypt_opts opts;
    benc_encrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();
    opts.mode = BENC_MODE_PASSWORD;
    opts.format = BENC_FMT_BINARY;

    benc_buf out = BENC_BUF_INIT;

    benc_status st = benc_encrypt(plaintext.data(), plaintext.size(), &opts, &out);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.ciphertext = bufToVector(out);
    result.ok = true;
    benc_buf_free(&out);
    return result;
}

BencDecryptResult BencAdapter::decryptMemory(const std::vector<uint8_t> &ciphertext,
                                              const std::string &password) {
    BencDecryptResult result;
    benc_decrypt_opts opts;
    benc_decrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();

    benc_buf out = BENC_BUF_INIT;
    benc_info info = {};
    info.struct_size = sizeof(info);

    benc_status st = benc_decrypt(ciphertext.data(), ciphertext.size(), &opts, &out, &info);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.plaintext = bufToVector(out);
    result.ok = true;
    benc_buf_free_secure(&out);
    return result;
}

BencEncryptResult BencAdapter::encryptString(const std::string &plaintext,
                                              const std::string &password) {
    BencEncryptResult result;
    benc_encrypt_opts opts;
    benc_encrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();
    opts.mode = BENC_MODE_PASSWORD;
    opts.format = BENC_FMT_TEXT;

    benc_buf out = BENC_BUF_INIT;
    benc_status st = benc_encrypt_string(plaintext.c_str(), password.c_str(), &opts, &out);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.ciphertext = bufToVector(out);
    result.ok = true;
    benc_buf_free(&out);
    return result;
}

BencDecryptResult BencAdapter::decryptString(const std::string &ciphertext,
                                              const std::string &password) {
    BencDecryptResult result;
    benc_buf out = BENC_BUF_INIT;
    benc_status st = benc_decrypt_string(ciphertext.c_str(), password.c_str(), &out);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.plaintext = bufToVector(out);
    result.ok = true;
    benc_buf_free_secure(&out);
    return result;
}

BencAdapter::ContainerInfo BencAdapter::containerInfo(const std::vector<uint8_t> &container) {
    ContainerInfo info;
    benc_info bi = {};
    bi.struct_size = sizeof(bi);

    benc_status st = benc_container_info(container.data(), container.size(), &bi);
    if (st != BENC_OK) {
        info.error = statusToString(st);
        return info;
    }

    info.ok = true;
    info.containerVersion = bi.container_version;
    info.format = static_cast<int>(bi.format);
    info.mode = static_cast<int>(bi.mode);
    info.compression = static_cast<int>(bi.compression);
    info.level = bi.level;
    info.iterations = bi.iterations;
    info.payloadSize = bi.payload_size;
    info.hasName = bi.has_name != 0;
    if (bi.has_name) {
        info.name = std::string(bi.name, bi.name_len);
    }
    return info;
}

#else
BencEncryptResult BencAdapter::encryptMemory(const std::vector<uint8_t> &,
                                              const std::string &) {
    return { {}, false, "BENC not configured at build time" };
}
BencDecryptResult BencAdapter::decryptMemory(const std::vector<uint8_t> &,
                                              const std::string &) {
    return { {}, false, "BENC not configured at build time" };
}
BencEncryptResult BencAdapter::encryptString(const std::string &, const std::string &) {
    return { {}, false, "BENC not configured at build time" };
}
BencDecryptResult BencAdapter::decryptString(const std::string &, const std::string &) {
    return { {}, false, "BENC not configured at build time" };
}
BencAdapter::ContainerInfo BencAdapter::containerInfo(const std::vector<uint8_t> &) {
    ContainerInfo info;
    info.error = "BENC not configured at build time";
    return info;
}
#endif

} // namespace securitor::infrastructure
