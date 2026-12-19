#include "securitor/infrastructure/benc_adapter.hpp"

namespace securitor::infrastructure {

BencCapabilities BencAdapter::capabilities() {
    BencCapabilities c;
    c.memoryApi = EncryptionAvailability::Unavailable;
    c.fileApi = EncryptionAvailability::Unavailable;
    c.version = "1.9.5 (inspected; public API not exported)";
    c.detail = "Blocked (B-001): BENC public headers are untracked and the library exports no benc_encrypt/benc_decrypt symbols.";
    return c;
}

} // namespace securitor::infrastructure
