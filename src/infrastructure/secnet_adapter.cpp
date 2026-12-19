#include "securitor/infrastructure/secnet_adapter.hpp"

#if defined(SECURITOR_HAVE_SECNET)
#include <secnet/secnet.h>
#endif

namespace securitor::infrastructure {

SecnetStatus SecnetAdapter::status() {
    SecnetStatus s;
#if defined(SECURITOR_HAVE_SECNET)
    s.compiled = true;
    s.version = secnet_version();
    s.detail = "libsecnet linked; verified capabilities: core lifecycle, framing codec, TCP listen/connect/send/recv. TLS, discovery, sessions, transfer, relay unavailable (B-002).";
#else
    s.compiled = false;
    s.version = "not linked";
    s.detail = "libsecnet not configured at build time (set SECNET_ROOT/SECNET_LIBRARY).";
#endif
    return s;
}

} // namespace securitor::infrastructure
