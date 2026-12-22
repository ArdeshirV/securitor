#include "securitor/infrastructure/secnet_transport.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

#if defined(SECURITOR_HAVE_SECNET)
#include <secnet/secnet.h>
#endif

namespace securitor::infrastructure {

namespace {

#if defined(SECURITOR_HAVE_SECNET)
struct TlsCtxDeleter {
    void operator()(secnet_tls_context_t *c) const { secnet_tls_context_destroy(c); }
};
using TlsPtr = std::unique_ptr<secnet_tls_context_t, TlsCtxDeleter>;

void dummy_io_cb(void *, secnet_status_t, size_t) {}
#endif

} // namespace

struct SecnetTransport::Impl {
#if defined(SECURITOR_HAVE_SECNET)
    secnet_context_t *ctx = nullptr;
    secnet_listener_t *listener = nullptr;
    secnet_connection_t *conn = nullptr;
    secnet_peer_t *peer = nullptr;
    secnet_session_t *session = nullptr;
    TlsPtr tls;

    bool established = false;
    std::string peerFingerprint;
    secnet_discovery_t *discovery = nullptr;
    secnet_relay_t *relay = nullptr;
    std::vector<SecnetDiscoveredPeer> discoveredPeers;

    // Async file transfer state (libsecnet 1.0.0 non-blocking API).
    secnet_file_transfer_t *ft = nullptr;
    std::atomic<bool> transferActive{false};
    std::atomic<bool> pauseRequested{false};
    std::atomic<bool> resumeRequested{false};
    std::atomic<bool> cancelRequested{false};
    SecnetTransferProgress progress;

    enum class Cmd { Listen, Connect, ConnectRelay, SendMessage, ReceiveMessage, SendFile, RecvFile, SendFileAsync, RecvFileAsync, StartDiscovery, StopDiscovery, StartRelay, StopRelay, Disconnect, Shutdown };
    struct Command {
        Cmd kind = Cmd::Shutdown;
        uint16_t port = 0;
        std::string host;
        std::string text;
        SecnetTlsParams tlsParams;
        uint32_t timeoutMs = 5000;
        uint16_t discoveryPort = 0;
        uint16_t servicePort = 0;
        bool enableBroadcast = true;
        bool tlsIsServer = false;
        std::string authSecret;
        std::string correlationId;
    };

    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Command> commands;
    std::vector<SecnetEvent> events;
    std::atomic<bool> stopRequested{false};
    std::atomic<bool> runningFlag{false};
    std::thread worker;
    std::string stateText = "Stopped";

    void emitEvent(SecnetEvent::Type t, std::string msg, std::string detail = {}, int code = 0) {
        std::lock_guard<std::mutex> lock(mutex);
        SecnetEvent e;
        e.type = t;
        e.message = std::move(msg);
        e.detail = std::move(detail);
        e.code = code;
        events.push_back(std::move(e));
    }

    void setState(const std::string &s) {
        std::lock_guard<std::mutex> lock(mutex);
        stateText = s;
    }

    static void discoveryCb(void *ud, const secnet_discovered_peer_t *p, int isNew) {
        Impl *self = static_cast<Impl *>(ud);
        if (!self || !p) return;
        {
            std::lock_guard<std::mutex> lock(self->mutex);
            bool found = false;
            for (auto &e : self->discoveredPeers) {
                if (e.peerId == p->peer_id) {
                    e.host = p->endpoint.host;
                    e.port = p->endpoint.port;
                    e.lastSeenMs = p->last_seen_ms;
                    found = true;
                    break;
                }
            }
            if (!found) {
                SecnetDiscoveredPeer e;
                e.peerId = p->peer_id;
                e.host = p->endpoint.host;
                e.port = p->endpoint.port;
                e.lastSeenMs = p->last_seen_ms;
                self->discoveredPeers.push_back(e);
            }
        }
        self->emitEvent(SecnetEvent::Type::PeerDiscovered, std::string(p->peer_id),
                        std::string(p->endpoint.host) + ":" + std::to_string(p->endpoint.port),
                        isNew ? 1 : 0);
    }

    void stopRelayLocked() {
        if (relay) {
            secnet_relay_stop(relay);
            relay = nullptr;
        }
    }

    void runStartRelay(const Command &c, std::string *error) {
        if (relay) { secnet_relay_stop(relay); relay = nullptr; }
        secnet_relay_config_t rc;
        secnet_relay_config_init(&rc);
        rc.bind_host = "0.0.0.0";
        rc.port = c.port;
        rc.max_pairs = 16;
        rc.auth_secret = c.authSecret.empty() ? nullptr : c.authSecret.c_str();
        secnet_relay_t *r = nullptr;
        secnet_status_t st = secnet_relay_start(ctx, &rc, &r);
        if (st != SECNET_OK) {
            if (error) *error = std::string("relay: ") + secnet_status_string(st);
            return;
        }
        relay = r;
        emitEvent(SecnetEvent::Type::State, "RelayListening");
    }

    void runStopRelay() {
        stopRelayLocked();
        emitEvent(SecnetEvent::Type::State, "RelayStopped");
    }

    void runConnectRelay(const Command &c, std::string *error) {
        secnet_endpoint_t ep;
        std::memset(&ep, 0, sizeof ep);
        std::snprintf(ep.host, sizeof ep.host, "%s", c.host.c_str());
        ep.port = c.port;
        secnet_status_t st = c.authSecret.empty()
            ? secnet_connection_connect_relay(ctx, &ep, c.text.c_str(), c.timeoutMs, &conn)
            : secnet_connection_connect_relay_auth(ctx, &ep, c.text.c_str(),
                                                    c.authSecret.c_str(), c.timeoutMs, &conn);
        if (st != SECNET_OK) {
            if (error) *error = std::string("connect relay: ") + secnet_status_string(st);
            return;
        }
        if (secnet_peer_create(ctx, &ep, &peer) != SECNET_OK ||
            secnet_peer_set_connection(peer, conn) != SECNET_OK) {
            if (error) *error = "failed to create relay peer";
            return;
        }
        doHandshake(c.tlsIsServer, c.tlsParams, c.timeoutMs, error);
    }

    void stopDiscoveryLocked() {
        if (discovery) {
            secnet_discovery_stop(discovery);
            discovery = nullptr;
        }
    }

    void runStartDiscovery(const Command &c, std::string *error) {
        if (discovery) { secnet_discovery_stop(discovery); discovery = nullptr; }
        secnet_discovery_config_t dc;
        secnet_discovery_config_init(&dc);
        dc.discovery_port = c.discoveryPort;
        dc.service_port = c.servicePort;
        dc.peer_id = c.text.c_str();
        dc.enable_broadcast = c.enableBroadcast ? 1 : 0;
        dc.announce_interval_ms = 500;
        dc.peer_ttl_ms = 5000;
        secnet_discovery_t *d = nullptr;
        secnet_status_t st = secnet_discovery_start(ctx, &dc, &Impl::discoveryCb, this, &d);
        if (st != SECNET_OK) {
            if (error) *error = std::string("discovery: ") + secnet_status_string(st);
            return;
        }
        discovery = d;
        {
            std::lock_guard<std::mutex> lock(mutex);
            discoveredPeers.clear();
        }
        emitEvent(SecnetEvent::Type::State, "Discovering");
    }

    void runStopDiscovery() {
        stopDiscoveryLocked();
        {
            std::lock_guard<std::mutex> lock(mutex);
            discoveredPeers.clear();
        }
        emitEvent(SecnetEvent::Type::State, "DiscoveryStopped");
    }

    void closeHandles() {
        if (session) { secnet_session_destroy(session); session = nullptr; }
        if (conn) { secnet_connection_close(conn); conn = nullptr; }
        if (peer) { secnet_peer_destroy(peer); peer = nullptr; }
        tls.reset();
        if (listener) { secnet_listener_close(listener); listener = nullptr; }
        established = false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            peerFingerprint.clear();
        }
    }

    bool makeTls(const SecnetTlsParams &p, bool server, std::string *error) {
        secnet_tls_config_t cfg;
        secnet_tls_config_init(&cfg);
        cfg.mode = server ? SECNET_TLS_SERVER : SECNET_TLS_CLIENT;
        if (!p.caFile.empty()) cfg.ca_file = p.caFile.c_str();
        if (!p.certFile.empty()) cfg.cert_file = p.certFile.c_str();
        if (!p.keyFile.empty()) cfg.key_file = p.keyFile.c_str();
        if (!p.serverName.empty()) cfg.server_name = p.serverName.c_str();
        if (!p.pinnedFingerprint.empty()) cfg.pinned_fingerprint = p.pinnedFingerprint.c_str();
        if (p.requireClientCert) cfg.require_client_cert = 1;
        cfg.handshake_timeout_ms = 5000;
        cfg.shutdown_timeout_ms = 2000;
        secnet_tls_context_t *raw = nullptr;
        secnet_status_t st = secnet_tls_context_create(&cfg, &raw);
        if (st != SECNET_OK) {
            if (error) *error = secnet_status_string(st);
            return false;
        }
        tls.reset(raw);
        return true;
    }

    bool waitEstablished(uint32_t timeoutMs) {
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::milliseconds(timeoutMs);
        while (std::chrono::steady_clock::now() < deadline) {
            if (secnet_session_get_state(session) == (secnet_status_t)SECNET_SESSION_ESTABLISHED)
                return true;
            secnet_context_poll(ctx, 10);
            if (stopRequested.load()) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return secnet_session_get_state(session) == (secnet_status_t)SECNET_SESSION_ESTABLISHED;
    }

    void captureFingerprint() {
        secnet_peer_info_t info;
        std::memset(&info, 0, sizeof info);
        if (secnet_peer_get_info(peer, &info) == SECNET_OK) {
            std::lock_guard<std::mutex> lock(mutex);
            peerFingerprint = info.cert_fingerprint;
        }
    }

    bool doHandshake(bool server, const SecnetTlsParams &p, uint32_t timeoutMs, std::string *error) {
        if (!makeTls(p, server, error)) return false;
        if (secnet_peer_set_tls_context(peer, tls.get()) != SECNET_OK ||
            secnet_session_create(ctx, peer, &session) != SECNET_OK) {
            if (error) *error = "failed to create session";
            return false;
        }
        secnet_operation_t *op = nullptr;
        secnet_status_t st = secnet_session_establish(session, timeoutMs, dummy_io_cb, nullptr, &op);
        if (st != SECNET_OK) {
            if (error) *error = std::string("establish: ") + secnet_status_string(st);
            return false;
        }
        if (!waitEstablished(timeoutMs)) {
            if (error) *error = "TLS handshake did not complete";
            return false;
        }
        established = true;
        captureFingerprint();
        emitEvent(SecnetEvent::Type::State, "Connected", peerFingerprint);
        setState("Connected");
        return true;
    }

    void runListen(const Command &c, std::string *error) {
        secnet_endpoint_t ep;
        std::memset(&ep, 0, sizeof ep);
        std::snprintf(ep.host, sizeof ep.host, "%s", c.host.empty() ? "0.0.0.0" : c.host.c_str());
        ep.port = c.port;
        secnet_status_t st = secnet_listen(ctx, &ep, 8, &listener);
        if (st != SECNET_OK) {
            if (error) *error = std::string("listen: ") + secnet_status_string(st);
            return;
        }
        setState("Listening");
        emitEvent(SecnetEvent::Type::State, "Listening");
        // Poll accept in short slices so stop()/disconnect() are not blocked for
        // the full accept timeout when no peer connects.
        const auto acceptDeadline = std::chrono::steady_clock::now() +
                                    std::chrono::milliseconds(c.timeoutMs);
        st = SECNET_ERR_TIMEOUT;
        while (!stopRequested.load()) {
            st = secnet_listener_accept(listener, 50, &conn);
            if (st == SECNET_OK) break;
            if (st != SECNET_ERR_TIMEOUT) break;
            if (std::chrono::steady_clock::now() >= acceptDeadline) break;
        }
        if (st != SECNET_OK) {
            if (stopRequested.load()) return;
            if (error) *error = std::string("accept: ") + secnet_status_string(st);
            return;
        }
        secnet_endpoint_t peerEp = ep;
        if (secnet_peer_create(ctx, &peerEp, &peer) != SECNET_OK ||
            secnet_peer_set_connection(peer, conn) != SECNET_OK) {
            if (error) *error = "failed to create server peer";
            return;
        }
        doHandshake(true, c.tlsParams, c.timeoutMs, error);
    }

    void runConnect(const Command &c, std::string *error) {
        secnet_endpoint_t ep;
        std::memset(&ep, 0, sizeof ep);
        std::snprintf(ep.host, sizeof ep.host, "%s", c.host.c_str());
        ep.port = c.port;
        secnet_status_t st = secnet_connect(ctx, &ep, c.timeoutMs, &conn);
        if (st != SECNET_OK) {
            if (error) *error = std::string("connect: ") + secnet_status_string(st);
            return;
        }
        if (secnet_peer_create(ctx, &ep, &peer) != SECNET_OK ||
            secnet_peer_set_connection(peer, conn) != SECNET_OK) {
            if (error) *error = "failed to create client peer";
            return;
        }
        doHandshake(false, c.tlsParams, c.timeoutMs, error);
    }

    void runSendMessage(const Command &c, std::string *error) {
        if (!established || !conn) {
            if (error) *error = "not connected";
            return;
        }
        secnet_status_t st = secnet_connection_send_message(
            conn, c.text.data(), c.text.size(), c.timeoutMs);
        if (st != SECNET_OK) {
            emitEvent(SecnetEvent::Type::Error,
                      std::string("send: ") + secnet_status_string(st), c.correlationId, 1);
            return;
        }
        emitEvent(SecnetEvent::Type::State, "MessageSent", c.correlationId);
    }

    void runReceiveMessage(const Command &c, std::string *error) {
        if (!established || !conn) {
            if (error) *error = "not connected";
            return;
        }
        std::vector<uint8_t> buf(1024 * 1024);
        size_t payloadLen = 0;
        secnet_status_t st = secnet_connection_recv_message(
            conn, buf.data(), buf.size(), c.timeoutMs, &payloadLen);
        if (st != SECNET_OK) {
            if (error) *error = std::string("recv: ") + secnet_status_string(st);
            return;
        }
        emitEvent(SecnetEvent::Type::Message,
                  std::string(reinterpret_cast<const char *>(buf.data()), payloadLen));
    }

    void runSendFile(const Command &c, std::string *error) {
        if (!established || !session) {
            if (error) *error = "not connected";
            return;
        }
        secnet_file_config_t fc;
        secnet_file_config_init(&fc);
        fc.role = SECNET_FILE_SENDER;
        fc.path = c.text.c_str();
        fc.timeout_ms = c.timeoutMs;
        secnet_file_transfer_t *ft = nullptr;
        secnet_status_t st = secnet_file_create(ctx, session, &fc, &ft);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file create: ") + secnet_status_string(st);
            return;
        }
        st = secnet_file_run(ft);
        secnet_file_info_t info;
        std::memset(&info, 0, sizeof info);
        secnet_file_get_info(ft, &info);
        secnet_file_destroy(ft);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file send: ") + secnet_status_string(st);
            return;
        }
        emitEvent(SecnetEvent::Type::FileReceived, std::string("sent:") + info.name,
                  info.sha256);
    }

    void runRecvFile(const Command &c, std::string *error) {
        if (!established || !session) {
            if (error) *error = "not connected";
            return;
        }
        secnet_file_config_t fc;
        secnet_file_config_init(&fc);
        fc.role = SECNET_FILE_RECEIVER;
        fc.path = c.text.c_str();
        fc.timeout_ms = c.timeoutMs;
        secnet_file_transfer_t *ft = nullptr;
        secnet_status_t st = secnet_file_create(ctx, session, &fc, &ft);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file create: ") + secnet_status_string(st);
            return;
        }
        st = secnet_file_run(ft);
        secnet_file_info_t info;
        std::memset(&info, 0, sizeof info);
        secnet_file_get_info(ft, &info);
        secnet_file_destroy(ft);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file recv: ") + secnet_status_string(st);
            return;
        }
        emitEvent(SecnetEvent::Type::FileReceived, info.name, info.sha256);
    }

    static const char *asyncStateName(secnet_file_async_state_t s) {
        switch (s) {
        case SECNET_FILE_ASYNC_CREATED: return "Created";
        case SECNET_FILE_ASYNC_NEGOTIATING: return "Negotiating";
        case SECNET_FILE_ASYNC_ACTIVE: return "Active";
        case SECNET_FILE_ASYNC_PAUSED: return "Paused";
        case SECNET_FILE_ASYNC_VERIFYING: return "Verifying";
        case SECNET_FILE_ASYNC_COMPLETED: return "Completed";
        case SECNET_FILE_ASYNC_CANCELLED: return "Cancelled";
        case SECNET_FILE_ASYNC_FAILED: return "Failed";
        }
        return "Unknown";
    }

    static void fileProgressCb(void *ud, uint64_t transferred, uint64_t total) {
        Impl *self = static_cast<Impl *>(ud);
        if (!self) return;
        std::lock_guard<std::mutex> lock(self->mutex);
        self->progress.transferred = transferred;
        self->progress.total = total;
    }

    void setProgressState(secnet_file_transfer_t *f, bool active) {
        std::lock_guard<std::mutex> lock(mutex);
        progress.state = asyncStateName(secnet_file_async_state_of(f));
        progress.active = active;
    }

    void runAsyncFile(const Command &c, bool sender, std::string *error) {
        if (!established || !session) {
            if (error) *error = "not connected";
            return;
        }
        secnet_file_config_t fc;
        secnet_file_config_init(&fc);
        fc.role = sender ? SECNET_FILE_SENDER : SECNET_FILE_RECEIVER;
        fc.path = c.text.c_str();
        fc.timeout_ms = c.timeoutMs;
        fc.progress_cb = &Impl::fileProgressCb;
        fc.user_data = this;
        secnet_file_transfer_t *f = nullptr;
        secnet_status_t st = secnet_file_create(ctx, session, &fc, &f);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file create: ") + secnet_status_string(st);
            return;
        }
        ft = f;
        pauseRequested = false;
        resumeRequested = false;
        cancelRequested = false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            progress = SecnetTransferProgress{};
            progress.state = "Created";
            progress.active = true;
        }
        transferActive = true;
        st = secnet_file_start_async(f);
        if (st != SECNET_OK) {
            if (error) *error = std::string("file start async: ") + secnet_status_string(st);
            transferActive = false;
            ft = nullptr;
            secnet_file_destroy(f);
            {
                std::lock_guard<std::mutex> lock(mutex);
                progress.state = "Failed";
                progress.active = false;
            }
            return;
        }
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::milliseconds(c.timeoutMs);
        for (;;) {
            if (stopRequested.load()) {
                (void)secnet_file_cancel(f);
            }
            if (cancelRequested.exchange(false)) {
                (void)secnet_file_cancel(f);
            }
            if (pauseRequested.exchange(false)) {
                (void)secnet_file_pause_async(f);
            }
            if (resumeRequested.exchange(false)) {
                (void)secnet_file_resume_async(f);
            }
            st = secnet_file_poll_async(f, 5);
            const secnet_file_async_state_t as = secnet_file_async_state_of(f);
            setProgressState(f, true);
            if (as == SECNET_FILE_ASYNC_COMPLETED) {
                secnet_file_info_t info;
                std::memset(&info, 0, sizeof info);
                secnet_file_get_info(f, &info);
                std::lock_guard<std::mutex> lock(mutex);
                progress.transferred = info.transferred;
                progress.total = info.total_size;
                progress.state = "Completed";
                progress.active = false;
                const std::string msg = std::string(sender ? "sent:" : "") + info.name;
                const std::string sha = info.sha256;
                secnet_file_destroy(f);
                ft = nullptr;
                transferActive = false;
                events.push_back(SecnetEvent{SecnetEvent::Type::FileReceived, msg, sha, 0});
                return;
            }
            if (as == SECNET_FILE_ASYNC_CANCELLED ||
                as == SECNET_FILE_ASYNC_FAILED) {
                const bool cancelled = as == SECNET_FILE_ASYNC_CANCELLED;
                secnet_file_destroy(f);
                ft = nullptr;
                transferActive = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    progress.state = cancelled ? "Cancelled" : "Failed";
                    progress.active = false;
                }
                if (!cancelled) {
                    if (error) *error = std::string("file async: ") +
                        (st != SECNET_OK ? secnet_status_string(st) : "transfer failed");
                }
                return;
            }
            if (std::chrono::steady_clock::now() >= deadline) {
                (void)secnet_file_cancel(f);
                secnet_file_destroy(f);
                ft = nullptr;
                transferActive = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    progress.state = "Failed";
                    progress.active = false;
                }
                if (error) *error = "file async: timeout";
                return;
            }
            if (!established) {
                (void)secnet_file_cancel(f);
                secnet_file_destroy(f);
                ft = nullptr;
                transferActive = false;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    progress.state = "Failed";
                    progress.active = false;
                }
                if (error) *error = "file async: connection lost";
                return;
            }
        }
    }

    void processCommands() {
        for (;;) {
            Command c;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (commands.empty()) return;
                c = std::move(commands.front());
                commands.pop_front();
            }
            if (c.kind == Cmd::Shutdown) {
                closeHandles();
                return;
            }
            std::string err;
            switch (c.kind) {
            case Cmd::Listen: runListen(c, &err); break;
            case Cmd::Connect: runConnect(c, &err); break;
            case Cmd::SendMessage: runSendMessage(c, &err); break;
            case Cmd::ReceiveMessage: runReceiveMessage(c, &err); break;
            case Cmd::SendFile: runSendFile(c, &err); break;
            case Cmd::RecvFile: runRecvFile(c, &err); break;
            case Cmd::SendFileAsync: runAsyncFile(c, true, &err); break;
            case Cmd::RecvFileAsync: runAsyncFile(c, false, &err); break;
            case Cmd::StartDiscovery: runStartDiscovery(c, &err); break;
            case Cmd::StopDiscovery: runStopDiscovery(); break;
            case Cmd::StartRelay: runStartRelay(c, &err); break;
            case Cmd::StopRelay: runStopRelay(); break;
            case Cmd::ConnectRelay: runConnectRelay(c, &err); break;
            case Cmd::Disconnect:
                closeHandles();
                setState("Disconnected");
                emitEvent(SecnetEvent::Type::State, "Disconnected");
                break;
            case Cmd::Shutdown:
                break;
            }
            if (!err.empty()) {
                emitEvent(SecnetEvent::Type::Error, err);
                setState("Error");
            }
        }
    }

    void workerMain() {
        while (!stopRequested.load()) {
            processCommands();
            if (stopRequested.load()) break;
            if (discovery) {
                (void)secnet_discovery_poll(discovery, 0);
            }
            if (relay) {
                (void)secnet_relay_poll(relay, 0);
            }
            std::unique_lock<std::mutex> lock(mutex);
            cv.wait_for(lock, std::chrono::milliseconds(10),
                        [this] { return stopRequested.load() || !commands.empty(); });
        }
        stopDiscoveryLocked();
        stopRelayLocked();
        closeHandles();
        if (ctx) {
            secnet_stop(ctx);
            secnet_destroy(ctx);
            ctx = nullptr;
        }
        setState("Stopped");
        runningFlag = false;
    }
#endif
};

SecnetTransport::SecnetTransport() : impl_(std::make_unique<Impl>()) {}

SecnetTransport::~SecnetTransport() { stop(); }

bool SecnetTransport::available() {
#if defined(SECURITOR_HAVE_SECNET)
    return true;
#else
    return false;
#endif
}

std::string SecnetTransport::unavailableReason() {
#if defined(SECURITOR_HAVE_SECNET)
    return {};
#else
    return "libsecnet not configured at build time (set SECNET_ROOT)";
#endif
}

bool SecnetTransport::start(std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (impl_->worker.joinable()) return true;
    secnet_config_t cfg;
    secnet_config_init(&cfg);
    secnet_context_t *ctx = nullptr;
    secnet_status_t st = secnet_create(&cfg, &ctx);
    if (st != SECNET_OK) {
        if (error) *error = secnet_status_string(st);
        return false;
    }
    st = secnet_start(ctx);
    if (st != SECNET_OK) {
        secnet_destroy(ctx);
        if (error) *error = secnet_status_string(st);
        return false;
    }
    impl_->ctx = ctx;
    impl_->stopRequested = false;
    impl_->runningFlag = true;
    impl_->stateText = "Started";
    impl_->worker = std::thread([this] { impl_->workerMain(); });
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

void SecnetTransport::stop() {
#if defined(SECURITOR_HAVE_SECNET)
    if (!impl_->worker.joinable()) return;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->stopRequested = true;
        Impl::Command c;
        c.kind = Impl::Cmd::Shutdown;
        impl_->commands.push_back(std::move(c));
    }
    impl_->cv.notify_all();
    impl_->worker.join();
#endif
}

bool SecnetTransport::running() const {
#if defined(SECURITOR_HAVE_SECNET)
    return impl_->runningFlag.load();
#else
    return false;
#endif
}

bool SecnetTransport::listen(uint16_t port, const SecnetTlsParams &tls, std::string *error,
                              const std::string &bindHost) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)port; (void)tls; (void)bindHost;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::Listen;
    c.port = port;
    c.host = bindHost;
    c.tlsParams = tls;
    c.timeoutMs = 10000;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::connect(const std::string &host, uint16_t port,
                              const SecnetTlsParams &tls, uint32_t timeoutMs,
                              std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)host; (void)port; (void)tls; (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::Connect;
    c.host = host;
    c.port = port;
    c.tlsParams = tls;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::sendMessage(const std::string &text, std::string *error,
                                  const std::string &correlationId) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)text; (void)correlationId;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::SendMessage;
    c.text = text;
    c.correlationId = correlationId;
    c.timeoutMs = 5000;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::receiveMessage(uint32_t timeoutMs, std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::ReceiveMessage;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::sendFile(const std::string &path, uint32_t timeoutMs, std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)path; (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::SendFile;
    c.text = path;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::receiveFile(const std::string &destDir, uint32_t timeoutMs,
                                  std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)destDir; (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::RecvFile;
    c.text = destDir;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::sendFileAsync(const std::string &path, uint32_t timeoutMs, std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)path; (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::SendFileAsync;
    c.text = path;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::receiveFileAsync(const std::string &destDir, uint32_t timeoutMs,
                                       std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)destDir; (void)timeoutMs;
#endif
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::RecvFileAsync;
    c.text = destDir;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool SecnetTransport::pauseTransfer(std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (!impl_->transferActive.load()) {
        if (error) *error = "no active transfer";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->progress.state != "Active" && impl_->progress.state != "Negotiating" && impl_->progress.state != "Created") {
            if (error) *error = "transfer cannot be paused in state " + impl_->progress.state;
            return false;
        }
    }
    impl_->pauseRequested = true;
    return true;
#else
    (void)error;
    return false;
#endif
}

bool SecnetTransport::resumeTransfer(std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (!impl_->transferActive.load()) {
        if (error) *error = "no active transfer";
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->progress.state != "Paused") {
            if (error) *error = "transfer is not paused (state " + impl_->progress.state + ")";
            return false;
        }
    }
    impl_->resumeRequested = true;
    return true;
#else
    (void)error;
    return false;
#endif
}

bool SecnetTransport::cancelTransfer(std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (!impl_->transferActive.load()) {
        if (error) *error = "no active transfer";
        return false;
    }
    impl_->cancelRequested = true;
    return true;
#else
    (void)error;
    return false;
#endif
}

SecnetTransferProgress SecnetTransport::transferProgress() const {
#if defined(SECURITOR_HAVE_SECNET)
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->progress;
#else
    return {};
#endif
}

bool SecnetTransport::transferActive() const {
#if defined(SECURITOR_HAVE_SECNET)
    return impl_->transferActive.load();
#else
    return false;
#endif
}

bool SecnetTransport::startDiscovery(uint16_t discoveryPort, uint16_t servicePort,
                                     const std::string &peerId, bool enableBroadcast,
                                     std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::StartDiscovery;
    c.discoveryPort = discoveryPort;
    c.servicePort = servicePort;
    c.text = peerId;
    c.enableBroadcast = enableBroadcast;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    (void)discoveryPort; (void)servicePort; (void)peerId; (void)enableBroadcast;
    if (error) *error = unavailableReason();
    return false;
#endif
}

void SecnetTransport::stopDiscovery() {
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) return;
    Impl::Command c;
    c.kind = Impl::Cmd::StopDiscovery;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
#endif
}

std::vector<SecnetDiscoveredPeer> SecnetTransport::discoveredPeers() const {
    std::vector<SecnetDiscoveredPeer> out;
#if defined(SECURITOR_HAVE_SECNET)
    std::lock_guard<std::mutex> lock(impl_->mutex);
    out = impl_->discoveredPeers;
#endif
    return out;
}

bool SecnetTransport::startRelay(uint16_t port, const std::string &authSecret,
                                 std::string *error) {
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::StartRelay;
    c.port = port;
    c.authSecret = authSecret;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#else
    (void)port; (void)authSecret;
    if (error) *error = unavailableReason();
    return false;
#endif
}

void SecnetTransport::stopRelay() {
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) return;
    Impl::Command c;
    c.kind = Impl::Cmd::StopRelay;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
#endif
}

bool SecnetTransport::connectRelay(const std::string &relayHost, uint16_t relayPort,
                                   const std::string &room, const SecnetTlsParams &tls,
                                   bool tlsIsServer, const std::string &authSecret,
                                   uint32_t timeoutMs, std::string *error) {
#if !defined(SECURITOR_HAVE_SECNET)
    (void)relayHost; (void)relayPort; (void)room; (void)tls; (void)tlsIsServer;
    (void)authSecret; (void)timeoutMs;
    if (error) *error = unavailableReason();
    return false;
#else
    if (!running()) { if (error) *error = "transport not started"; return false; }
    Impl::Command c;
    c.kind = Impl::Cmd::ConnectRelay;
    c.host = relayHost;
    c.port = relayPort;
    c.text = room;
    c.tlsParams = tls;
    c.tlsIsServer = tlsIsServer;
    c.authSecret = authSecret;
    c.timeoutMs = timeoutMs;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
    return true;
#endif
}

void SecnetTransport::disconnect() {
#if defined(SECURITOR_HAVE_SECNET)
    if (!running()) return;
    impl_->cancelRequested = true;
    Impl::Command c;
    c.kind = Impl::Cmd::Disconnect;
    { std::lock_guard<std::mutex> lock(impl_->mutex); impl_->commands.push_back(std::move(c)); }
    impl_->cv.notify_all();
#endif
}

std::vector<SecnetEvent> SecnetTransport::pollEvents() {
    std::vector<SecnetEvent> out;
#if defined(SECURITOR_HAVE_SECNET)
    std::lock_guard<std::mutex> lock(impl_->mutex);
    out.swap(impl_->events);
#endif
    return out;
}

std::string SecnetTransport::state() const {
#if defined(SECURITOR_HAVE_SECNET)
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->stateText;
#else
    return "Unavailable";
#endif
}

std::string SecnetTransport::fingerprint() const {
#if defined(SECURITOR_HAVE_SECNET)
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->peerFingerprint;
#else
    return {};
#endif
}

} // namespace securitor::infrastructure
