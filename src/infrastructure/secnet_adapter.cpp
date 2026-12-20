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
    s.detail = "libsecnet linked (public API declares TLS, peer, session, discovery, transfer, file transfer and relay); Securitor runtime networking is not yet enabled. Dependency HEAD currently fails its own -Werror build (B-002).";
#else
    s.compiled = false;
    s.version = "not linked";
    s.detail = "libsecnet not configured at build time (set SECNET_ROOT/SECNET_LIBRARY).";
#endif
    return s;
}

} // namespace securitor::infrastructure
