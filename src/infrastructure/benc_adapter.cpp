#include "securitor/infrastructure/benc_adapter.hpp"

#if defined(SECURITOR_HAVE_BENC)
#include <benc/benc.h>
#include <benc/benc_stream.h>
#include <filesystem>
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>
#endif

namespace securitor::infrastructure {

#if defined(SECURITOR_HAVE_BENC)
namespace {

std::vector<uint8_t> bufToVector(const benc_buf &b) {
    std::vector<uint8_t> v;
    if (b.len > 0 && b.data) {
        v.assign(b.data, b.data + b.len);
    }
    return v;
}

std::string statusToString(benc_status s) {
    if (s == BENC_E_UNSUPPORTED) {
        return "unsupported container format (BENC 2.0.0 supports container v7 only; "
               "legacy Kyber v5/v6 containers must be re-encrypted with BENC 2.0.0)";
    }
    const char *msg = benc_strerror(s);
    return msg ? msg : "unknown BENC error";
}

int parseVersionMajor(const char *version) {
    if (!version) return 0;
    int major = 0;
    const char *p = version;
    while (*p && std::isdigit(static_cast<unsigned char>(*p))) {
        major = major * 10 + (*p - '0');
        ++p;
    }
    return major;
}

benc_mlkem_param_set toBencParamSet(MlkemParamSet ps) {
    switch (ps) {
    case MlkemParamSet::K512: return BENC_MLKEM_512;
    case MlkemParamSet::K1024: return BENC_MLKEM_1024;
    case MlkemParamSet::K768:
    default: return BENC_MLKEM_768;
    }
}

MlkemParamSet toMlkemParamSet(int v) {
    if (v == BENC_MLKEM_512) return MlkemParamSet::K512;
    if (v == BENC_MLKEM_1024) return MlkemParamSet::K1024;
    return MlkemParamSet::K768;
}

const char kB64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64Encode(const std::vector<uint8_t> &in) {
    std::string out;
    out.reserve(((in.size() + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < in.size()) {
        uint32_t v = (static_cast<uint32_t>(in[i]) << 16) |
                     (static_cast<uint32_t>(in[i + 1]) << 8) |
                     static_cast<uint32_t>(in[i + 2]);
        out += kB64Alphabet[(v >> 18) & 63];
        out += kB64Alphabet[(v >> 12) & 63];
        out += kB64Alphabet[(v >> 6) & 63];
        out += kB64Alphabet[v & 63];
        i += 3;
    }
    if (i + 1 == in.size()) {
        uint32_t v = static_cast<uint32_t>(in[i]) << 16;
        out += kB64Alphabet[(v >> 18) & 63];
        out += kB64Alphabet[(v >> 12) & 63];
        out += "==";
    } else if (i + 2 == in.size()) {
        uint32_t v = (static_cast<uint32_t>(in[i]) << 16) |
                     (static_cast<uint32_t>(in[i + 1]) << 8);
        out += kB64Alphabet[(v >> 18) & 63];
        out += kB64Alphabet[(v >> 12) & 63];
        out += kB64Alphabet[(v >> 6) & 63];
        out += '=';
    }
    return out;
}

int b64Value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

bool base64Decode(const std::string &in, std::vector<uint8_t> *out) {
    std::string clean;
    clean.reserve(in.size());
    for (char c : in) {
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
        clean += c;
    }
    if (clean.empty() || clean.size() % 4 != 0) return false;
    out->clear();
    out->reserve((clean.size() / 4) * 3);
    for (size_t i = 0; i < clean.size(); i += 4) {
        int a = b64Value(clean[i]);
        int b = b64Value(clean[i + 1]);
        if (a < 0 || b < 0) return false;
        int c = clean[i + 2] == '=' ? -2 : b64Value(clean[i + 2]);
        int d = clean[i + 3] == '=' ? -2 : b64Value(clean[i + 3]);
        if (c == -1 || d == -1) return false;
        const bool last = (i + 4 == clean.size());
        if (c == -2 && (!last || d != -2)) return false;
        if (c == -2) {
            out->push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
            continue;
        }
        if (d == -2 && !last) return false;
        out->push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
        out->push_back(static_cast<uint8_t>(((b & 15) << 4) | (c >> 2)));
        if (d != -2) out->push_back(static_cast<uint8_t>(((c & 3) << 6) | d));
    }
    return true;
}

// Functional probe: encrypt/decrypt a small payload through the public memory API.
bool functionalProbe(std::string *why) {
    if (benc_abi_version() < 1) {
        if (why) *why = "unexpected BENC ABI version";
        return false;
    }
    benc_encrypt_opts eo;
    benc_encrypt_opts_init(&eo);
    const char pw[] = "probe";
    eo.password = reinterpret_cast<const uint8_t *>(pw);
    eo.password_len = sizeof(pw) - 1;
    eo.mode = BENC_MODE_PASSWORD;
    eo.format = BENC_FMT_BINARY;
    const uint8_t sample[3] = {0x11, 0x22, 0x33};
    benc_buf ct = BENC_BUF_INIT;
    if (benc_encrypt(sample, sizeof sample, &eo, &ct) != BENC_OK) {
        if (why) *why = "encrypt probe failed";
        benc_buf_free(&ct);
        return false;
    }
    benc_decrypt_opts dop;
    benc_decrypt_opts_init(&dop);
    dop.password = reinterpret_cast<const uint8_t *>(pw);
    dop.password_len = sizeof(pw) - 1;
    benc_buf pt = BENC_BUF_INIT;
    benc_info info = {};
    info.struct_size = sizeof(info);
    benc_status st = benc_decrypt(ct.data, ct.len, &dop, &pt, &info);
    bool ok = st == BENC_OK && pt.len == sizeof sample &&
              std::memcmp(pt.data, sample, sizeof sample) == 0 && info.container_version == 7;
    if (!ok && why) *why = "round-trip probe failed or container version is not v7";
    benc_buf_free(&ct);
    benc_buf_free_secure(&pt);
    return ok;
}

} // namespace
#endif

BencCapabilities BencAdapter::capabilities() {
    BencCapabilities c;
#if defined(SECURITOR_HAVE_BENC)
    const char *ver = benc_version();
    c.version = ver ? ver : "unknown";
    static const auto probeResult = [] {
        std::string why;
        bool ok = functionalProbe(&why);
        return std::pair<bool, std::string>{ok, why};
    }();
    const int major = parseVersionMajor(ver);
    c.mlkemAvailable = major >= 2 &&
                       benc_mlkem_is_valid(BENC_MLKEM_512) &&
                       benc_mlkem_is_valid(BENC_MLKEM_768) &&
                       benc_mlkem_is_valid(BENC_MLKEM_1024);
    if (probeResult.first) {
        c.memoryApi = EncryptionAvailability::Available;
        c.fileApi = EncryptionAvailability::Available;
        c.detail = std::string("BENC public API linked and functional probe passed (container v7). Runtime version: ")
                   + c.version + (c.mlkemAvailable ? "; FIPS 203 ML-KEM-512/768/1024 available."
                                                   : "; FIPS 203 ML-KEM unavailable (BENC < 2.0.0).");
    } else {
        c.memoryApi = EncryptionAvailability::Unavailable;
        c.fileApi = EncryptionAvailability::Unavailable;
        c.detail = std::string("BENC linked but functional probe failed: ") + probeResult.second
                   + ". Encryption is reported unavailable; no substitute crypto is used. Runtime version: "
                   + c.version + ".";
    }
#else
    c.memoryApi = EncryptionAvailability::Unavailable;
    c.fileApi = EncryptionAvailability::Unavailable;
    c.mlkemAvailable = false;
    c.version = "not linked";
    c.detail = "BENC not configured at build time (set BENC_PREFIX or BENC_ROOT). Content encryption is unavailable; no substitute crypto is used.";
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

BencMlkemKeyPair BencAdapter::mlkemGenerateKeyPair(MlkemParamSet ps) {
    BencMlkemKeyPair out;
    const benc_mlkem_param_set bps = toBencParamSet(ps);
    if (!benc_mlkem_is_valid(bps)) {
        out.error = "invalid ML-KEM parameter set";
        return out;
    }
    const size_t pkCap = benc_mlkem_public_key_len(bps);
    const size_t skCap = benc_mlkem_secret_key_len(bps);
    if (pkCap == 0 || skCap == 0) {
        out.error = "ML-KEM sizes unavailable";
        return out;
    }
    out.publicKey.resize(pkCap);
    out.secretKey.resize(skCap);
    size_t pkLen = 0;
    size_t skLen = 0;
    const int rc = benc_mlkem_keygen(bps, out.publicKey.data(), pkCap, &pkLen,
                                     out.secretKey.data(), skCap, &skLen);
    if (rc != BENC_OK) {
        out.error = statusToString(static_cast<benc_status>(rc));
        out.publicKey.clear();
        out.secretKey.clear();
        return out;
    }
    out.publicKey.resize(pkLen);
    out.secretKey.resize(skLen);
    out.ok = true;
    return out;
}

BencEncryptResult BencAdapter::encryptMemoryHybrid(const std::vector<uint8_t> &plaintext,
                                                   const std::string &password,
                                                   const std::vector<uint8_t> &publicKey,
                                                   MlkemParamSet ps) {
    BencEncryptResult result;
    const benc_mlkem_param_set bps = toBencParamSet(ps);
    if (!benc_mlkem_is_valid(bps)) {
        result.error = "invalid ML-KEM parameter set";
        return result;
    }
    if (benc_mlkem_check_public_key(bps, publicKey.data(), publicKey.size()) != BENC_OK) {
        result.error = "invalid ML-KEM public key for parameter set " + std::string(benc_mlkem_name(bps) ? benc_mlkem_name(bps) : "?");
        return result;
    }
    if (password.empty()) {
        result.error = "password must not be empty for hybrid mode";
        return result;
    }
    benc_encrypt_opts opts;
    benc_encrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();
    opts.mode = BENC_MODE_HYBRID;
    opts.format = BENC_FMT_BINARY;
    opts.mlkem_param_set = bps;
    opts.kem_public_key = publicKey.data();
    opts.kem_public_key_len = publicKey.size();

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

BencDecryptResult BencAdapter::decryptMemoryHybrid(const std::vector<uint8_t> &ciphertext,
                                                   const std::string &password,
                                                   const std::vector<uint8_t> &secretKey) {
    BencDecryptResult result;
    if (secretKey.empty()) {
        result.error = "ML-KEM secret key is empty";
        return result;
    }
    if (password.empty()) {
        result.error = "password must not be empty for hybrid mode";
        return result;
    }
    benc_decrypt_opts opts;
    benc_decrypt_opts_init(&opts);
    opts.password = reinterpret_cast<const uint8_t *>(password.data());
    opts.password_len = password.size();
    opts.kem_secret_key = secretKey.data();
    opts.kem_secret_key_len = secretKey.size();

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

bool BencAdapter::parseMlkemKey(const std::string &raw, MlkemParamSet *ps,
                                std::vector<uint8_t> *key, bool isPublic) {
    if (!ps || !key) return false;
    key->clear();
    auto matchSet = [&](size_t len) -> int {
        if (isPublic) {
            if (len == BENC_MLKEM_512_PUBLIC_KEY_LEN) return BENC_MLKEM_512;
            if (len == BENC_MLKEM_768_PUBLIC_KEY_LEN) return BENC_MLKEM_768;
            if (len == BENC_MLKEM_1024_PUBLIC_KEY_LEN) return BENC_MLKEM_1024;
        } else {
            if (len == BENC_MLKEM_512_SECRET_KEY_LEN) return BENC_MLKEM_512;
            if (len == BENC_MLKEM_768_SECRET_KEY_LEN) return BENC_MLKEM_768;
            if (len == BENC_MLKEM_1024_SECRET_KEY_LEN) return BENC_MLKEM_1024;
        }
        return 0;
    };
    int found = matchSet(raw.size());
    std::vector<uint8_t> bytes(raw.begin(), raw.end());
    if (found == 0) {
        // Try base64 text (BENC CLI default key file format).
        std::vector<uint8_t> decoded;
        if (!base64Decode(raw, &decoded)) return false;
        found = matchSet(decoded.size());
        if (found == 0) return false;
        bytes = std::move(decoded);
    }
    const int rc = isPublic
        ? benc_mlkem_check_public_key(found, bytes.data(), bytes.size())
        : benc_mlkem_check_secret_key(found, bytes.data(), bytes.size());
    if (rc != BENC_OK) return false;
    *ps = toMlkemParamSet(found);
    *key = std::move(bytes);
    return true;
}

std::string BencAdapter::encodeMlkemKey(const std::vector<uint8_t> &key) {
    const std::string b64 = base64Encode(key);
    std::string out;
    for (size_t i = 0; i < b64.size(); i += 64) {
        out += b64.substr(i, 64);
        out += '\n';
    }
    return out;
}

namespace {

bool statusToStreamResult(benc_status st, BencStreamResult *r) {
    if (st == BENC_OK) { r->ok = true; r->error.clear(); return true; }
    if (st == BENC_E_CANCELLED) { r->cancelled = true; r->error = "operation cancelled"; return false; }
    if (st == BENC_E_AUTH) { r->error = "authentication failed (wrong password/key or tampered container)"; return false; }
    if (st == BENC_E_PASSWORD) { r->error = "invalid password"; return false; }
    if (st == BENC_E_UNSUPPORTED) { r->error = "unsupported container format"; return false; }
    if (st == BENC_E_INPUT) { r->error = "input file error"; return false; }
    if (st == BENC_E_OUTPUT) { r->error = "output file error"; return false; }
    if (st == BENC_E_NOMEM) { r->error = "out of memory"; return false; }
    if (st == BENC_E_RANDOM) { r->error = "random number generation failed"; return false; }
    if (st == BENC_E_FORMAT) { r->error = "malformed container"; return false; }
    if (st == BENC_E_LIMIT) { r->error = "size limit exceeded"; return false; }
    r->error = std::string("BENC error: ") + statusToString(st);
    return false;
}

struct StreamCbState {
    const BencStreamCallbacks *cb;
    uint64_t lastReported = 0;
    bool report(uint64_t done, uint64_t total) {
        if (!cb || !cb->progress) return false;
        if (done != total && done - lastReported < 1024 * 1024) return false;
        lastReported = done;
        cb->progress(done, total);
        return false;
    }
};

int streamProgressCb(void *user, uint64_t done, uint64_t total) {
    auto *st = static_cast<StreamCbState *>(user);
    if (!st) return 0;
    if (st->cb && st->cb->cancelled && st->cb->cancelled()) return 1;
    st->report(done, total);
    return 0;
}

int streamCancelCb(void *user) {
    auto *st = static_cast<StreamCbState *>(user);
    if (!st || !st->cb || !st->cb->cancelled) return 0;
    return st->cb->cancelled() ? 1 : 0;
}

BencStreamResult runFileStream(const std::string &inPath, const std::string &outPath,
                               bool overwriteApproved, bool decrypt, bool hybrid,
                               const std::string &password,
                               const std::vector<uint8_t> *kemKey, MlkemParamSet ps,
                               const BencStreamCallbacks &cb) {
    BencStreamResult r;
    if (!BencAdapter::streamApiAvailable()) { r.error = "BENC streaming API unavailable"; return r; }
    if (password.empty()) { r.error = "password must not be empty"; return r; }
    if (!overwriteApproved) {
        std::error_code ec;
        if (std::filesystem::exists(outPath, ec)) {
            r.error = "output file exists (overwrite approval required)";
            return r;
        }
    }
    benc_encrypt_opts eo;
    benc_encrypt_opts_init(&eo);
    benc_decrypt_opts dop;
    benc_decrypt_opts_init(&dop);
    benc_stream_opts so;
    benc_stream_opts_init(&so);
    if (decrypt) {
        dop.password = reinterpret_cast<const uint8_t *>(password.data());
        dop.password_len = password.size();
        if (hybrid && kemKey) {
            dop.kem_secret_key = kemKey->data();
            dop.kem_secret_key_len = kemKey->size();
        }
        so.decrypt = &dop;
    } else {
        eo.password = reinterpret_cast<const uint8_t *>(password.data());
        eo.password_len = password.size();
        if (hybrid && kemKey) {
            eo.mode = BENC_MODE_HYBRID;
            eo.mlkem_param_set = toBencParamSet(ps);
            eo.kem_public_key = kemKey->data();
            eo.kem_public_key_len = kemKey->size();
        } else {
            eo.mode = BENC_MODE_PASSWORD;
        }
        so.encrypt = &eo;
    }
    StreamCbState st;
    st.cb = &cb;
    so.progress = &streamProgressCb;
    so.progress_user = &st;
    so.cancel = &streamCancelCb;
    so.cancel_user = &st;
    const benc_status status = decrypt
        ? benc_decrypt_file(inPath.c_str(), outPath.c_str(), overwriteApproved ? 1 : 0, &so)
        : benc_encrypt_file(inPath.c_str(), outPath.c_str(), overwriteApproved ? 1 : 0, &so);
    statusToStreamResult(status, &r);
    return r;
}

} // namespace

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
    info.mlkemParamSet = static_cast<int>(bi.kem_param_set);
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


bool BencAdapter::streamApiAvailable() {
    // Streaming API is present in BENC >= 2.1; require the selected baseline
    // (2.1.11) so older 2.1.x builds are not silently accepted.
    const char *v = benc_version();
    if (!v) return false;
    int major = 0, minor = 0, patch = 0;
    if (std::sscanf(v, "%d.%d.%d", &major, &minor, &patch) != 3) return false;
    return major > 2 || (major == 2 && (minor > 1 || (minor == 1 && patch >= 11)));
}

BencStreamResult BencAdapter::encryptFileStream(const std::string &inPath, const std::string &outPath,
                                               const std::string &password, bool overwriteApproved,
                                               const BencStreamCallbacks &cb) {
    return runFileStream(inPath, outPath, overwriteApproved, false, false, password, nullptr,
                         MlkemParamSet::K768, cb);
}
BencStreamResult BencAdapter::decryptFileStream(const std::string &inPath, const std::string &outPath,
                                               const std::string &password, bool overwriteApproved,
                                               const BencStreamCallbacks &cb) {
    return runFileStream(inPath, outPath, overwriteApproved, true, false, password, nullptr,
                         MlkemParamSet::K768, cb);
}
BencStreamResult BencAdapter::encryptFileStreamHybrid(const std::string &inPath,
                                                     const std::string &outPath,
                                                     const std::string &password,
                                                     const std::vector<uint8_t> &publicKey,
                                                     MlkemParamSet ps, bool overwriteApproved,
                                                     const BencStreamCallbacks &cb) {
    if (publicKey.empty()) { BencStreamResult r; r.error = "ML-KEM public key empty"; return r; }
    const benc_mlkem_param_set bps = toBencParamSet(ps);
    if (benc_mlkem_check_public_key(bps, publicKey.data(), publicKey.size()) != BENC_OK) {
        BencStreamResult r; r.error = "invalid ML-KEM public key for parameter set"; return r;
    }
    return runFileStream(inPath, outPath, overwriteApproved, false, true, password, &publicKey, ps, cb);
}
BencStreamResult BencAdapter::decryptFileStreamHybrid(const std::string &inPath,
                                                     const std::string &outPath,
                                                     const std::string &password,
                                                     const std::vector<uint8_t> &secretKey,
                                                     bool overwriteApproved,
                                                     const BencStreamCallbacks &cb) {
    if (secretKey.empty()) { BencStreamResult r; r.error = "ML-KEM secret key empty"; return r; }
    return runFileStream(inPath, outPath, overwriteApproved, true, true, password, &secretKey,
                         MlkemParamSet::K768, cb);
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
BencMlkemKeyPair BencAdapter::mlkemGenerateKeyPair(MlkemParamSet) {
    return { {}, {}, false, "BENC not configured at build time" };
}
BencEncryptResult BencAdapter::encryptMemoryHybrid(const std::vector<uint8_t> &,
                                                   const std::string &,
                                                   const std::vector<uint8_t> &,
                                                   MlkemParamSet) {
    return { {}, false, "BENC not configured at build time" };
}
BencDecryptResult BencAdapter::decryptMemoryHybrid(const std::vector<uint8_t> &,
                                                   const std::string &,
                                                   const std::vector<uint8_t> &) {
    return { {}, false, "BENC not configured at build time" };
}
bool BencAdapter::parseMlkemKey(const std::string &, MlkemParamSet *,
                                std::vector<uint8_t> *, bool) {
    return false;
}
std::string BencAdapter::encodeMlkemKey(const std::vector<uint8_t> &) {
    return {};
}
BencAdapter::ContainerInfo BencAdapter::containerInfo(const std::vector<uint8_t> &) {
    ContainerInfo info;
    info.error = "BENC not configured at build time";
    return info;
}
#endif
#if !defined(SECURITOR_HAVE_BENC)



bool BencAdapter::streamApiAvailable() { return false; }
BencStreamResult BencAdapter::encryptFileStream(const std::string &, const std::string &,
                                               const std::string &, bool, const BencStreamCallbacks &) {
    BencStreamResult r; r.error = "BENC not configured at build time"; return r;
}
BencStreamResult BencAdapter::decryptFileStream(const std::string &, const std::string &,
                                               const std::string &, bool, const BencStreamCallbacks &) {
    BencStreamResult r; r.error = "BENC not configured at build time"; return r;
}
BencStreamResult BencAdapter::encryptFileStreamHybrid(const std::string &, const std::string &,
                                                     const std::string &, const std::vector<uint8_t> &,
                                                     MlkemParamSet, bool, const BencStreamCallbacks &) {
    BencStreamResult r; r.error = "BENC not configured at build time"; return r;
}
BencStreamResult BencAdapter::decryptFileStreamHybrid(const std::string &, const std::string &,
                                                     const std::string &, const std::vector<uint8_t> &,
                                                     bool, const BencStreamCallbacks &) {
    BencStreamResult r; r.error = "BENC not configured at build time"; return r;
}

#endif

} // namespace securitor::infrastructure
