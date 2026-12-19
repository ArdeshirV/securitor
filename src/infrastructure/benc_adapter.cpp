#include "securitor/infrastructure/benc_adapter.hpp"

#include <benc/benc.h>

#include <cstring>
#include <stdexcept>
#include <vector>

namespace securitor::infrastructure {

namespace {

// Copy bytes into a benc_buf, owning the memory via benc_buf_free.
benc_buf makeBuf(const std::vector<uint8_t> &data) {
    benc_buf b = BENC_BUF_INIT;
    if (!data.empty()) {
        b.data = const_cast<uint8_t *>(data.data());
        b.len = data.size();
        b.cap = data.size();
    }
    return b;
}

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

BencCapabilities BencAdapter::capabilities() {
    BencCapabilities c;
    c.memoryApi = EncryptionAvailability::Available;
    c.fileApi = EncryptionAvailability::Available; // benc_container_info/verify available
    c.version = benc_version() ? benc_version() : "1.10.0";
    c.detail = "BENC v1.10.0 public API available: encrypt/decrypt memory/string, container info/verify, selftest.";
    return c;
}

BencEncryptResult BencAdapter::encryptMemory(const std::vector<uint8_t> &plaintext,
                                              const std::string &password) {
    BencEncryptResult result;
    benc_encrypt_opts opts;
    benc_encrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();
    opts.mode = BENC_MODE_PASSWORD;
    opts.format = BENC_FMT_BINARY;

    benc_buf in = makeBuf(plaintext);
    benc_buf out = BENC_BUF_INIT;

    benc_status st = benc_encrypt(in.data, in.len, &opts, &out);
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

    benc_buf in = makeBuf(ciphertext);
    benc_buf out = BENC_BUF_INIT;
    benc_info info = {};
    info.struct_size = sizeof(info);

    benc_status st = benc_decrypt(in.data, in.len, &opts, &out, &info);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.plaintext = bufToVector(out);
    result.ok = true;
    benc_buf_free(&out);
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
    benc_decrypt_opts opts;
    benc_decrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();

    benc_buf out = BENC_BUF_INIT;
    benc_status st = benc_decrypt_string(ciphertext.c_str(), password.c_str(), &out);
    if (st != BENC_OK) {
        result.error = statusToString(st);
        benc_buf_free(&out);
        return result;
    }

    result.plaintext = bufToVector(out);
    result.ok = true;
    benc_buf_free(&out);
    return result;
}

BencAdapter::ContainerInfo BencAdapter::containerInfo(const std::vector<uint8_t> &container) {
    ContainerInfo info;
    benc_buf in = makeBuf(container);
    benc_info bi = {};
    bi.struct_size = sizeof(bi);

    benc_status st = benc_container_info(in.data, in.len, &bi);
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

} // namespace securitor::infrastructure
