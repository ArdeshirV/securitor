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
    s.tlsAvailable = true;        // Securitor wires TLS 1.3 session/messaging
    s.transferAvailable = true;   // Securitor wires framed file transfer
    s.discoveryAvailable = false; // upstream declares discovery API; not wired in Securitor
    s.detail = "libsecnet linked: TLS 1.3 session/messaging/framed file transfer implemented in Securitor (worker thread). Loopback verified. Discovery/relay APIs present upstream but not wired into UI; real LAN/WAN not verified.";
#else
    s.compiled = false;
    s.version = "not linked";
    s.detail = "libsecnet not configured at build time (set SECNET_ROOT/SECNET_LIBRARY).";
#endif
    return s;
}

} // namespace securitor::infrastructure
