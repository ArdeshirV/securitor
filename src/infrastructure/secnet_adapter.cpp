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
    s.discoveryAvailable = true;  // IPv4 broadcast + dual-stack IPv6 SNPD discovery (not authentication)
    s.detail = "libsecnet " + s.version + " linked (ABI 2): TLS 1.3 session/messaging/file transfer (sync + async progress/pause/resume/cancel), IPv4/IPv6 transport, dual-stack discovery (IPv4 broadcast + IPv6 loopback/link-local multicast, zone suffix preserved), authenticated relay. Loopback verified; real LAN/WAN not verified.";
#else
    s.compiled = false;
    s.version = "not linked";
    s.detail = "libsecnet not configured at build time (set SECNET_ROOT/SECNET_LIBRARY).";
#endif
    return s;
}

} // namespace securitor::infrastructure
