#include "app_controller.hpp"

using namespace securitor;
using securitor::infrastructure::SecnetEvent;
using securitor::infrastructure::SecnetTlsParams;

#include "securitor/core/document_search.hpp"
#include "securitor/core/markdown_renderer.hpp"
#include "securitor/core/rtf_converter.hpp"
#include "securitor/core/text_codec.hpp"
#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/core/settings_store_sqlite.hpp"
#include "securitor/core/recent_files_store_sqlite.hpp"
#include "securitor/infrastructure/file_store.hpp"
#include "securitor/core/sms_payload.hpp"
#include "securitor/infrastructure/file_encryption.hpp"
#include "securitor/infrastructure/secnet_adapter.hpp"
#include "securitor/infrastructure/qr_code.hpp"
#include "securitor/infrastructure/secnet_transport.hpp"

#include <QDir>
#include <thread>
#include <atomic>
#include <algorithm>
#include <filesystem>
#include <QFileInfo>
#include <QStandardPaths>
#include <QClipboard>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QUuid>

struct AppController::FileOpState {
    std::atomic<bool> cancel{false};
    std::atomic<bool> done{false};
    std::atomic<uint64_t> transferred{0};
    std::atomic<uint64_t> total{0};
    std::atomic<int> progressPercent{0};
    std::atomic<bool> reported{false};
    QString label;
    QString error;
    bool success = false;
    uint64_t outputBytes = 0;
};

namespace {

void wipeSecret(std::string &s) {
    volatile char *p = s.data();
    for (size_t i = 0; i < s.size(); ++i) p[i] = 0;
    s.clear();
}

QString configDir() {
    const QString dir = qEnvironmentVariable("SECURITOR_CONFIG_DIR");
    const QString base = dir.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        : dir;
    return base;
}

QString recentStorePath() {
    return QDir(configDir()).filePath("recent.tsv");
}

QString settingsStorePath() {
    return QDir(configDir()).filePath("settings.conf");
}

bool migrateRecentFilesIfNeeded(const QString &tsvPath, const std::string &dbPath, std::string *error) {
    QFile tsvFile(tsvPath);
    if (!tsvFile.exists()) {
        return true; // Nothing to migrate
    }
    if (!tsvFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "failed to open recent.tsv for migration";
        return false;
    }

    core::RecentFiles recent(50);
    QTextStream in(&tsvFile);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        QStringList parts = line.split('\t');
        if (parts.size() != 3) continue;
        bool pinned = parts[0] == "1";
        QString type = parts[1];
        QString path = parts[2];
        if (!path.isEmpty()) {
            recent.add(path.toStdString(), type.toStdString());
            recent.setPinned(path.toStdString(), pinned);
        }
    }
    tsvFile.close();

    core::RecentFilesStoreSqlite store(dbPath);
    std::string err;
    if (!store.initialize(&err) || !store.save(recent, &err)) {
        if (error) *error = "failed to save migrated recent files: " + err;
        return false;
    }

    // Rename old file to .bak after successful migration
    if (!tsvFile.rename(tsvPath + ".bak")) {
        if (error) *error = "failed to rename recent.tsv after migration";
        return false;
    }
    return true;
}

bool migrateSettingsIfNeeded(const QString &confPath, const std::string &dbPath, std::string *error) {
    QFile confFile(confPath);
    if (!confFile.exists()) {
        return true; // Nothing to migrate
    }
    if (!confFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error) *error = "failed to open settings.conf for migration";
        return false;
    }

    core::Settings settings;
    QTextStream in(&confFile);
    QString content = in.readAll();
    confFile.close();

    std::string err;
    if (!core::Settings::deserialize(content.toStdString(), &settings, &err)) {
        if (error) *error = "failed to parse settings.conf: " + err;
        return false;
    }

    core::SettingsStoreSqlite store(dbPath);
    if (!store.initialize(&err) || !store.save(settings, &err)) {
        if (error) *error = "failed to save migrated settings: " + err;
        return false;
    }

    // Rename old file to .bak after successful migration
    if (!confFile.rename(confPath + ".bak")) {
        if (error) *error = "failed to rename settings.conf after migration";
        return false;
    }
    return true;
}

} // namespace

AppController::~AppController() {
    if (fileOpState_) fileOpState_->cancel.store(true);
}

AppController::AppController(QObject *parent)
    : QObject(parent),
      vault_((core::SettingsStore::defaultPath() + ".db")) {
    core::Settings loaded;
    // The vault is opened explicitly by the user (unlockVault) with a password.
    // Defaults apply while locked; no plaintext is read or written to disk.
    settings_ = loaded;
    if (const auto *root = workspace_.root()) {
        workspaceFolderId_ = root->id;
    }
    clipboardTimer_ = new QTimer(this);
    clipboardTimer_->setSingleShot(true);
    connect(clipboardTimer_, &QTimer::timeout, this, [this] { clearClipboardNow(); });
    // Track external clipboard changes: if anything replaces the content after
    // we copied it (even with identical text), ownership is released and the
    // timer is cancelled. Otherwise the auto-clear timer would erase it.
    if (auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        if (auto *cb = guiApp->clipboard()) {
            clipboard_ = cb;
            connect(cb, &QClipboard::changed, this, [this](QClipboard::Mode mode) {
                if (mode != QClipboard::Clipboard || settingClipboard_) return;
                if (clipboardGuard_.owned() || (clipboardTimer_ && clipboardTimer_->isActive())) {
                    clipboardGuard_.forget();
                    if (clipboardTimer_) clipboardTimer_->stop();
                }
            });
        }
    }

    fileOpPollTimer_ = new QTimer(this);
    fileOpPollTimer_->setInterval(100);
    connect(fileOpPollTimer_, &QTimer::timeout, this, [this] {
        if (!fileOpState_) return;
        if (!fileOpState_->done.load(std::memory_order_acquire)) {
            emit fileOpChanged();
            return;
        }
        if (!fileOpState_->reported.exchange(true)) {
            const auto &st = *fileOpState_;
            if (st.success) {
                setStatus(tr("File operation complete: %1 bytes").arg(st.outputBytes));
            } else {
                setStatus(tr("File operation failed: %1").arg(st.error));
            }
        }
        fileOpPollTimer_->stop();
        emit fileOpChanged();
    });

    recoveryTimer_ = new QTimer(this);
    recoveryTimer_->setSingleShot(true);
    recoveryTimer_->setInterval(3000);
    connect(recoveryTimer_, &QTimer::timeout, this, [this] { saveRecoveryDraftNow(); });

    autoLockTimer_ = new QTimer(this);
    autoLockTimer_->setSingleShot(true);
    connect(autoLockTimer_, &QTimer::timeout, this, [this] {
        if (vault_.isOpen()) {
            lockVault();
            setStatus(tr("Vault locked due to inactivity"));
        }
    });

    peerTimer_ = new QTimer(this);
    peerTimer_->setInterval(100);
    connect(peerTimer_, &QTimer::timeout, this, [this] {
        for (const auto &ev : transport_.pollEvents()) {
            if (ev.type == SecnetEvent::Type::Message) {
                handleInboundPeerMessage(QString::fromStdString(ev.message));
            } else if (ev.type == SecnetEvent::Type::FileReceived) {
                QVariantMap m;
                m["type"] = "file";
                m["text"] = QString::fromStdString(ev.message);
                peerMessages_.append(m);
                while (peerMessages_.size() > 200) peerMessages_.removeFirst();
                emit peerChanged();
            } else if (ev.type == SecnetEvent::Type::Error) {
                peerError_ = QString::fromStdString(ev.message);
                if (!ev.detail.empty()) {
                    const auto it = pendingSends_.find(ev.detail);
                    if (it != pendingSends_.end()) {
                        comm_.setMessageState(it->second, core::MessageState::Failed, nullptr);
                        pendingSends_.erase(it);
                        persistCommQuiet();
                        emit commChanged();
                    }
                }
                emit peerChanged();
            } else if (ev.type == SecnetEvent::Type::State && ev.message == "MessageSent") {
                if (!ev.detail.empty()) {
                    const auto it = pendingSends_.find(ev.detail);
                    if (it != pendingSends_.end()) {
                        // Socket write accepted; still not "Delivered" (needs ACK).
                        comm_.setMessageState(it->second, core::MessageState::Sent, nullptr);
                        pendingSends_.erase(it);
                        persistCommQuiet();
                        emit commChanged();
                    }
                }
            }
        }
        {
            const auto tp = transport_.transferProgress();
            if (tp.state != lastTransferState_ || tp.active != lastTransferActive_ ||
                tp.transferred != lastTransferTransferred_) {
                lastTransferState_ = tp.state;
                lastTransferActive_ = tp.active;
                lastTransferTransferred_ = tp.transferred;
                emit peerChanged();
            }
        }
        const QString st = QString::fromStdString(transport_.state());
        const QString fp = QString::fromStdString(transport_.fingerprint());
        if (st == "Discovering" && discoveryStatus_ != "Discovering") {
            discoveryStatus_ = "Discovering";
            emit peerChanged();
        }
        if (st != peerState_ || fp != peerFingerprint_) {
            if (fp != peerFingerprint_) peerTrust_ = fp.isEmpty() ? QString() : QStringLiteral("unverified");
            peerState_ = st;
            peerFingerprint_ = fp;
            emit peerChanged();
        }
        // Reflect time-based pairing expiry in the UI without user action.
        const QString pst = pairingState();
        if (pst != lastPairingState_) {
            lastPairingState_ = pst;
            emit peerChanged();
        }
    });
}

void AppController::handleInboundPeerMessage(const QString &text) {
    const QString frame = text;
    const QString msgPrefix = QStringLiteral("SECURITOR-MSG|v1|");
        if (frame.startsWith(msgPrefix)) {
            const int sep = frame.indexOf(QLatin1Char('|'), msgPrefix.size());
            if (sep > msgPrefix.size()) {
                const QString peerId = frame.mid(msgPrefix.size(), sep - msgPrefix.size());
                const QString body = frame.mid(sep + 1);
                constexpr int kMaxMessageBytes = 64 * 1024;
                constexpr int kMaxIdLen = 64;
                bool idOk = !peerId.isEmpty() && peerId.size() <= kMaxIdLen;
                for (QChar ch : peerId) {
                    const ushort u = ch.unicode();
                    if (u < 0x21 || u > 0x7e) { idOk = false; break; }
                }
                if (idOk && !peerId.contains(QLatin1Char('|')) && !body.isEmpty() &&
                    body.toUtf8().size() <= kMaxMessageBytes) {
                    const std::string localId = "peer:" + peerId.toStdString();
                    if (!commActiveConversation_.empty() && !comm_.message(localId)) {
                        std::string cerr;
                        const auto mid = comm_.appendMessageWithId(
                            localId, commActiveConversation_, "peer", body.toStdString(),
                            false, 0, &cerr);
                        if (!mid.empty()) {
                            persistCommQuiet();
                            emit commChanged();
                        }
                    }
                    // Always acknowledge (idempotent ACK), so a retried message
                    // resolves on the sender without duplicating it here.
                    if (peerState_ == QStringLiteral("Connected")) {
                        std::string terr;
                        transport_.sendMessage("SECURITOR-ACK|v1|" + peerId.toStdString(), &terr);
                    }
                }
                emit peerChanged();
                return;
            }
        }
        if (frame.startsWith(QStringLiteral("SECURITOR-ACK|v1|"))) {
            const QString ackId = frame.mid(QStringLiteral("SECURITOR-ACK|v1|").size());
            bool ackOk = !ackId.isEmpty() && ackId.size() <= 64;
            for (QChar ch : ackId) {
                const ushort u = ch.unicode();
                if (u < 0x21 || u > 0x7e) { ackOk = false; break; }
            }
            if (ackOk) {
                if (comm_.message(ackId.toStdString())) {
                    const auto *msg = comm_.message(ackId.toStdString());
                    if (msg && msg->outgoing &&
                        (msg->state == core::MessageState::Sent ||
                         msg->state == core::MessageState::Sending)) {
                        comm_.setMessageState(ackId.toStdString(),
                                              core::MessageState::Delivered, nullptr);
                        persistCommQuiet();
                        emit commChanged();
                    }
                }
            }
            emit peerChanged();
            return;
        }
    if (text.startsWith(QStringLiteral("SECURITOR-PAIR-"))) {
        const int64_t now = QDateTime::currentSecsSinceEpoch();
        if (frame.startsWith(QStringLiteral("SECURITOR-PAIR-HELLO|v1|"))) {
            const std::string token = frame.mid(QStringLiteral("SECURITOR-PAIR-HELLO|v1|").size()).trimmed().toStdString();
            std::string err;
            if (pairing_.stateAt(now) == PairingManager::State::OfferActive &&
                pairing_.acceptToken(token, now, &err)) {
                pairing_.markPaired(now);
                pairingError_.clear();
                const QString fp = peerFingerprint_;
                PairedDevice d;
                d.id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
                d.name = fp.left(12).toStdString();
                d.endpoint = (QString::fromStdString(pairing_.host()) + ":" +
                              QString::number(pairing_.port())).toStdString();
                d.fingerprint = fp.toStdString();
                d.pairedAt = now;
                // Replace any prior record for the same fingerprint.
                pairedDevices_.erase(std::remove_if(pairedDevices_.begin(), pairedDevices_.end(),
                    [&](const PairedDevice &p) { return !fp.isEmpty() && p.fingerprint == d.fingerprint; }),
                    pairedDevices_.end());
                const std::vector<PairedDevice> prevDevices = pairedDevices_;
                std::string prevImage;
                const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
                pairedDevices_.push_back(d);
                if (savePairingWithRollback(prevDevices, prevImage, haveImage)) {
                    std::string terr;
                    if (peerState_ == QStringLiteral("Connected")) transport_.sendMessage("SECURITOR-PAIR-ACK|v1", &terr);
                    setStatus(tr("Device paired"));
                } else {
                    std::string terr;
                    if (peerState_ == QStringLiteral("Connected"))
                        transport_.sendMessage("SECURITOR-PAIR-REJECT|v1|persist failed", &terr);
                }
                emit peerChanged();
            } else {
                if (pairingError_.isEmpty()) pairingError_ = QString::fromStdString(err);
                std::string terr;
                if (peerState_ == QStringLiteral("Connected"))
                    transport_.sendMessage("SECURITOR-PAIR-REJECT|v1|" +
                                               (err.empty() ? std::string("rejected") : err), &terr);
                emit peerChanged();
            }
            return;
        }
        if (frame == QStringLiteral("SECURITOR-PAIR-ACK|v1")) {
            if (pairing_.state() == PairingManager::State::AwaitingPeer ||
                pairing_.state() == PairingManager::State::Imported) {
                pairing_.markPaired(now);
                if (pairing_.state() == PairingManager::State::Paired) {
                    pairingError_.clear();
                    const QString fp = peerFingerprint_;
                    PairedDevice d;
                    d.id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
                    d.name = fp.left(12).toStdString();
                    d.endpoint = (QString::fromStdString(pairing_.host()) + ":" +
                                  QString::number(pairing_.port())).toStdString();
                    d.fingerprint = fp.toStdString();
                    d.pairedAt = now;
                    pairedDevices_.erase(std::remove_if(pairedDevices_.begin(), pairedDevices_.end(),
                        [&](const PairedDevice &p) { return !fp.isEmpty() && p.fingerprint == d.fingerprint; }),
                        pairedDevices_.end());
                    const std::vector<PairedDevice> prevDevices = pairedDevices_;
                    std::string prevImage;
                    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
                    pairedDevices_.push_back(d);
                    if (savePairingWithRollback(prevDevices, prevImage, haveImage))
                        setStatus(tr("Device paired"));
                } else {
                    pairingError_ = tr("Pairing expired before confirmation");
                }
                emit peerChanged();
            }
            return;
        }
        if (frame.startsWith(QStringLiteral("SECURITOR-PAIR-REJECT|v1|"))) {
            pairing_.reject(now);
            pairingError_ = tr("Peer rejected pairing: %1")
                                .arg(frame.mid(QStringLiteral("SECURITOR-PAIR-REJECT|v1|").size()));
            emit peerChanged();
            return;
        }
        return; // unknown protocol frame: ignore, never surface as chat text
    }
    QVariantMap m;
    m["type"] = "in";
    m["text"] = text;
    peerMessages_.append(m);
    while (peerMessages_.size() > 200) peerMessages_.removeFirst();
    // Wire the received frame into the active conversation so it is persisted
    // (encrypted) and visible in the conversation model.
    if (!commActiveConversation_.empty() && !text.isEmpty()) {
        std::string cerr;
        const auto mid = comm_.appendMessage(commActiveConversation_, "peer",
                                             text.toStdString(), false, 0, &cerr);
        if (!mid.empty()) {
            std::string saveErr;
            if (!saveCommMetadata(&saveErr))
                qWarning() << "Message persist failed:"
                           << QString::fromStdString(saveErr);
            emit commChanged();
        }
    }
    emit peerChanged();
}

bool AppController::peerAvailable() const {
    return SecnetTransport::available();
}

bool AppController::peerStartListen(int port, const QString &certFile, const QString &keyFile) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    SecnetTlsParams p;
    p.certFile = certFile.toStdString();
    p.keyFile = keyFile.toStdString();
    if (!transport_.listen(static_cast<uint16_t>(port), p, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

bool AppController::peerStartListenMtls(int port, const QString &certFile,
                                        const QString &keyFile, const QString &caFile) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    if (caFile.isEmpty()) {
        peerError_ = tr("mTLS listener requires a CA file to verify client certificates");
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    SecnetTlsParams p;
    p.certFile = certFile.toStdString();
    p.keyFile = keyFile.toStdString();
    p.caFile = caFile.toStdString();
    p.requireClientCert = true;
    if (!transport_.listen(static_cast<uint16_t>(port), p, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

bool AppController::peerConnectMtls(const QString &host, int port, const QString &caFile,
                                    const QString &serverName, const QString &clientCertFile,
                                    const QString &clientKeyFile) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    if (clientCertFile.isEmpty() || clientKeyFile.isEmpty()) {
        peerError_ = tr("mTLS client requires a client certificate and key");
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    SecnetTlsParams p;
    p.caFile = caFile.toStdString();
    p.serverName = serverName.toStdString();
    p.certFile = clientCertFile.toStdString();
    p.keyFile = clientKeyFile.toStdString();
    lastConnectHost_ = host;
    lastConnectPort_ = static_cast<uint16_t>(port);
    lastConnectTls_ = p;
    hadLastConnect_ = true;
    if (!transport_.connect(host.toStdString(), static_cast<uint16_t>(port), p, 5000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

bool AppController::peerConnect(const QString &host, int port, const QString &caFile,
                                const QString &serverName) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    SecnetTlsParams p;
    p.caFile = caFile.toStdString();
    p.serverName = serverName.toStdString();
    lastConnectHost_ = host;
    lastConnectPort_ = static_cast<uint16_t>(port);
    lastConnectTls_ = p;
    hadLastConnect_ = true;
    if (!transport_.connect(host.toStdString(), static_cast<uint16_t>(port), p, 5000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

bool AppController::peerConnectPinned(const QString &host, int port, const QString &caFile,
                                      const QString &serverName, const QString &pinnedFingerprint) {
    QString pin = pinnedFingerprint.trimmed().toLower();
    pin.remove(':');
    pin.remove(' ');
    if (pin.size() != 64) {
        peerError_ = tr("Pinned fingerprint must be 64 hex characters");
        emit peerChanged();
        return false;
    }
    for (QChar ch : pin) {
        if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) {
            peerError_ = tr("Pinned fingerprint contains invalid characters");
            emit peerChanged();
            return false;
        }
    }
    // Connect with certificate pinning enforced by libsecnet TLS.
    SecnetTlsParams p;
    p.caFile = caFile.toStdString();
    p.serverName = serverName.toStdString();
    p.pinnedFingerprint = pin.toStdString();
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    lastConnectHost_ = host;
    lastConnectPort_ = static_cast<uint16_t>(port);
    lastConnectTls_ = p;
    hadLastConnect_ = true;
    if (!transport_.connect(host.toStdString(), static_cast<uint16_t>(port), p, 5000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

QString AppController::pairingCode() const {
    QString fp = peerFingerprint_.trimmed().toLower();
    fp.remove(':');
    fp.remove(' ');
    if (fp.size() != 64) return {};
    QString out;
    for (int i = 0; i < 64; i += 4) {
        if (!out.isEmpty()) out += ' ';
        out += fp.mid(i, 4);
    }
    return out;
}

QString AppController::pairingStartOffer(int port, const QString &hostOverride) {
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    const quint64 hi = QRandomGenerator::system()->generate64();
    const quint64 lo = QRandomGenerator::system()->generate64();
    const QString token = QString("%1%2").arg(hi, 16, 16, QLatin1Char('0'))
                                        .arg(lo, 16, 16, QLatin1Char('0'));
    QString host = hostOverride.trimmed();
    if (host.isEmpty()) host = lastConnectHost_;
    if (host.isEmpty() || host == QStringLiteral("127.0.0.1") || host == QStringLiteral("localhost"))
        host = QStringLiteral("127.0.0.1");
    if (!pairing_.createOffer(host.toStdString(), port, token.toStdString(), now)) {
        pairingError_ = tr("Cannot create pairing offer (invalid host/port)");
        emit peerChanged();
        return {};
    }
    pairingError_.clear();
    if (peerTimer_ && !peerTimer_->isActive()) peerTimer_->start();
    lastPairingState_ = pairingState();
    emit peerChanged();
    return QString::fromStdString(pairing_.payload());
}

void AppController::pairingCancelOffer() {
    pairing_.cancelOffer();
    pairingError_.clear();
    emit peerChanged();
}

bool AppController::pairingSaveQr(const QString &imagePath) {
    if (!infrastructure::QrCode::available()) {
        pairingError_ = QString::fromStdString(infrastructure::QrCode::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!infrastructure::QrCode::encodePng(pairing_.payload(), imagePath.toStdString(), &err)) {
        pairingError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    pairingError_.clear();
    emit peerChanged();
    return true;
}

bool AppController::pairingImportQr(const QString &imagePath) {
    if (!infrastructure::QrCode::available()) {
        pairingError_ = QString::fromStdString(infrastructure::QrCode::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string text, err;
    if (!infrastructure::QrCode::decodeImage(imagePath.toStdString(), &text, &err)) {
        pairingError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    return pairingAcceptPayload(QString::fromStdString(text));
}

bool AppController::pairingAcceptPayload(const QString &payload) {
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    std::string err;
    if (!pairing_.importPayload(payload.trimmed().toStdString(), now, &err)) {
        pairingError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    pairingError_.clear();
    emit peerChanged();
    return true;
}

bool AppController::pairingSendHello() {
    if (pairing_.state() != PairingManager::State::Imported) {
        pairingError_ = tr("No valid imported pairing payload");
        emit peerChanged();
        return false;
    }
    if (peerState_ != QStringLiteral("Connected")) {
        pairingError_ = tr("Not connected to the pairing peer");
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.sendMessage("SECURITOR-PAIR-HELLO|v1|" + pairing_.token(), &err)) {
        pairingError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    pairingError_.clear();
    emit peerChanged();
    return true;
}

QVariantList AppController::pairedDevices() const {
    QVariantList out;
    for (const auto &d : pairedDevices_) {
        QVariantMap m;
        m["id"] = QString::fromStdString(d.id);
        m["name"] = QString::fromStdString(d.name);
        m["endpoint"] = QString::fromStdString(d.endpoint);
        m["fingerprint"] = QString::fromStdString(d.fingerprint);
        m["pairedAt"] = static_cast<qlonglong>(d.pairedAt);
        out.append(m);
    }
    return out;
}

bool AppController::revokePairedDevice(const QString &id) {
    auto matches = [&](const PairedDevice &p) { return p.id == id.toStdString(); };
    auto it = std::find_if(pairedDevices_.begin(), pairedDevices_.end(), matches);
    if (it == pairedDevices_.end()) {
        pairingError_ = tr("Paired device not found");
        emit peerChanged();
        return false;
    }
    const std::string revokedFp = it->fingerprint;
    const std::vector<PairedDevice> prevDevices = pairedDevices_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    pairedDevices_.erase(it, pairedDevices_.end());
    if (!savePairingWithRollback(prevDevices, prevImage, haveImage)) return false;
    // Authorization is withdrawn with trust: if the revoked device is the
    // currently connected peer, drop the session and block sending until the
    // user re-verifies/re-pairs. Stale persisted state cannot keep access.
    auto norm = [](QString s) { s.remove(':'); s.remove(' '); return s.toLower(); };
    if (!revokedFp.empty() && norm(peerFingerprint_) == norm(QString::fromStdString(revokedFp))) {
        transport_.disconnect();
        peerTrust_ = QStringLiteral("revoked");
        peerError_ = tr("Peer device was revoked; verify the fingerprint and re-pair before messaging");
    }
    pairingError_.clear();
    emit peerChanged();
    return true;
}

QString AppController::pairingState() const {
    switch (pairing_.stateAtConst(QDateTime::currentSecsSinceEpoch())) {
    case PairingManager::State::Idle: return QStringLiteral("Idle");
    case PairingManager::State::OfferActive: return QStringLiteral("OfferActive");
    case PairingManager::State::Imported: return QStringLiteral("Imported");
    case PairingManager::State::AwaitingPeer: return QStringLiteral("AwaitingPeer");
    case PairingManager::State::Paired: return QStringLiteral("Paired");
    case PairingManager::State::Expired: return QStringLiteral("Expired");
    case PairingManager::State::Rejected: return QStringLiteral("Rejected");
    case PairingManager::State::Cancelled: return QStringLiteral("Cancelled");
    }
    return QStringLiteral("Unknown");
}

bool AppController::qrAvailable() const {
    return infrastructure::QrCode::available();
}

void AppController::savePairingDevices() {
    if (!pairingStore_) return;
    std::string err;
    if (!pairingStore_->save(pairedDevices_, &err)) {
        qWarning() << "Paired device save failed:" << QString::fromStdString(err);
        return;
    }
    if (!vault_.persist(&err)) {
        qWarning() << "Vault persist failed:" << QString::fromStdString(err);
    }
}

bool AppController::savePairingWithRollback(const std::vector<PairedDevice> &prevDevices,
                                            const std::string &prevImage, bool haveImage) {
    if (!pairingStore_) return true;
    std::string saveErr;
    if (!pairingStore_->save(pairedDevices_, &saveErr)) {
        pairedDevices_ = prevDevices;
        if (haveImage) vault_.restoreImage(prevImage, nullptr);
        pairingError_ = tr("Pairing persist failed: %1").arg(QString::fromStdString(saveErr));
        emit peerChanged();
        return false;
    }
    if (!vault_.persist(&saveErr)) {
        pairedDevices_ = prevDevices;
        if (haveImage) {
            vault_.restoreImage(prevImage, nullptr);
        } else {
            pairingStore_->save(pairedDevices_, nullptr);
        }
        pairingError_ = tr("Pairing persist failed: %1").arg(QString::fromStdString(saveErr));
        emit peerChanged();
        return false;
    }
    return true;
}

bool AppController::peerSend(const QString &text) {
    std::string err;
    if (!transport_.sendMessage(text.toStdString(), &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    QVariantMap m;
    m["type"] = "out";
    m["text"] = text;
    peerMessages_.append(m);
    while (peerMessages_.size() > 200) peerMessages_.removeFirst();
    emit peerChanged();
    return true;
}

bool AppController::peerReceiveMessage() {
    std::string err;
    if (!transport_.receiveMessage(5000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    emit peerChanged();
    return true;
}

bool AppController::peerSendFile(const QString &path) {
    std::string err;
    if (!transport_.sendFile(path.toStdString(), 30000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    return true;
}

bool AppController::peerReceiveFile(const QString &dir) {
    std::string err;
    if (!transport_.receiveFile(dir.toStdString(), 30000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    return true;
}

bool AppController::peerSendFileAsync(const QString &path) {
    std::string err;
    if (!transport_.sendFileAsync(path.toStdString(), 300000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    emit peerChanged();
    return true;
}

bool AppController::peerReceiveFileAsync(const QString &dir) {
    std::string err;
    if (!transport_.receiveFileAsync(dir.toStdString(), 300000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    emit peerChanged();
    return true;
}

bool AppController::peerPauseTransfer() {
    std::string err;
    if (!transport_.pauseTransfer(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    emit peerChanged();
    return true;
}

bool AppController::peerResumeTransfer() {
    std::string err;
    if (!transport_.resumeTransfer(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    emit peerChanged();
    return true;
}

bool AppController::peerCancelTransfer() {
    std::string err;
    if (!transport_.cancelTransfer(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    emit peerChanged();
    return true;
}

bool AppController::peerTransferActive() const {
    return transport_.transferActive();
}

double AppController::peerTransferProgress() const {
    const auto p = transport_.transferProgress();
    if (p.total == 0) return 0.0;
    return static_cast<double>(p.transferred) / static_cast<double>(p.total);
}

QString AppController::peerTransferState() const {
    return QString::fromStdString(transport_.transferProgress().state);
}

bool AppController::verifyPeerFingerprint(const QString &expected) {
    QString normExpected = expected.trimmed().toLower();
    normExpected.remove(':');
    normExpected.remove(' ');
    QString actual = peerFingerprint_.trimmed().toLower();
    actual.remove(':');
    actual.remove(' ');
    if (actual.isEmpty() || normExpected.isEmpty()) {
        peerTrust_ = QStringLiteral("no-fingerprint");
        peerError_ = tr("No peer fingerprint to compare; connect to a peer first");
        emit peerChanged();
        return false;
    }
    const bool match = (normExpected == actual);
    peerTrust_ = match ? QStringLiteral("verified") : QStringLiteral("mismatch");
    if (!match) peerError_ = tr("Fingerprint mismatch: peer identity is NOT verified");
    else peerError_.clear();
    emit peerChanged();
    return match;
}

bool AppController::reconnectToLastPeer() {
    if (!hadLastConnect_) {
        peerError_ = tr("No previous connection to reconnect");
        emit peerChanged();
        return false;
    }
    return peerConnect(lastConnectHost_, lastConnectPort_,
                       QString::fromStdString(lastConnectTls_.caFile),
                       QString::fromStdString(lastConnectTls_.serverName));
}

void AppController::peerDisconnect() {
    transport_.disconnect();
    emit peerChanged();
}

void AppController::peerStop() {
    if (peerTimer_) peerTimer_->stop();
    transport_.stop();
    peerState_ = QString::fromStdString(transport_.state());
    peerFingerprint_.clear();
    discoveryStatus_.clear();
    peerTrust_.clear();
    peerError_.clear();
    lastTransferState_.clear();
    lastTransferActive_ = false;
    lastTransferTransferred_ = 0;
    lastPairingState_.clear();
    emit peerChanged();
}

bool AppController::peerStartDiscovery(int discoveryPort, int servicePort, const QString &peerId) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    if (!transport_.startDiscovery(static_cast<uint16_t>(discoveryPort),
                                   static_cast<uint16_t>(servicePort),
                                   peerId.toStdString(), true, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    discoveryStatus_ = "Discovering";
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

void AppController::peerStopDiscovery() {
    transport_.stopDiscovery();
    discoveryStatus_ = "Stopped";
    emit peerChanged();
}

bool AppController::peerStartRelay(int port, const QString &secret) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    if (!transport_.startRelay(static_cast<uint16_t>(port), secret.toStdString(), &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

void AppController::peerStopRelay() {
    transport_.stopRelay();
    emit peerChanged();
}

bool AppController::peerConnectRelay(const QString &host, int port, const QString &room,
                                     const QString &caFile, const QString &certFile,
                                     const QString &keyFile, bool tlsIsServer,
                                     const QString &secret) {
    if (!SecnetTransport::available()) {
        peerError_ = QString::fromStdString(SecnetTransport::unavailableReason());
        emit peerChanged();
        return false;
    }
    std::string err;
    if (!transport_.running() && !transport_.start(&err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    SecnetTlsParams p;
    if (tlsIsServer) {
        p.certFile = certFile.toStdString();
        p.keyFile = keyFile.toStdString();
    } else {
        p.caFile = caFile.toStdString();
        p.serverName = "localhost";
    }
    if (!transport_.connectRelay(host.toStdString(), static_cast<uint16_t>(port),
                                 room.toStdString(), p, tlsIsServer,
                                 secret.toStdString(), 5000, &err)) {
        peerError_ = QString::fromStdString(err);
        emit peerChanged();
        return false;
    }
    peerError_.clear();
    if (peerTimer_) peerTimer_->start();
    emit peerChanged();
    return true;
}

QVariantList AppController::discoveredPeers() const {
    QVariantList out;
    for (const auto &p : transport_.discoveredPeers()) {
        QVariantMap m;
        m["peerId"] = QString::fromStdString(p.peerId);
        m["host"] = QString::fromStdString(p.host);
        m["port"] = p.port;
        out.append(m);
    }
    return out;
}

bool AppController::saveCommWithRollback(const CommunicationModel &prevComm,
                                         const std::string &prevImage, bool haveImage) {
    if (!commStore_) return true;
    std::string saveErr;
    if (saveCommMetadata(&saveErr)) return true;
    comm_ = prevComm;
    if (haveImage) vault_.restoreImage(prevImage, nullptr);
    peerError_ = tr("Communication persist failed: %1").arg(QString::fromStdString(saveErr));
    emit commChanged();
    return false;
}

QString AppController::commCreateIdentity(const QString &name, const QString &fingerprint) {
    const core::CommunicationModel prevComm = comm_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto id = comm_.createIdentity(name.toStdString(), fingerprint.toStdString(), &err);
    if (id.empty()) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return {};
    }
    if (!saveCommWithRollback(prevComm, prevImage, haveImage)) return {};
    peerError_.clear();
    emit commChanged();
    return QString::fromStdString(id);
}

QString AppController::commCreateContact(const QString &name, const QString &identityId,
                                         const QString &address) {
    const core::CommunicationModel prevComm = comm_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto id = comm_.createContact(name.toStdString(), identityId.toStdString(),
                                        address.toStdString(), &err);
    if (id.empty()) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return {};
    }
    if (!saveCommWithRollback(prevComm, prevImage, haveImage)) return {};
    peerError_.clear();
    emit commChanged();
    return QString::fromStdString(id);
}

bool AppController::commVerifyIdentity(const QString &id) {
    const core::CommunicationModel prevComm = comm_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const bool ok = comm_.verifyIdentity(id.toStdString(), &err);
    if (!ok) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return false;
    }
    if (!saveCommWithRollback(prevComm, prevImage, haveImage)) return false;
    peerError_.clear();
    emit commChanged();
    return true;
}

bool AppController::commSetTrusted(const QString &contactId, bool trusted) {
    const core::CommunicationModel prevComm = comm_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const bool ok = comm_.setContactTrusted(contactId.toStdString(), trusted, &err);
    if (!ok) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return false;
    }
    if (!saveCommWithRollback(prevComm, prevImage, haveImage)) return false;
    peerError_.clear();
    emit commChanged();
    return true;
}

QString AppController::commOpenConversation(const QString &contactId) {
    const core::CommunicationModel prevComm = comm_;
    const std::string prevActive = commActiveConversation_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto id = comm_.openConversation(contactId.toStdString(), &err);
    if (id.empty()) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return {};
    }
    commActiveConversation_ = id;
    if (!saveCommWithRollback(prevComm, prevImage, haveImage)) {
        commActiveConversation_ = prevActive;
        return {};
    }
    peerError_.clear();
    emit commChanged();
    return QString::fromStdString(id);
}

void AppController::persistCommQuiet() {
    std::string err;
    if (!saveCommMetadata(&err)) {
        qWarning() << "Message persist failed:" << QString::fromStdString(err);
        peerError_ = tr("Message state could not be persisted");
    }
}

QString AppController::commSendMessage(const QString &conversationId, const QString &body) {
    if (peerTrust_ == QStringLiteral("revoked")) {
        peerError_ = tr("Peer device was revoked; verify the fingerprint and re-pair before messaging");
        emit commChanged();
        return {};
    }
    if (body.isEmpty()) {
        peerError_ = tr("Message body is empty");
        emit commChanged();
        return {};
    }
    constexpr int kMaxMessageBytes = 64 * 1024;
    if (body.toUtf8().size() > kMaxMessageBytes) {
        peerError_ = tr("Message is too large (max %1 bytes)").arg(kMaxMessageBytes);
        emit commChanged();
        return {};
    }
    const core::CommunicationModel prevComm = comm_;
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto id = comm_.appendMessage(conversationId.toStdString(), "local",
                                        body.toStdString(), true, 0, &err);
    if (id.empty()) {
        peerError_ = QString::fromStdString(err);
        emit commChanged();
        return {};
    }
    // Persist the queued message BEFORE any transport send; a message whose
    // record cannot be persisted must not be sent or reported as queued.
    if (commStore_) {
        std::string saveErr;
        if (!saveCommMetadata(&saveErr)) {
            comm_ = prevComm;
            if (haveImage) vault_.restoreImage(prevImage, nullptr);
            peerError_ = tr("Message persist failed: %1").arg(QString::fromStdString(saveErr));
            emit commChanged();
            return {};
        }
    }
    // Route through the transport only when a session is established. Without
    // an established connection the message stays Queued (offline queue) and is
    // never reported as delivered.
    if (peerState_ == QStringLiteral("Connected")) {
        std::string terr;
        const std::string envelope = "SECURITOR-MSG|v1|" + id + "|" + body.toStdString();
        if (transport_.sendMessage(envelope, &terr, id)) {
            comm_.setMessageState(id, core::MessageState::Sending, nullptr);
            pendingSends_[id] = id;
        } else {
            comm_.setMessageState(id, core::MessageState::Failed, nullptr);
            peerError_ = QString::fromStdString(terr);
        }
        persistCommQuiet();
    }
    emit commChanged();
    return QString::fromStdString(id);
}

bool AppController::commRetryMessage(const QString &conversationId, const QString &messageId) {
    const auto msgs = comm_.messagesIn(conversationId.toStdString());
    const core::Message *found = nullptr;
    for (const auto &m : msgs) {
        if (m.id == messageId.toStdString()) { found = &m; break; }
    }
    if (!found || !found->outgoing) {
        peerError_ = tr("Message cannot be retried");
        emit commChanged();
        return false;
    }
    if (peerTrust_ == QStringLiteral("revoked")) {
        peerError_ = tr("Peer device was revoked; verify the fingerprint and re-pair before messaging");
        emit commChanged();
        return false;
    }
    if (found->state != core::MessageState::Failed &&
        found->state != core::MessageState::Queued &&
        found->state != core::MessageState::Sending) {
        peerError_ = tr("Message already sent");
        emit commChanged();
        return false;
    }
    if (pendingSends_.count(found->id)) {
        peerError_ = tr("Message is already being sent");
        emit commChanged();
        return false;
    }
    constexpr int kMaxRetryAttempts = 5;
    if (found->retryCount >= kMaxRetryAttempts) {
        peerError_ = tr("Message retry limit reached (%1 attempts); not retrying")
                         .arg(kMaxRetryAttempts);
        emit commChanged();
        return false;
    }
    if (peerState_ != QStringLiteral("Connected")) {
        peerError_ = tr("Not connected; message stays queued");
        emit commChanged();
        return false;
    }
    constexpr size_t kMaxMessageBytes = 64 * 1024;
    if (found->body.size() > kMaxMessageBytes) {
        peerError_ = tr("Message is too large to send");
        emit commChanged();
        return false;
    }
    std::string terr;
    const std::string envelope = "SECURITOR-MSG|v1|" + found->id + "|" + found->body;
    if (!transport_.sendMessage(envelope, &terr, found->id)) {
        comm_.setMessageState(messageId.toStdString(), core::MessageState::Failed, nullptr);
        peerError_ = QString::fromStdString(terr);
        persistCommQuiet();
        emit commChanged();
        return false;
    }
    comm_.setMessageState(messageId.toStdString(), core::MessageState::Sending, nullptr);
    comm_.setMessageRetryCount(found->id, found->retryCount + 1, nullptr);
    pendingSends_[found->id] = found->id;
    peerError_.clear();
    std::string saveErr;
    if (commStore_ && !saveCommMetadata(&saveErr)) {
        // The message is already on the wire; report the persistence failure
        // honestly instead of returning success.
        peerError_ = tr("Message sent but state persist failed: %1")
                         .arg(QString::fromStdString(saveErr));
        emit commChanged();
        return false;
    }
    emit commChanged();
    return true;
}

QVariantList AppController::identities() const {
    QVariantList out;
    for (const auto &i : comm_.identities()) {
        QVariantMap m;
        m["id"] = QString::fromStdString(i.id);
        m["name"] = QString::fromStdString(i.displayName);
        m["fingerprint"] = QString::fromStdString(i.fingerprint);
        m["verified"] = i.verified;
        out.append(m);
    }
    return out;
}

QVariantList AppController::contacts() const {
    QVariantList out;
    for (const auto &c : comm_.contacts()) {
        QVariantMap m;
        m["id"] = QString::fromStdString(c.id);
        m["name"] = QString::fromStdString(c.displayName);
        m["trusted"] = c.trusted;
        m["address"] = QString::fromStdString(c.address);
        out.append(m);
    }
    return out;
}

QVariantList AppController::commMessages() const {
    QVariantList out;
    if (commActiveConversation_.empty()) return out;
    for (const auto &msg : comm_.messagesIn(commActiveConversation_)) {
        QVariantMap m;
        m["id"] = QString::fromStdString(msg.id);
        m["body"] = QString::fromStdString(msg.body);
        m["outgoing"] = msg.outgoing;
        m["state"] = static_cast<int>(msg.state);
        m["retryCount"] = msg.retryCount;
        out.append(m);
    }
    return out;
}

void AppController::setTheme(const QString &v) {
    auto next = settings_;
    next.theme = v.toStdString();
    if (!next.validate()) {
        setStatus(tr("Invalid theme setting"));
        return;
    }
    settings_ = next;
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setFontSize(int v) {
    if (settings_.fontSize == v) return;
    auto next = settings_;
    next.fontSize = v;
    if (!next.validate()) {
        setStatus(tr("Font size must be between 8 and 48"));
        return;
    }
    settings_ = next;
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setWordWrap(bool v) {
    if (settings_.wordWrap == v) return;
    settings_.wordWrap = v;
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setTabSize(int v) {
    if (settings_.tabSize == v) return;
    auto next = settings_;
    next.tabSize = v;
    if (!next.validate()) {
        setStatus(tr("Tab size must be between 1 and 16"));
        return;
    }
    settings_ = next;
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setAutoLockMinutes(int v) {
    if (settings_.autoLockMinutes == v) return;
    auto next = settings_;
    next.autoLockMinutes = v;
    if (!next.validate()) {
        setStatus(tr("Auto-lock must be between 1 and 1440 minutes"));
        return;
    }
    settings_ = next;
    // Apply the new interval immediately to the running timer.
    if (vault_.isOpen()) scheduleAutoLock();
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setClipboardClearSeconds(int v) {
    if (settings_.clipboardClearSeconds == v) return;
    auto next = settings_;
    next.clipboardClearSeconds = v;
    if (!next.validate()) {
        setStatus(tr("Clipboard clear must be between 0 and 3600 seconds"));
        return;
    }
    settings_ = next;
    // Apply the new delay to a clipboard we already own; 0 disables the timer.
    if (clipboardTimer_ && clipboardGuard_.owned()) {
        clipboardTimer_->stop();
        if (v > 0) clipboardTimer_->start(v * 1000);
    }
    persistSettingsQuiet();
    emit settingsChanged();
}

void AppController::setDocumentText(const QString &v) {
    notifyUserActivity();
    constexpr int kMaxDocBytes = 16 * 1024 * 1024;
    const QByteArray utf8 = v.toUtf8();
    auto *doc = session_.active();
    if (doc && utf8.size() > kMaxDocBytes) {
        setStatus(tr("Document too large to edit in memory (max %1 MiB)").arg(kMaxDocBytes / (1024 * 1024)));
        return;
    }
    if (!doc) {
        session_.newDocument();
    }
    session_.setActiveContent(utf8.toStdString());
    searchMatchStart_ = -1;
    searchMatchLength_ = 0;
    emit searchMatchChanged();
    emit documentChanged();
    emit tabsChanged();
    scheduleRecoveryIfDirty();
}

void AppController::scheduleRecoveryIfDirty() {
    auto *doc = session_.active();
    if (vault_.isOpen() && documentStore_ && !recoveredDraftActive_ && doc &&
        doc->state() != core::DocumentState::Saved) {
        if (recoveryTimer_) recoveryTimer_->start();
    }
}

QString AppController::documentText() const {
    auto *doc = session_.active();
    return doc ? QString::fromStdString(doc->content()) : QString();
}

QString AppController::documentPath() const {
    auto *doc = session_.active();
    return doc ? QString::fromStdString(doc->path()) : QString();
}

QString AppController::documentState() const {
    auto *doc = session_.active();
    if (!doc) return QStringLiteral("No document");
    switch (doc->state()) {
    case core::DocumentState::Saved: return QStringLiteral("Saved");
    case core::DocumentState::Modified: return QStringLiteral("Modified");
    case core::DocumentState::Saving: return QStringLiteral("Saving");
    case core::DocumentState::Error: return QStringLiteral("Error");
    }
    return QStringLiteral("Unknown");
}

QString AppController::documentEncoding() const {
    auto *doc = session_.active();
    if (!doc) return QStringLiteral("utf-8");
    return QString::fromLatin1(core::TextCodec::name(doc->encoding()));
}

void AppController::setDocumentEncoding(const QString &encoding) {
    auto *doc = session_.active();
    if (!doc) return;
    TextEncoding e = TextEncoding::Utf8;
    if (!core::TextCodec::fromName(encoding.toLower().toStdString(), &e)) {
        setStatus(tr("Unknown encoding: %1").arg(encoding));
        return;
    }
    if (!core::TextCodec::lossless(doc->content(), e)) {
        setStatus(tr("Content cannot be represented in %1; encoding not changed").arg(encoding));
        return;
    }
    session_.setActiveEncoding(e);
    if (session_.active()) session_.active()->markModified();
    emit documentChanged();
    emit tabsChanged();
    scheduleRecoveryIfDirty();
}

QString AppController::documentError() const {
    auto *doc = session_.active();
    return doc ? QString::fromStdString(doc->error()) : QString();
}

int AppController::wordCount() const {
    auto *doc = session_.active();
    return doc ? static_cast<int>(doc->stats().words) : 0;
}

int AppController::charCount() const {
    auto *doc = session_.active();
    return doc ? static_cast<int>(doc->stats().characters) : 0;
}

int AppController::lineCount() const {
    auto *doc = session_.active();
    return doc ? static_cast<int>(doc->stats().lines) : 0;
}

QVariantList AppController::tabs() const {
    QVariantList out;
    for (const auto &info : session_.infos()) {
        QVariantMap m;
        m["path"] = QString::fromStdString(info.path);
        const QString name = info.path.empty()
            ? tr("Untitled")
            : QString::fromStdString(info.path).section('/', -1);
        const bool dirty = info.state != core::DocumentState::Saved;
        m["title"] = name + (dirty ? " *" : "");
        out.append(m);
    }
    return out;
}

QString AppController::markdownHtml() const {
    auto *doc = session_.active();
    if (!doc) return QString();
    const std::string html = core::MarkdownRenderer::toHtml(doc->content());
    return QString::fromStdString(html);
}

RecentFiles AppController::recentFiles() const {
    return recentFilesCache_;
}

QVariantList AppController::recentFilesForQml() const {
    QVariantList out;
    for (const auto &f : recentFilesCache_.entries()) {
        QVariantMap m;
        m["path"] = QString::fromStdString(f.path);
        m["type"] = QString::fromStdString(f.type);
        m["pinned"] = f.pinned;
        out.append(m);
    }
    return out;
}

QString AppController::bencStatus() const {
    auto c = infrastructure::BencAdapter::capabilities();
    return c.memoryApi == infrastructure::EncryptionAvailability::Available
        ? QStringLiteral("Available")
        : QStringLiteral("Unavailable (blocked)");
}

QString AppController::bencDetail() const {
    auto c = infrastructure::BencAdapter::capabilities();
    return QString::fromStdString(c.detail);
}

bool AppController::bencMlkemAvailable() const {
    return infrastructure::BencAdapter::capabilities().mlkemAvailable;
}

QString AppController::secnetStatus() const {
    auto s = infrastructure::SecnetAdapter::status();
    return QString::fromStdString(s.compiled ? "Linked (partial)" : "Not linked");
}

QString AppController::secnetDetail() const {
    auto s = infrastructure::SecnetAdapter::status();
    return QString::fromStdString(s.detail);
}

QString AppController::appVersion() const {
    return QString::fromLatin1(core::kAppVersion);
}

void AppController::setStatus(const QString &msg) {
    if (statusMessage_ == msg) return;
    statusMessage_ = msg;
    emit statusMessageChanged();
}

bool AppController::saveRecentFiles(std::string *error) {
    if (!recentFilesStore_) return false;
    if (!recentFilesStore_->save(recentFilesCache_, error)) return false;
    return vault_.persist(error);
}

bool AppController::saveWorkspace(std::string *error) {
    if (!workspaceStore_) return false;
    if (!workspaceStore_->save(workspace_, error)) return false;
    return vault_.persist(error);
}

bool AppController::saveWorkspaceWithRollback(const std::vector<WorkspaceNode> &prevNodes,
                                              const std::string &prevImage, bool haveImage) {
    // Locked vault: workspace is a transient in-memory model (nothing to persist).
    if (!workspaceStore_) return true;
    std::string saveErr;
    if (saveWorkspace(&saveErr)) return true;
    // Metadata ops failed to persist: restore the model and the in-memory vault
    // image so UI and store match the last durable snapshot, and report failure.
    workspace_.restore(prevNodes, nullptr);
    if (haveImage) vault_.restoreImage(prevImage, nullptr);
    workspaceError_ = tr("Workspace persist failed: %1").arg(QString::fromStdString(saveErr));
    emit workspaceChanged();
    return false;
}

bool AppController::saveCommMetadata(std::string *error) {
    if (!commStore_) return false;
    if (!commStore_->save(comm_, error)) return false;
    return vault_.persist(error);
}

bool AppController::unlockVault(const QString &password) {
    if (vault_.isOpen()) { emit vaultChanged(); return true; }
    std::string err;
    std::string pwCopy = password.toStdString();
    const bool opened = vault_.open(pwCopy, &err);
    wipeSecret(pwCopy);
    if (!opened) {
        vaultError_ = QString::fromStdString(err);
        emit vaultChanged();
        return false;
    }
    settingsStore_ = std::make_unique<SettingsStoreSqlite>(vault_.db());
    recentFilesStore_ = std::make_unique<RecentFilesStoreSqlite>(vault_.db());
    commStore_ = std::make_unique<CommunicationStoreSqlite>(vault_.db());
    workspaceStore_ = std::make_unique<WorkspaceStoreSqlite>(vault_.db());
    documentStore_ = std::make_unique<DocumentStoreSqlite>(vault_.db());
    pairingStore_ = std::make_unique<PairingStoreSqlite>(vault_.db());
    if (!settingsStore_->initialize(&err)) {
        vaultError_ = QString::fromStdString(err);
        lockVault();
        return false;
    }
    core::Settings loaded;
    if (settingsStore_->load(&loaded, &err)) settings_ = loaded;
    recentFilesStore_->initialize(&err);
    recentFilesStore_->load(&recentFilesCache_, &err);
    commStore_->initialize(&err);
    commStore_->load(&comm_, &err);
    // Messages left in Sending were interrupted by a crash/restart or a lost
    // session; their envelope id is stable so they are safe to queue again.
    {
        bool changed = false;
        for (const auto &conv : comm_.conversations()) {
            for (const auto &m : comm_.messagesIn(conv.id)) {
                if (m.outgoing && m.state == core::MessageState::Sending) {
                    comm_.setMessageState(m.id, core::MessageState::Queued, nullptr);
                    changed = true;
                }
            }
        }
        if (changed) {
            std::string saveErr;
            if (!commStore_->save(comm_, &saveErr))
                qWarning() << "Interrupted send recovery save failed:"
                           << QString::fromStdString(saveErr);
        }
    }
    workspaceStore_->initialize(&err);
    documentStore_->initialize(&err);
    pairingStore_->initialize(&err);
    pairedDevices_.clear();
    pairingStore_->load(&pairedDevices_, &err);
    if (workspaceStore_->load(&workspace_, &err)) {
        if (const auto *root = workspace_.root()) workspaceFolderId_ = root->id;
    }
    vaultError_.clear();
    scheduleAutoLock();
    refreshRecoveryState();
    emit vaultChanged();
    emit settingsChanged();
    emit recentFilesChanged();
    emit commChanged();
    return true;
}

void AppController::scheduleAutoLock() {
    if (!autoLockTimer_) return;
    autoLockTimer_->stop();
    if (!vault_.isOpen()) return;
    int minutes = settings_.autoLockMinutes;
    if (minutes < 1) minutes = 1;
    lastActivity_ = QDateTime::currentDateTimeUtc();
    const int ms = autoLockOverrideMs_ > 0 ? autoLockOverrideMs_ : minutes * 60 * 1000;
    autoLockTimer_->start(ms);
}

void AppController::peerInjectMessageForTest(const QString &text) {
    handleInboundPeerMessage(text);
}

void AppController::setPersistFailureForTest(bool fail) {
    vault_.setPersistFailureForTest(fail);
}

void AppController::setSealFailureForTest(bool fail) {
    vault_.setSealFailureForTest(fail);
}

void AppController::setUnsealFailureForTest(bool fail) {
    vault_.setUnsealFailureForTest(fail);
}

void AppController::setWorkspaceWriteFailureForTest() {
    if (workspaceStore_) workspaceStore_->setFailNextWriteForTest();
}

bool AppController::setMessageRetryCountForTest(const QString &conversationId,
                                                const QString &messageId, int count) {
    bool inConv = false;
    for (const auto &m : comm_.messagesIn(conversationId.toStdString())) {
        if (m.id == messageId.toStdString()) { inConv = true; break; }
    }
    if (!inConv) return false;
    if (!comm_.setMessageRetryCount(messageId.toStdString(), count, nullptr)) return false;
    persistCommQuiet();
    emit commChanged();
    return true;
}

bool AppController::setMessageStateForTest(const QString &conversationId,
                                           const QString &messageId, int state) {
    if (state < static_cast<int>(core::MessageState::Draft) ||
        state > static_cast<int>(core::MessageState::Failed)) return false;
    bool inConv = false;
    for (const auto &m : comm_.messagesIn(conversationId.toStdString())) {
        if (m.id == messageId.toStdString()) { inConv = true; break; }
    }
    if (!inConv) return false;
    if (!comm_.setMessageState(messageId.toStdString(),
                               static_cast<core::MessageState>(state), nullptr)) return false;
    persistCommQuiet();
    emit commChanged();
    return true;
}

void AppController::setAutoLockOverrideMs(int ms) {
    autoLockOverrideMs_ = ms;
    if (vault_.isOpen()) scheduleAutoLock();
}

void AppController::copySecureText(const QString &text) {
    if (text.isEmpty()) return;
    auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!guiApp) {
        setStatus(tr("Clipboard unavailable (no GUI application)"));
        return;
    }
    if (auto *cb = guiApp->clipboard()) {
        settingClipboard_ = true;
        cb->setText(text);
        settingClipboard_ = false;
        clipboardGuard_.remember(text.toStdString());
        const int secs = settings_.clipboardClearSeconds;
        if (clipboardTimer_) {
            clipboardTimer_->stop();
            if (secs > 0) clipboardTimer_->start(secs * 1000);
        }
        setStatus(tr("Copied to clipboard; auto-clear in %1s").arg(secs > 0 ? secs : 0));
    }
}

void AppController::clearClipboardNow() {
    if (clipboardTimer_) clipboardTimer_->stop();
    auto *guiApp = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!guiApp) {
        clipboardGuard_.forget();
        return;
    }
    if (auto *cb = guiApp->clipboard()) {
        const std::string current = cb->text().toStdString();
        if (clipboardGuard_.takeIfOwned(current)) {
            settingClipboard_ = true;
            cb->clear();
            settingClipboard_ = false;
            setStatus(tr("Clipboard cleared"));
        } else {
            setStatus(tr("Clipboard cleared skipped (content changed elsewhere)"));
        }
    } else {
        clipboardGuard_.forget();
    }
}

void AppController::notifyUserActivity() {
    if (vault_.isOpen()) scheduleAutoLock();
}

void AppController::lockVault() {
    if (autoLockTimer_) autoLockTimer_->stop();
    // Seal a pending debounced recovery draft before the final persist so a
    // lock (manual, auto-lock or lifecycle) does not lose unsaved content.
    flushPendingRecovery();
    // A running file operation must not keep processing plaintext after lock.
    if (fileOpState_ && !fileOpState_->done.load()) fileOpState_->cancel.store(true);
    if (fileOpPollTimer_) fileOpPollTimer_->stop();
    // Locking ends any live network session and stops peer polling; a locked
    // vault must not keep a peer session or process inbound frames.
    if (peerTimer_) peerTimer_->stop();
    transport_.stop();
    peerState_ = QString::fromStdString(transport_.state());
    peerFingerprint_.clear();
    discoveryStatus_.clear();
    peerTrust_.clear();
    peerError_.clear();
    lastPairingState_.clear();
    lastTransferState_.clear();
    lastTransferActive_ = false;
    lastTransferTransferred_ = 0;
    // A locked vault must not retain plaintext peer chat log or connection info.
    peerMessages_.clear();
    commActiveConversation_.clear();
    lastConnectHost_.clear();
    lastConnectPort_ = 0;
    lastConnectTls_ = SecnetTlsParams{};
    hadLastConnect_ = false;
    emit peerChanged();
    // Persist before closing (best effort; the user may have unpersisted state).
    if (vault_.isOpen()) {
        std::string err;
        if (!vault_.persist(&err)) qWarning() << "Vault persist on lock failed:"
                                               << QString::fromStdString(err);
    }
    settingsStore_.reset();
    recentFilesStore_.reset();
    commStore_.reset();
    workspaceStore_.reset();
    documentStore_.reset();
    pairingStore_.reset();
    pairedDevices_.clear();
    pendingSends_.clear();
    pairing_ = PairingManager();
    pairingError_.clear();
    vaultDocumentId_.clear();
    workspaceFileId_.clear();
    recoveryAvailable_ = false;
    recoveredDraftActive_ = false;
    recoveryName_.clear();
    recoveryPreview_.clear();
    if (recoveryTimer_) recoveryTimer_->stop();
    emit recoveryChanged();
    recentFilesCache_.clear();
    comm_ = core::CommunicationModel();
    settings_ = core::Settings{};
    session_ = core::DocumentSession();
    clearClipboardNow();
    vault_.close();
    // Keyring-held password is kept only in keyring, not in memory after lock.
    if (!keyringPassword_.isEmpty()) {
        keyringPassword_.fill(QChar(0));
        keyringPassword_.clear();
    }
    vaultError_.clear();
    emit vaultChanged();
    emit settingsChanged();
    emit recentFilesChanged();
    emit commChanged();
    emit documentChanged();
    emit tabsChanged();
}

QVariantList AppController::vaultDocuments() const {
    QVariantList out;
    if (!documentStore_) return out;
    for (const auto &r : documentStore_->list()) {
        QVariantMap m;
        m["id"] = QString::fromStdString(r.id);
        m["name"] = QString::fromStdString(r.name);
        m["format"] = QString::fromStdString(r.format);
        out.append(m);
    }
    return out;
}

QString AppController::saveDocumentToVault(const QString &name) {
    auto *doc = session_.active();
    if (!doc) {
        setStatus(tr("No active document"));
        return {};
    }
    if (!documentStore_) {
        setStatus(tr("Vault is locked; unlock to save documents"));
        return {};
    }
    DocumentStoreSqlite::DocumentRecord rec;
    rec.id = vaultDocumentId_.toStdString();
    rec.name = name.trimmed().toStdString();
    if (rec.name.empty()) rec.name = "Untitled";
    const auto dot = rec.name.rfind('.');
    if (dot != std::string::npos) rec.format = rec.name.substr(dot + 1);
    rec.encoding = core::TextCodec::name(doc->encoding());
    switch (doc->lineEnding()) {
    case core::LineEnding::CRLF: rec.lineEnding = "crlf"; break;
    case core::LineEnding::CR: rec.lineEnding = "cr"; break;
    default: rec.lineEnding = "lf"; break;
    }
    rec.content = doc->content();
    // Capture pre-save state so a persist failure leaves no phantom document
    // row in the in-memory vault (which a later persist would silently commit).
    DocumentStoreSqlite::DocumentRecord prevRec;
    const bool hadPrev = !rec.id.empty() && documentStore_->load(rec.id, &prevRec, nullptr);
    std::string prevImage;
    const bool haveImage = vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const std::string id = documentStore_->save(rec, &err);
    if (id.empty()) {
        setStatus(tr("Vault save failed: %1").arg(QString::fromStdString(err)));
        return {};
    }
    if (!vault_.persist(&err)) {
        if (haveImage) {
            vault_.restoreImage(prevImage, nullptr);
        } else if (hadPrev) {
            documentStore_->save(prevRec, nullptr);
        } else {
            documentStore_->remove(id, nullptr);
        }
        setStatus(tr("Vault persist failed: %1").arg(QString::fromStdString(err)));
        return {};
    }
    vaultDocumentId_ = QString::fromStdString(id);
    doc->markSaved();
    maybeClearRecoveryForSavedDoc();
    setStatus(tr("Saved to vault: %1").arg(name));
    emit documentChanged();
    emit tabsChanged();
    emit vaultChanged();
    return vaultDocumentId_;
}

bool AppController::openVaultDocument(const QString &id) {
    flushPendingRecovery();
    if (!documentStore_) {
        setStatus(tr("Vault is locked; unlock to open documents"));
        return false;
    }
    DocumentStoreSqlite::DocumentRecord rec;
    std::string err;
    if (!documentStore_->load(id.toStdString(), &rec, &err)) {
        setStatus(tr("Vault open failed: %1").arg(QString::fromStdString(err)));
        return false;
    }
    core::TextEncoding enc = core::TextEncoding::Utf8;
    if (!core::TextCodec::fromName(rec.encoding, &enc)) enc = core::TextEncoding::Utf8;
    core::LineEnding le = core::LineEnding::LF;
    if (rec.lineEnding == "crlf") le = core::LineEnding::CRLF;
    else if (rec.lineEnding == "cr") le = core::LineEnding::CR;
    session_.openVaultDocument(rec.id, rec.name, rec.content, enc, le);
    vaultDocumentId_ = QString::fromStdString(rec.id);
    resetTransientState();
    setStatus(tr("Opened from vault: %1").arg(QString::fromStdString(rec.name)));
    emit documentChanged();
    emit tabsChanged();
    emit vaultChanged();
    return true;
}

bool AppController::removeVaultDocument(const QString &id) {
    if (!documentStore_) {
        setStatus(tr("Vault is locked"));
        return false;
    }
    std::string prevImage;
    const bool haveImage = vault_.captureImage(&prevImage, nullptr);
    std::string err;
    if (!documentStore_->remove(id.toStdString(), &err)) {
        setStatus(tr("Vault delete failed: %1").arg(QString::fromStdString(err)));
        return false;
    }
    if (!vault_.persist(&err)) {
        // Restore the deleted row so a failed delete is not silently committed
        // by a later vault persist.
        if (haveImage) vault_.restoreImage(prevImage, nullptr);
        setStatus(tr("Vault delete failed: %1").arg(QString::fromStdString(err)));
        return false;
    }
    if (vaultDocumentId_ == id) vaultDocumentId_.clear();
    emit vaultChanged();
    return true;
}

bool AppController::rememberVaultPassword(const QString &password) {
    if (password.isEmpty()) return false;
    if (!Keyring::available()) {
        vaultError_ = tr("System keyring is not available");
        emit vaultChanged();
        return false;
    }
    QString err;
    if (!Keyring::store(QStringLiteral("securitor"), QStringLiteral("vault"), password, &err)) {
        vaultError_ = tr("Keyring store failed: %1").arg(err);
        emit vaultChanged();
        return false;
    }
    keyringPassword_ = password;
    vaultError_.clear();
    emit vaultChanged();
    return true;
}

bool AppController::unlockVaultFromKeyring() {
    if (!Keyring::available()) {
        vaultError_ = tr("System keyring is not available");
        emit vaultChanged();
        return false;
    }
    QString secret, err;
    if (!Keyring::lookup(QStringLiteral("securitor"), QStringLiteral("vault"), &secret, &err)) {
        vaultError_ = tr("Keyring lookup failed: %1").arg(err);
        emit vaultChanged();
        return false;
    }
    if (!unlockVault(secret)) {
        secret.fill(QChar(0));
        return false;
    }
    keyringPassword_ = secret;
    secret.fill(QChar(0));
    return true;
}

void AppController::forgetVaultPassword() {
    if (Keyring::available()) {
        QString err;
        Keyring::clear(QStringLiteral("securitor"), QStringLiteral("vault"), &err);
    }
    if (!keyringPassword_.isEmpty()) {
        keyringPassword_.fill(QChar(0));
        keyringPassword_.clear();
    }
    emit vaultChanged();
}

void AppController::persistSettingsQuiet() {
    if (!settingsStore_ || !vault_.isOpen()) return;
    std::string err;
    if (!settingsStore_->save(settings_, &err)) {
        qWarning() << "Settings save failed:" << QString::fromStdString(err);
        setStatus(tr("Failed to save settings: %1").arg(QString::fromStdString(err)));
        return;
    }
    if (!vault_.persist(&err)) {
        qWarning() << "Vault persist failed:" << QString::fromStdString(err);
        setStatus(tr("Failed to persist settings: %1").arg(QString::fromStdString(err)));
    }
}

bool AppController::saveSettings() {
    if (!settingsStore_) {
        setStatus(tr("Vault is locked; unlock to save settings"));
        return false;
    }
    std::string err;
    if (!settingsStore_->save(settings_, &err)) {
        setStatus(tr("Failed to save settings: %1").arg(QString::fromStdString(err)));
        return false;
    }
    if (!vault_.persist(&err)) {
        setStatus(tr("Failed to persist encrypted vault: %1").arg(QString::fromStdString(err)));
        return false;
    }
    setStatus(tr("Settings saved"));
    emit settingsChanged();
    return true;
}

bool AppController::openDocument(const QString &path) {
    flushPendingRecovery();
    const std::string p = path.toStdString();
    const auto ext = QFileInfo(path).suffix().toLower();
    if (ext != "txt" && ext != "md" && ext != "markdown" && ext != "rtf") {
        setStatus(tr("Unsupported document type: %1").arg(ext.isEmpty() ? tr("unknown") : ext));
        return false;
    }
    // Bound editable document memory: refuse files above the in-memory limit.
    {
        constexpr unsigned long long kMaxDocBytes = 16ull * 1024 * 1024;
        const auto sz = infrastructure::FileStore::sizeBytes(p);
        if (sz > kMaxDocBytes) {
            setStatus(tr("Document too large to edit in memory (%1 bytes)").arg(sz));
            return false;
        }
    }
    std::string data;
    std::string err;
    if (!infrastructure::FileStore::readText(p, &data, &err)) {
        setStatus(tr("Open failed: %1").arg(QString::fromStdString(err)));
        return false;
    }
    // Detect encoding first: UTF-16 BOM-marked text legitimately contains NUL bytes.
    core::TextEncoding detectedEncoding = core::TextCodec::detect(data);
    const bool hasUnicodeBom =
        (data.size() >= 2 &&
         ((static_cast<unsigned char>(data[0]) == 0xFF && static_cast<unsigned char>(data[1]) == 0xFE) ||
          (static_cast<unsigned char>(data[0]) == 0xFE && static_cast<unsigned char>(data[1]) == 0xFF))) ||
        (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xEF &&
         static_cast<unsigned char>(data[1]) == 0xBB && static_cast<unsigned char>(data[2]) == 0xBF);
    // Binary files must not be presented as text documents.
    if (!hasUnicodeBom) {
        size_t probe = std::min<size_t>(data.size(), 4096);
        size_t nul = 0, ctrl = 0;
        for (size_t i = 0; i < probe; ++i) {
            unsigned char c = static_cast<unsigned char>(data[i]);
            if (c == 0) ++nul;
            else if (c < 0x09 || (c > 0x0D && c < 0x20)) ++ctrl;
        }
        if (probe > 0 && (nul > 0 || ctrl * 10 > probe)) {
            setStatus(tr("Binary file not shown in text editor: %1").arg(path));
            return false;
        }
    }
    // Decode bytes according to detected encoding (UTF-8/UTF-16 BOM/Latin-1).
    std::string decoded = core::TextCodec::decode(data, &detectedEncoding);
    // Convert RTF to plain text for editing
    std::string content = decoded;
    const std::string extStr = ext.toStdString();
    if (extStr == "rtf") {
        std::string rtfErr;
        content = core::RtfConverter::toPlainText(decoded, &rtfErr);
        if (!rtfErr.empty()) {
            setStatus(tr("RTF parse error: %1").arg(QString::fromStdString(rtfErr)));
            return false;
        }
    }
    vaultDocumentId_.clear();
    workspaceFileId_.clear();
    session_.openDocument(p, content);
    session_.setActiveEncoding(extStr == "rtf" ? core::TextEncoding::Utf8 : detectedEncoding);
    if (auto *opened = session_.active()) opened->setDiskStamp(core::TextDocument::statStamp(p));
    searchMatchStart_ = -1;
    searchMatchLength_ = 0;
    emit searchMatchChanged();
    recentFilesCache_.add(p, ext.toUpper().toStdString());
    std::string recentErr;
    if (!saveRecentFiles(&recentErr)) {
        qWarning() << "Failed to save recent files:" << QString::fromStdString(recentErr);
    }
    setStatus(tr("Opened %1").arg(path));
    emit documentChanged();
    emit tabsChanged();
    emit recentFilesChanged();
    return true;
}

bool AppController::saveDocument() {
    auto *doc = session_.active();
    if (!doc) {
        setStatus(tr("No active document"));
        return false;
    }
    if (doc->path().empty()) {
        setStatus(tr("No document path; use Save As"));
        return false;
    }
    return saveDocumentAs(QString::fromStdString(doc->path()));
}

bool AppController::saveDocumentAs(const QString &path) {
    return saveDocumentAsForcedImpl(path, false);
}

bool AppController::saveDocumentAsForced(const QString &path) {
    return saveDocumentAsForcedImpl(path, true);
}

bool AppController::saveDocumentAsForcedImpl(const QString &path, bool force) {
    auto *doc = session_.active();
    if (!doc) {
        setStatus(tr("No active document"));
        return false;
    }
    if (path.isEmpty()) {
        setStatus(tr("No output path"));
        return false;
    }
    // External-modification guard: if the file on disk changed since we loaded or
    // last saved it, refuse to silently overwrite unless the user explicitly forces.
    if (!force && !doc->path().empty() && path.toStdString() == doc->path()) {
        const uint64_t current = core::TextDocument::statStamp(doc->path());
        if (doc->diskStamp() != 0 && current != doc->diskStamp()) {
            setStatus(tr("File changed on disk since it was opened; reopen it or save to a new path"));
            return false;
        }
    }
    const int idx = session_.activeIndex();
    const std::string extStr = QFileInfo(path).suffix().toLower().toStdString();
    const std::string inMemory = doc->content();          // LF-normalized internal text
    const core::LineEnding ending = doc->lineEnding();
    const TextEncoding enc = doc->encoding();
    std::string onDisk = doc->contentForDisk();
    // RTF conversion applies only to the output file, never to editor state.
    if (extStr == "rtf") {
        std::string rtfErr;
        onDisk = core::RtfConverter::toRtf(inMemory, &rtfErr);
        if (!rtfErr.empty()) {
            session_.markActiveError(rtfErr);
            setStatus(tr("RTF export error: %1").arg(QString::fromStdString(rtfErr)));
            emit documentChanged();
            emit tabsChanged();
            return false;
        }
    }
    else {
        // Encode text for the selected/loaded encoding; refuse lossy Latin-1 only when
        // the user explicitly chose Latin-1 for non-Latin data (never silent '?' loss).
        if (enc != TextEncoding::Utf8) {
            if (!core::TextCodec::lossless(onDisk, enc)) {
                session_.markActiveError("content cannot be represented in selected encoding");
                setStatus(tr("Save failed: content cannot be represented in the selected encoding"));
                emit documentChanged();
                emit tabsChanged();
                return false;
            }
            onDisk = core::TextCodec::encode(onDisk, enc);
        }
    }
    session_.markActiveSaving();
    emit documentChanged();
    emit tabsChanged();
    std::string err;
    const std::string p = path.toStdString();
    if (!infrastructure::FileStore::writeTextAtomic(p, onDisk, &err)) {
        session_.markActiveError(err);
        setStatus(tr("Save failed: %1").arg(QString::fromStdString(err)));
        emit documentChanged();
        emit tabsChanged();
        return false;
    }
    // Keep the editor's plain text; only path/state change. Line ending is preserved
    // (RTF always stores paragraphs, so LF is the internal representation).
    auto *target = session_.at(idx);
    if (target) {
        *target = core::TextDocument(p);
        target->setContent(inMemory);
        if (extStr != "rtf") {
            // restore original ending for non-RTF output
            core::TextDocument preserved(p);
            preserved.load(core::TextDocument::convertFromLf(inMemory, ending));
            preserved.setEncoding(enc);
            *target = std::move(preserved);
        } else {
            target->setEncoding(TextEncoding::Utf8);
        }
        target->setDiskStamp(core::TextDocument::statStamp(p));
        target->markSaved();
        if (recoveredDraftActive_ && target->isRecoveredDraft()) {
            // active() may be target; use explicit check through helper
        }
        maybeClearRecoveryForSavedDoc();
    }
    const std::string extUpper = QFileInfo(path).suffix().toUpper().toStdString();
    recentFilesCache_.add(p, extUpper.empty() ? "TXT" : extUpper);
    std::string recentErr;
    if (!saveRecentFiles(&recentErr)) {
        qWarning() << "Failed to save recent files:" << QString::fromStdString(recentErr);
    }
    setStatus(tr("Saved %1").arg(path));
    emit documentChanged();
    emit tabsChanged();
    emit recentFilesChanged();
    return true;
}

void AppController::saveRecoveryDraftNow() {
    if (!vault_.isOpen() || !documentStore_) return;
    // Never overwrite a sealed recovered draft with a different document while
    // the recovered copy is still open and unsaved.
    if (recoveredDraftActive_) return;
    auto *doc = session_.active();
    if (!doc) return;
    if (doc->state() == core::DocumentState::Saved) {
        clearRecoveryDraft(true);
        return;
    }
    DocumentStoreSqlite::DocumentRecord rec;
    rec.id = "recovery-draft";
    const std::string path = doc->path();
    if (!path.empty()) {
        const auto slash = path.find_last_of("/\\");
        rec.name = slash == std::string::npos ? path : path.substr(slash + 1);
    } else {
        rec.name = "Recovered draft";
    }
    rec.format = "txt";
    rec.encoding = core::TextCodec::name(doc->encoding());
    rec.lineEnding = "lf";
    rec.content = doc->content();
    std::string err;
    if (documentStore_->save(rec, &err).empty()) return;
    if (!vault_.persist(&err)) {
        setStatus(tr("Draft recovery persist failed: %1").arg(QString::fromStdString(err)));
        return;
    }
    refreshRecoveryState();
}

void AppController::clearRecoveryDraft(bool persistVault) {
    if (recoveryTimer_) recoveryTimer_->stop();
    recoveredDraftActive_ = false;
    if (recoveryAvailable_) {
        recoveryAvailable_ = false;
        recoveryName_.clear();
        recoveryPreview_.clear();
        emit recoveryChanged();
    }
    if (!vault_.isOpen() || !documentStore_) return;
    DocumentStoreSqlite::DocumentRecord existing;
    if (documentStore_->load("recovery-draft", &existing, nullptr)) {
        std::string err;
        documentStore_->remove("recovery-draft", &err);
        if (persistVault) vault_.persist(&err);
    }
}

void AppController::refreshRecoveryState() {
    recoveryAvailable_ = false;
    recoveryName_.clear();
    recoveryPreview_.clear();
    if (!recoveredDraftActive_ && vault_.isOpen() && documentStore_) {
        DocumentStoreSqlite::DocumentRecord rec;
        if (documentStore_->load("recovery-draft", &rec, nullptr)) {
            recoveryAvailable_ = true;
            recoveryName_ = QString::fromStdString(rec.name);
            recoveryPreview_ = QString::fromStdString(rec.content.substr(0, 80));
        }
    }
    emit recoveryChanged();
}

void AppController::maybeClearRecoveryForSavedDoc() {
    auto *doc = session_.active();
    if (!doc) return;
    if (recoveredDraftActive_ && !doc->isRecoveredDraft()) return; // keep sealed draft
    if (doc->isRecoveredDraft()) doc->setRecoveredDraft(false);
    clearRecoveryDraft(true);
}

void AppController::flushPendingRecovery() {
    if (recoveryTimer_ && recoveryTimer_->isActive()) {
        recoveryTimer_->stop();
        saveRecoveryDraftNow();
    }
}

void AppController::flushRecoveryDraftForTest() {
    if (recoveryTimer_ && recoveryTimer_->isActive()) {
        recoveryTimer_->stop();
    }
    saveRecoveryDraftNow();
}

bool AppController::recoverDraft() {
    if (!vault_.isOpen() || !documentStore_) return false;
    DocumentStoreSqlite::DocumentRecord rec;
    std::string err;
    if (!documentStore_->load("recovery-draft", &rec, &err)) {
        refreshRecoveryState();
        return false;
    }
    core::TextEncoding enc = core::TextEncoding::Utf8;
    core::TextCodec::fromName(rec.encoding, &enc);
    const int idx = session_.newDocument();
    session_.setActive(idx);
    session_.setActiveContent(rec.content);
    if (auto *rd = session_.at(idx)) rd->setRecoveredDraft(true);
    vaultDocumentId_.clear();
    workspaceFileId_.clear();
    resetTransientState();
    // Keep the sealed draft until the recovered document is saved or discarded,
    // so a crash before saving cannot lose the recovered content.
    if (recoveryTimer_) recoveryTimer_->stop();
    recoveredDraftActive_ = true;
    recoveryAvailable_ = false;
    recoveryName_.clear();
    recoveryPreview_.clear();
    emit recoveryChanged();
    setStatus(tr("Recovered encrypted draft: %1").arg(QString::fromStdString(rec.name)));
    emit documentChanged();
    emit tabsChanged();
    return true;
}

bool AppController::discardRecovery() {
    bool hasDraft = recoveryAvailable_;
    const bool pendingTimer = recoveryTimer_ && recoveryTimer_->isActive();
    if (!hasDraft && vault_.isOpen() && documentStore_) {
        DocumentStoreSqlite::DocumentRecord existing;
        hasDraft = documentStore_->load("recovery-draft", &existing, nullptr);
    }
    if (!hasDraft && !pendingTimer) return false;
    clearRecoveryDraft(true);
    setStatus(tr("Discarded recovery draft"));
    return true;
}

void AppController::newDocument() {
    flushPendingRecovery();
    vaultDocumentId_.clear();
    workspaceFileId_.clear();
    session_.newDocument();
    resetTransientState();
    setStatus(tr("New document"));
    emit documentChanged();
    emit tabsChanged();
}

void AppController::selectTab(int index) {
    flushPendingRecovery();
    if (!session_.setActive(index)) return;
    resetTransientState();
    emit documentChanged();
    emit tabsChanged();
}

bool AppController::isTabModified(int index) const {
    const auto *d = session_.at(index);
    return d && d->state() != core::DocumentState::Saved;
}

void AppController::closeTabWithDecision(int index, int decision) {
    // decision: 0 = save, 1 = discard, 2 = cancel
    if (index < 0 || index >= static_cast<int>(session_.count())) return;
    const bool wasActive = (index == session_.activeIndex());
    const bool wasRecovered = session_.at(index) && session_.at(index)->isRecoveredDraft();
    if (!isTabModified(index)) {
        session_.close(index);
    } else if (decision == 0) {
        const int prevActive = session_.activeIndex();
        session_.setActive(index);
        if (!saveDocument()) {
            // Save failed: keep the document open.
            session_.setActive(prevActive);
            return;
        }
        session_.setActive(index);
        session_.close(index);
    } else if (decision == 1) {
        session_.close(index);
    } else {
        return; // cancel
    }
    // The sealed recovery draft corresponds to the active document; only a
    // closed active tab invalidates it (Save already cleared it). Closing a
    // background tab must not discard the active tab's draft. While a sealed
    // recovered draft is open, only closing that recovered tab clears it.
    if (wasActive) {
        if (wasRecovered) {
            if (auto *d = session_.active()) d->setRecoveredDraft(false);
            clearRecoveryDraft(true);
        } else if (!recoveredDraftActive_) {
            clearRecoveryDraft(true);
        }
    }
    resetTransientState();
    setStatus(tr("Closed tab"));
    emit documentChanged();
    emit tabsChanged();
}

void AppController::resetTransientState() {
    const bool hadSearch = searchMatchStart_ != -1 || searchMatchLength_ != 0;
    const bool hadCursor = cursorLine_ != 1 || cursorColumn_ != 1;
    searchMatchStart_ = -1;
    searchMatchLength_ = 0;
    cursorLine_ = 1;
    cursorColumn_ = 1;
    if (hadSearch) emit searchMatchChanged();
    if (hadCursor) emit cursorChanged();
}

void AppController::closeTab(int index) {
    if (index < 0 || index >= static_cast<int>(session_.count())) return;
    if (isTabModified(index)) {
        setStatus(tr("Unsaved changes; choose Save, Discard, or Cancel"));
        return;
    }
    session_.close(index);
    resetTransientState();
    setStatus(tr("Closed tab"));
    emit documentChanged();
    emit tabsChanged();
}

bool AppController::goToLine(int lineNumber) {
    auto *doc = session_.active();
    if (!doc) return false;
    if (lineNumber < 1) {
        setStatus(tr("Line number must be at least 1"));
        return false;
    }
    const size_t offset = core::TextDocument::lineStartOffset(doc->content(), static_cast<size_t>(lineNumber));
    emit cursorMoveRequested(static_cast<int>(offset));
    setStatus(tr("Line %1").arg(lineNumber));
    return true;
}

void AppController::updateCursor(int offset) {
    notifyUserActivity();
    auto *doc = session_.active();
    if (!doc) return;
    size_t line = 1, col = 1;
    core::TextDocument::offsetToLineColumn(doc->content(),
        offset > 0 ? static_cast<size_t>(offset) : 0, &line, &col);
    if (cursorLine_ != static_cast<int>(line) || cursorColumn_ != static_cast<int>(col)) {
        cursorLine_ = static_cast<int>(line);
        cursorColumn_ = static_cast<int>(col);
        emit cursorChanged();
    }
}

bool AppController::findNext() {
    auto *doc = session_.active();
    if (!doc) return false;
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    core::SearchRange range;
    std::string err;
    size_t startPos = 0;
    if (searchMatchStart_ >= 0) {
        startPos = static_cast<size_t>(searchMatchStart_) + static_cast<size_t>(searchMatchLength_);
        if (startPos > doc->content().size()) startPos = 0;
    }
    bool ok = core::DocumentSearch::find(doc->content(), searchQuery_.toStdString(),
                                         opts, startPos, true, searchWrap_, &range, &err);
    if (!ok) {
        searchMatchStart_ = -1;
        searchMatchLength_ = 0;
        emit searchMatchChanged();
        setStatus(err.empty() ? tr("No match") : tr("Search error: %1").arg(QString::fromStdString(err)));
        return false;
    }
    searchMatchStart_ = static_cast<int>(range.start);
    searchMatchLength_ = static_cast<int>(range.length);
    emit searchMatchChanged();
    setStatus(tr("Match at %1").arg(static_cast<qulonglong>(range.start)));
    return true;
}

bool AppController::findPrevious() {
    auto *doc = session_.active();
    if (!doc) return false;
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    core::SearchRange range;
    std::string err;
    size_t startPos = doc->content().size();
    if (searchMatchStart_ >= 0) {
        startPos = static_cast<size_t>(searchMatchStart_);
    }
    bool ok = core::DocumentSearch::find(doc->content(), searchQuery_.toStdString(),
                                         opts, startPos, false, searchWrap_, &range, &err);
    if (!ok) {
        searchMatchStart_ = -1;
        searchMatchLength_ = 0;
        emit searchMatchChanged();
        setStatus(err.empty() ? tr("No match") : tr("Search error: %1").arg(QString::fromStdString(err)));
        return false;
    }
    searchMatchStart_ = static_cast<int>(range.start);
    searchMatchLength_ = static_cast<int>(range.length);
    emit searchMatchChanged();
    setStatus(tr("Match at %1").arg(static_cast<qulonglong>(range.start)));
    return true;
}

QVariantList AppController::findAllMatches() const {
    auto *doc = session_.active();
    if (!doc) return QVariantList();

    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    std::string err;
    auto matches = core::DocumentSearch::findAll(doc->content(), searchQuery_.toStdString(), opts, &err);

    QVariantList out;
    for (const auto &m : matches) {
        QVariantMap map;
        map["start"] = static_cast<qlonglong>(m.start);
        map["length"] = static_cast<qlonglong>(m.length);
        out.append(map);
    }
    return out;
}

int AppController::replaceAll() {
    auto *doc = session_.active();
    if (!doc) return 0;
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    std::string text = doc->content();
    std::string err;
    size_t n = core::DocumentSearch::replaceAll(&text, searchQuery_.toStdString(),
                                                replaceText_.toStdString(), opts, &err);
    if (!err.empty()) {
        setStatus(tr("Replace error: %1").arg(QString::fromStdString(err)));
        return 0;
    }
    if (n > 0) {
        session_.setActiveContent(text);
        searchMatchStart_ = -1;
        searchMatchLength_ = 0;
        emit searchMatchChanged();
        emit documentChanged();
        emit tabsChanged();
        scheduleRecoveryIfDirty();
    }
    setStatus(tr("Replaced %1 occurrence(s)").arg(static_cast<qulonglong>(n)));
    return static_cast<int>(n);
}

void AppController::addRecentFile(const QString &path, const QString &type) {
    recentFilesCache_.add(path.toStdString(), type.toStdString());
    std::string err;
    if (!saveRecentFiles(&err)) {
        qWarning() << "Failed to save recent files:" << QString::fromStdString(err);
    }
    emit recentFilesChanged();
}

void AppController::removeRecentFile(const QString &path) {
    recentFilesCache_.remove(path.toStdString());
    std::string err;
    if (!saveRecentFiles(&err)) {
        qWarning() << "Failed to save recent files:" << QString::fromStdString(err);
    }
    emit recentFilesChanged();
}

bool AppController::togglePinRecentFile(const QString &path) {
    for (const auto &f : recentFilesCache_.entries()) {
        if (f.path == path.toStdString()) {
            recentFilesCache_.setPinned(f.path, !f.pinned);
            std::string err;
            if (!saveRecentFiles(&err)) {
                qWarning() << "Failed to save recent files:" << QString::fromStdString(err);
            }
            emit recentFilesChanged();
            return true;
        }
    }
    return false;
}

void AppController::clearRecentFiles() {
    recentFilesCache_.clear();
    std::string err;
    if (!saveRecentFiles(&err)) {
        qWarning() << "Failed to save recent files:" << QString::fromStdString(err);
    }
    emit recentFilesChanged();
}

QVariantList AppController::fileCryptoPreflight(const QString &kind, const QString &inputPath,
                                                const QString &outputPath, bool overwriteApproved) const {
    // Returns the explicit-approval statement lines for the UI dialog.
    QVariantList lines;
    const QString k = kind.toLower();
    const bool encrypt = (k == "encrypt");
    const bool outExists = !outputPath.isEmpty() && infrastructure::FileStore::exists(outputPath.toStdString());
    lines.append(tr("Operation: %1").arg(encrypt ? tr("Encrypt") : tr("Decrypt")));
    lines.append(tr("Input file: %1").arg(inputPath));
    lines.append(tr("Output file: %1").arg(outputPath));
    lines.append(encrypt
        ? tr("Original file will remain on disk until you delete it.")
        : tr("Plaintext will be written to the output file on disk."));
    lines.append(encrypt
        ? tr("Existing output file will be overwritten: %1").arg(outExists ? tr("yes") : tr("no"))
        : tr("Existing output file will be overwritten: %1").arg(outExists ? tr("yes") : tr("no")));
    lines.append(overwriteApproved ? tr("Overwrite approval: granted") : tr("Overwrite approval: not granted"));
    return lines;
}

bool AppController::fileOpActive() const {
    return fileOpState_ && !fileOpState_->done.load();
}

double AppController::fileOpProgress() const {
    if (!fileOpState_) return 0.0;
    return static_cast<double>(fileOpState_->progressPercent.load()) / 100.0;
}

QString AppController::fileOpLabel() const {
    return fileOpState_ ? fileOpState_->label : QString();
}

void AppController::cancelFileOp() {
    if (fileOpState_) fileOpState_->cancel.store(true);
}

bool AppController::encryptFileToAsync(const QString &inputPath, const QString &outputPath,
                                       const QString &password, const QString &publicKeyPath,
                                       bool overwriteApproved) {
    if (fileOpActive()) {
        setStatus(tr("Another file operation is already running"));
        return false;
    }
    auto state = std::make_shared<FileOpState>();
    state->label = tr("Encrypting %1").arg(QFileInfo(inputPath).fileName());
    state->done.store(false);
    fileOpState_ = state;
    emit fileOpChanged();
    if (fileOpPollTimer_ && !fileOpPollTimer_->isActive()) fileOpPollTimer_->start();
    const std::string in = inputPath.toStdString(), out = outputPath.toStdString();
    std::string pw = password.toStdString();
    const std::string keyPath = publicKeyPath.toStdString();
    const bool hybrid = !publicKeyPath.isEmpty();
    std::thread([state, in, out, pw, keyPath, hybrid, overwriteApproved]() mutable {
        infrastructure::FileCryptoCallbacks cb;
        cb.progress = [state](uint64_t done, uint64_t total) {
            if (total > 0) state->progressPercent.store(static_cast<int>((done * 100) / total));
        };
        cb.cancelled = [state]() { return state->cancel.load(); };
        infrastructure::FileCryptoResult r;
        if (hybrid) {
            r = infrastructure::FileEncryption::encryptFileHybrid(in, out, pw, keyPath,
                                                                   overwriteApproved, cb);
        } else {
            r = infrastructure::FileEncryption::encryptFile(in, out, pw, overwriteApproved, cb);
        }
        wipeSecret(pw);
        state->success = r.ok;
        state->error = QString::fromStdString(r.error);
        state->outputBytes = r.outputBytes;
        state->done.store(true, std::memory_order_release);
    }).detach();
    setStatus(state->label);
    return true;
}

bool AppController::decryptFileToAsync(const QString &inputPath, const QString &outputPath,
                                       const QString &password, const QString &secretKeyPath,
                                       bool overwriteApproved) {
    if (fileOpActive()) {
        setStatus(tr("Another file operation is already running"));
        return false;
    }
    auto state = std::make_shared<FileOpState>();
    state->label = tr("Decrypting %1").arg(QFileInfo(inputPath).fileName());
    state->done.store(false);
    fileOpState_ = state;
    emit fileOpChanged();
    if (fileOpPollTimer_ && !fileOpPollTimer_->isActive()) fileOpPollTimer_->start();
    const std::string in = inputPath.toStdString(), out = outputPath.toStdString();
    std::string pw = password.toStdString();
    const std::string keyPath = secretKeyPath.toStdString();
    const bool hybrid = !secretKeyPath.isEmpty();
    std::thread([state, in, out, pw, keyPath, hybrid, overwriteApproved]() mutable {
        infrastructure::FileCryptoCallbacks cb;
        cb.progress = [state](uint64_t done, uint64_t total) {
            if (total > 0) state->progressPercent.store(static_cast<int>((done * 100) / total));
        };
        cb.cancelled = [state]() { return state->cancel.load(); };
        infrastructure::FileCryptoResult r;
        if (hybrid) {
            r = infrastructure::FileEncryption::decryptFileHybrid(in, out, pw, keyPath,
                                                                   overwriteApproved, cb);
        } else {
            r = infrastructure::FileEncryption::decryptFile(in, out, pw, overwriteApproved, cb);
        }
        wipeSecret(pw);
        state->success = r.ok;
        state->error = QString::fromStdString(r.error);
        state->outputBytes = r.outputBytes;
        state->done.store(true, std::memory_order_release);
    }).detach();
    setStatus(state->label);
    return true;
}

bool AppController::encryptFileTo(const QString &inputPath, const QString &outputPath,
                                  const QString &password, bool overwriteApproved) {
    std::string pwCopy = password.toStdString();
    auto r = infrastructure::FileEncryption::encryptFile(
        inputPath.toStdString(), outputPath.toStdString(), pwCopy, overwriteApproved);
    wipeSecret(pwCopy);
    if (!r.ok) {
        setStatus(tr("Encrypt failed: %1").arg(QString::fromStdString(r.error)));
        return false;
    }
    setStatus(tr("Encrypted %1 bytes to %2").arg(r.outputBytes).arg(outputPath));
    return true;
}

bool AppController::decryptFileTo(const QString &inputPath, const QString &outputPath,
                                  const QString &password, bool overwriteApproved) {
    std::string pwCopy = password.toStdString();
    auto r = infrastructure::FileEncryption::decryptFile(
        inputPath.toStdString(), outputPath.toStdString(), pwCopy, overwriteApproved);
    wipeSecret(pwCopy);
    if (!r.ok) {
        setStatus(tr("Decrypt failed: %1").arg(QString::fromStdString(r.error)));
        return false;
    }
    setStatus(tr("Decrypted %1 bytes to %2").arg(r.outputBytes).arg(outputPath));
    return true;
}

QVariantList AppController::smsEncryptToFragments(const QString &plaintext,
                                                 const QString &password) {
    QVariantList out;
    if (plaintext.isEmpty()) {
        setStatus(tr("SMS payload is empty"));
        return out;
    }
    if (password.isEmpty()) {
        setStatus(tr("SMS payload requires a password (BENC text container)"));
        return out;
    }
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        setStatus(tr("SMS payload encryption unavailable: %1")
                      .arg(QString::fromStdString(caps.detail)));
        return out;
    }
    std::string pwCopy = password.toStdString();
    auto enc = infrastructure::BencAdapter::encryptString(plaintext.toStdString(), pwCopy);
    wipeSecret(pwCopy);
    if (!enc.ok) {
        setStatus(tr("SMS payload encryption failed: %1")
                      .arg(QString::fromStdString(enc.error)));
        return out;
    }
    const std::string container(enc.ciphertext.begin(), enc.ciphertext.end());
    std::vector<std::string> fragments;
    std::string err;
    if (!core::SmsPayload::fragment(container, core::SmsPayload::kMaxSmsChars, &fragments, &err)) {
        setStatus(tr("SMS fragmentation failed: %1").arg(QString::fromStdString(err)));
        return out;
    }
    for (const auto &f : fragments) out.append(QString::fromStdString(f));
    setStatus(tr("Encrypted SMS payload: %1 fragment(s) of <=160 chars; confirm before sending")
                  .arg(out.size()));
    return out;
}

QString AppController::smsDecryptFragments(const QVariantList &fragments,
                                           const QString &password) {
    if (fragments.isEmpty()) {
        setStatus(tr("No SMS fragments to reassemble"));
        return {};
    }
    if (password.isEmpty()) {
        setStatus(tr("SMS payload requires a password"));
        return {};
    }
    std::vector<std::string> in;
    in.reserve(static_cast<size_t>(fragments.size()));
    for (const auto &v : fragments) in.push_back(v.toString().toStdString());
    auto r = core::SmsPayload::reassemble(in);
    if (!r.ok) {
        QString why = QString::fromStdString(r.error);
        if (r.missing) why += tr(" (missing fragments)");
        if (r.duplicate) why += tr(" (duplicate fragments)");
        if (r.corrupt) why += tr(" (corrupted fragments)");
        if (r.incomplete) why += tr(" (incomplete set)");
        setStatus(tr("SMS reassembly failed: %1").arg(why));
        return {};
    }
    std::string pwCopy = password.toStdString();
    auto dec = infrastructure::BencAdapter::decryptString(r.payload, pwCopy);
    wipeSecret(pwCopy);
    if (!dec.ok) {
        setStatus(tr("SMS payload decryption failed: %1")
                      .arg(QString::fromStdString(dec.error)));
        return {};
    }
    setStatus(tr("SMS payload decrypted"));
    return QString::fromStdString(std::string(dec.plaintext.begin(), dec.plaintext.end()));
}

bool AppController::generateMlkemKeyFiles(const QString &publicKeyPath,
                                          const QString &secretKeyPath, int paramSetBits) {
    auto caps = infrastructure::BencAdapter::capabilities();
    if (!caps.mlkemAvailable) {
        setStatus(tr("ML-KEM key generation unavailable: %1").arg(QString::fromStdString(caps.detail)));
        return false;
    }
    if (publicKeyPath.isEmpty() || secretKeyPath.isEmpty()) {
        setStatus(tr("Public and secret key output paths are required"));
        return false;
    }
    if (publicKeyPath == secretKeyPath) {
        setStatus(tr("Public and secret key paths must differ"));
        return false;
    }
    if (infrastructure::FileStore::exists(publicKeyPath.toStdString()) ||
        infrastructure::FileStore::exists(secretKeyPath.toStdString())) {
        setStatus(tr("Key output path already exists; refusing to overwrite"));
        return false;
    }
    infrastructure::MlkemParamSet ps = infrastructure::MlkemParamSet::K768;
    if (paramSetBits == 512) ps = infrastructure::MlkemParamSet::K512;
    else if (paramSetBits == 1024) ps = infrastructure::MlkemParamSet::K1024;
    else if (paramSetBits != 768) {
        setStatus(tr("Unsupported ML-KEM parameter set (use 512, 768 or 1024)"));
        return false;
    }
    auto kp = infrastructure::BencAdapter::mlkemGenerateKeyPair(ps);
    if (!kp.ok) {
        setStatus(tr("ML-KEM key generation failed: %1").arg(QString::fromStdString(kp.error)));
        return false;
    }
    const std::string pubText = infrastructure::BencAdapter::encodeMlkemKey(kp.publicKey);
    std::string secText = infrastructure::BencAdapter::encodeMlkemKey(kp.secretKey);
    std::string err;
    const bool pubOk = core::writeFileAtomic(publicKeyPath.toStdString(), pubText, &err);
    const bool secOk = pubOk && core::writeFileAtomic(secretKeyPath.toStdString(), secText, &err);
    {
        volatile char *p = secText.data();
        for (size_t i = 0; i < secText.size(); ++i) p[i] = 0;
        secText.clear();
        volatile uint8_t *kpPtr = kp.secretKey.data();
        for (size_t i = 0; i < kp.secretKey.size(); ++i) kpPtr[i] = 0;
    }
    if (!pubOk) {
        setStatus(tr("Cannot write public key: %1").arg(QString::fromStdString(err)));
        return false;
    }
    if (!secOk) {
        std::error_code ec;
        std::filesystem::remove(publicKeyPath.toStdString(), ec);
        setStatus(tr("Cannot write secret key: %1").arg(QString::fromStdString(err)));
        return false;
    }
    setStatus(tr("Generated ML-KEM-%1 key pair: %2, %3")
                  .arg(paramSetBits).arg(publicKeyPath, secretKeyPath));
    return true;
}

bool AppController::encryptFileHybridTo(const QString &inputPath, const QString &outputPath,
                                        const QString &password, const QString &publicKeyPath,
                                        bool overwriteApproved) {
    std::string pwCopy = password.toStdString();
    auto r = infrastructure::FileEncryption::encryptFileHybrid(
        inputPath.toStdString(), outputPath.toStdString(), pwCopy,
        publicKeyPath.toStdString(), overwriteApproved);
    wipeSecret(pwCopy);
    if (!r.ok) {
        setStatus(tr("Encrypt failed: %1").arg(QString::fromStdString(r.error)));
        return false;
    }
    setStatus(tr("Encrypted %1 bytes to %2 (password + ML-KEM)").arg(r.outputBytes).arg(outputPath));
    return true;
}

bool AppController::decryptFileHybridTo(const QString &inputPath, const QString &outputPath,
                                        const QString &password, const QString &secretKeyPath,
                                        bool overwriteApproved) {
    std::string pwCopy = password.toStdString();
    auto r = infrastructure::FileEncryption::decryptFileHybrid(
        inputPath.toStdString(), outputPath.toStdString(), pwCopy,
        secretKeyPath.toStdString(), overwriteApproved);
    wipeSecret(pwCopy);
    if (!r.ok) {
        setStatus(tr("Decrypt failed: %1").arg(QString::fromStdString(r.error)));
        return false;
    }
    setStatus(tr("Decrypted %1 bytes to %2").arg(r.outputBytes).arg(outputPath));
    return true;
}

namespace {

core::SortKey sortKeyFromString(const std::string &key) {
    if (key == "modified") return core::SortKey::Modified;
    if (key == "size") return core::SortKey::Size;
    if (key == "type") return core::SortKey::Type;
    return core::SortKey::Name;
}

QVariantMap workspaceNodeToMap(const core::WorkspaceNode &n) {
    QVariantMap m;
    m["id"] = QString::fromStdString(n.id);
    m["name"] = QString::fromStdString(n.name);
    m["isFolder"] = n.type == core::NodeType::Folder;
    m["size"] = static_cast<qulonglong>(n.size);
    m["modified"] = static_cast<qlonglong>(n.modified);
    m["encrypted"] = n.encrypted;
    return m;
}

} // namespace

QVariantList AppController::workspaceItems() const {
    QVariantList out;
    if (!workspaceSearchQuery_.trimmed().isEmpty()) {
        for (const auto &n : workspace_.search(workspaceSearchQuery_.trimmed().toStdString())) {
            out.append(workspaceNodeToMap(n));
        }
        return out;
    }
    const auto key = sortKeyFromString(workspaceSortKey_);
    for (const auto &n : workspace_.list(workspaceFolderId_, key, workspaceSortAscending_)) {
        out.append(workspaceNodeToMap(n));
    }
    return out;
}

QVariantList AppController::workspaceBreadcrumb() const {
    QVariantList out;
    std::vector<core::WorkspaceNode> chain;
    std::string cur = workspaceFolderId_;
    size_t guard = 0;
    while (!cur.empty() && guard++ < core::WorkspaceModel::kMaxDepth + 2) {
        const auto *n = workspace_.node(cur);
        if (!n) break;
        chain.push_back(*n);
        if (!n->parentId.empty()) cur = n->parentId;
        else break;
    }
    std::reverse(chain.begin(), chain.end());
    for (const auto &n : chain) {
        QVariantMap m;
        m["id"] = QString::fromStdString(n.id);
        m["name"] = n.name.empty() ? tr("Workspace") : QString::fromStdString(n.name);
        out.append(m);
    }
    return out;
}

void AppController::workspaceOpenFolder(const QString &id) {
    const auto *n = workspace_.node(id.toStdString());
    if (!n || n->type != core::NodeType::Folder) {
        workspaceError_ = tr("Not a folder");
        emit workspaceChanged();
        return;
    }
    workspaceFolderId_ = n->id;
    workspaceError_.clear();
    emit workspaceChanged();
}

bool AppController::workspaceUp() {
    const auto *n = workspace_.node(workspaceFolderId_);
    if (!n || n->parentId.empty()) return false;
    workspaceFolderId_ = n->parentId;
    workspaceError_.clear();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceCreateFolder(const QString &name) {
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto id = workspace_.createFolder(workspaceFolderId_, name.toStdString(), &err);
    if (id.empty()) {
        workspaceError_ = QString::fromStdString(err.empty() ? "failed to create folder" : err);
        emit workspaceChanged();
        return false;
    }
    if (!saveWorkspaceWithRollback(prevNodes, prevImage, haveImage)) return false;
    workspaceError_.clear();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceCreateFile(const QString &name, double sizeBytes) {
    if (sizeBytes < 0) {
        workspaceError_ = tr("File size must not be negative");
        emit workspaceChanged();
        return false;
    }
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    // Unencrypted content storage is not integrated yet; files are recorded as not encrypted.
    const auto id = workspace_.createFile(workspaceFolderId_, name.toStdString(),
                                          static_cast<uint64_t>(sizeBytes), 0, false, &err);
    if (id.empty()) {
        workspaceError_ = QString::fromStdString(err.empty() ? "failed to create file" : err);
        emit workspaceChanged();
        return false;
    }
    if (!saveWorkspaceWithRollback(prevNodes, prevImage, haveImage)) return false;
    workspaceError_.clear();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceRename(const QString &id, const QString &newName) {
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    if (!workspace_.rename(id.toStdString(), newName.toStdString(), &err)) {
        workspaceError_ = QString::fromStdString(err.empty() ? "rename failed" : err);
        emit workspaceChanged();
        return false;
    }
    if (!saveWorkspaceWithRollback(prevNodes, prevImage, haveImage)) return false;
    workspaceError_.clear();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceIsFile(const QString &id) const {
    const auto *n = workspace_.node(id.toStdString());
    return n && n->type == core::NodeType::File;
}

bool AppController::workspaceImportFile(const QString &name, const QString &sourcePath) {
    if (!vault_.isOpen() || !workspaceStore_) {
        workspaceError_ = tr("Vault is locked");
        emit workspaceChanged();
        return false;
    }
    constexpr unsigned long long kMaxFileBytes = 16ull * 1024 * 1024;
    const std::string src = sourcePath.toStdString();
    if (infrastructure::FileStore::sizeBytes(src) > kMaxFileBytes) {
        workspaceError_ = tr("File too large for vault import (max 16 MiB)");
        emit workspaceChanged();
        return false;
    }
    std::string content, err;
    if (!infrastructure::FileStore::readText(src, &content, &err)) {
        workspaceError_ = tr("Import failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    const std::string id = workspace_.createFile(workspaceFolderId_, name.toStdString(),
                                                 content.size(), 0, true, &err);
    if (id.empty()) {
        workspaceError_ = QString::fromStdString(err.empty() ? "failed to create file" : err);
        emit workspaceChanged();
        return false;
    }
    // Metadata + sealed content are written in one SQLite transaction, then the
    // encrypted vault snapshot is persisted atomically (temp file + rename).
    std::string sealed;
    bool saved = vault_.seal(content, &sealed, &err) &&
                 workspaceStore_->saveWithContent(workspace_, id, sealed, &err) &&
                 vault_.persist(&err);
    if (!saved) {
        // Roll back: remove model node and any committed in-memory DB rows so the
        // store remains consistent with the last durably persisted snapshot.
        workspace_.remove(id);
        workspaceStore_->removeWithContent(workspace_, {id}, nullptr);
        workspaceError_ = tr("Encrypted content store failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    workspaceError_.clear();
    setStatus(tr("Imported encrypted file: %1").arg(name));
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceOpenFile(const QString &id) {
    if (!vault_.isOpen() || !workspaceStore_) {
        workspaceError_ = tr("Vault is locked");
        emit workspaceChanged();
        return false;
    }
    const auto *n = workspace_.node(id.toStdString());
    if (!n || n->type != core::NodeType::File) {
        workspaceError_ = tr("Not a file");
        emit workspaceChanged();
        return false;
    }
    std::string sealed, content, err;
    if (!workspaceStore_->loadContent(n->id, &sealed, &err)) {
        workspaceError_ = tr("Open failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    if (!vault_.unseal(sealed, &content, &err)) {
        workspaceError_ = tr("Decryption failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    if (!content.empty() && (content[0] == '{' && content.find("\rtf") != std::string::npos)) {
        // leave as plain text for now; RTF files are stored as text
    }
    session_.openVaultDocument(n->id, n->name, content, core::TextEncoding::Utf8,
                               core::LineEnding::LF);
    workspaceFileId_ = QString::fromStdString(n->id);
    vaultDocumentId_.clear();
    resetTransientState();
    workspaceError_.clear();
    setStatus(tr("Opened encrypted file: %1").arg(QString::fromStdString(n->name)));
    emit documentChanged();
    emit tabsChanged();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceSaveFile() {
    if (!vault_.isOpen() || !workspaceStore_) {
        workspaceError_ = tr("Vault is locked");
        emit workspaceChanged();
        return false;
    }
    if (workspaceFileId_.isEmpty()) {
        workspaceError_ = tr("No workspace file is open");
        emit workspaceChanged();
        return false;
    }
    auto *doc = session_.active();
    if (!doc) return false;
    std::string sealed, err;
    if (!vault_.seal(doc->content(), &sealed, &err)) {
        workspaceError_ = tr("Save failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    const auto *node = workspace_.node(workspaceFileId_.toStdString());
    const uint64_t prevSize = node ? node->size : 0;
    std::string prevSealed;
    const bool hadPrev = workspaceStore_->loadContent(workspaceFileId_.toStdString(), &prevSealed, nullptr);
    std::string prevImage;
    const bool haveImage = vault_.captureImage(&prevImage, nullptr);
    workspace_.setFileSize(workspaceFileId_.toStdString(), doc->content().size());
    if (!workspaceStore_->saveWithContent(workspace_, workspaceFileId_.toStdString(), sealed, &err) ||
        !vault_.persist(&err)) {
        // Restore the previous sealed content and size so the store matches the
        // last durable snapshot (failed save keeps old content). The captured
        // vault image rolls back every in-memory row changed by this save; the
        // compensating rewrite covers the case where capture was unavailable.
        workspace_.setFileSize(workspaceFileId_.toStdString(), prevSize);
        if (haveImage) {
            vault_.restoreImage(prevImage, nullptr);
        } else if (hadPrev) {
            workspaceStore_->saveWithContent(workspace_, workspaceFileId_.toStdString(), prevSealed, nullptr);
        }
        workspaceError_ = tr("Save failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    doc->markSaved();
    maybeClearRecoveryForSavedDoc();
    workspaceError_.clear();
    setStatus(tr("Saved encrypted file"));
    emit documentChanged();
    emit tabsChanged();
    emit workspaceChanged();
    return true;
}

bool AppController::workspaceMove(const QString &id, const QString &targetFolderId) {
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    if (!workspace_.move(id.toStdString(), targetFolderId.toStdString(), &err)) {
        workspaceError_ = QString::fromStdString(err.empty() ? "move failed" : err);
        emit workspaceChanged();
        return false;
    }
    if (!saveWorkspaceWithRollback(prevNodes, prevImage, haveImage)) return false;
    workspaceError_.clear();
    emit workspaceChanged();
    return true;
}

QString AppController::workspaceCopy(const QString &id, const QString &targetFolderId) {
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    std::string err;
    const auto copyId = workspace_.copy(id.toStdString(), targetFolderId.toStdString(), &err);
    if (copyId.empty()) {
        workspaceError_ = QString::fromStdString(err.empty() ? "copy failed" : err);
        emit workspaceChanged();
        return {};
    }
    if (!saveWorkspaceWithRollback(prevNodes, prevImage, haveImage)) return {};
    workspaceError_.clear();
    emit workspaceChanged();
    return QString::fromStdString(copyId);
}

QVariantList AppController::workspaceFolders() const {
    QVariantList out;
    const auto *root = workspace_.root();
    if (!root) return out;
    QVariantMap rootMap;
    rootMap["id"] = QString::fromStdString(root->id);
    rootMap["name"] = tr("Workspace (root)");
    out.append(rootMap);
    std::vector<std::string> stack{root->id};
    while (!stack.empty()) {
        const std::string cur = stack.back();
        stack.pop_back();
        for (const auto &n : workspace_.list(cur, core::SortKey::Name, true)) {
            if (n.type != core::NodeType::Folder) continue;
            QVariantMap m;
            m["id"] = QString::fromStdString(n.id);
            m["name"] = QString::fromStdString(n.name);
            out.append(m);
            stack.push_back(n.id);
        }
    }
    return out;
}

bool AppController::workspaceDelete(const QString &id) {
    if (id.toStdString() == workspaceFolderId_) {
        workspaceError_ = tr("Cannot delete the open folder");
        emit workspaceChanged();
        return false;
    }
    // Collect file ids in the deleted subtree so their sealed content rows are removed.
    std::vector<std::string> contentIds;
    {
        const std::string rootId = id.toStdString();
        std::vector<std::string> stack{rootId};
        while (!stack.empty()) {
            const std::string cur = stack.back();
            stack.pop_back();
            const auto *n = workspace_.node(cur);
            if (n && n->type == core::NodeType::File) contentIds.push_back(cur);
            for (const auto &c : workspace_.childrenIds(cur)) stack.push_back(c);
        }
    }
    std::string err;
    // Capture pre-operation state for rollback when persistence fails after the
    // model node was already removed (content rows cannot be compensated row-wise).
    const std::vector<core::WorkspaceNode> prevNodes = workspace_.snapshot();
    std::string prevImage;
    const bool haveImage = vault_.isOpen() && vault_.captureImage(&prevImage, nullptr);
    if (!workspace_.remove(id.toStdString(), &err)) {
        workspaceError_ = QString::fromStdString(err.empty() ? "delete failed" : err);
        emit workspaceChanged();
        return false;
    }
    workspaceError_.clear();
    bool persisted = true;
    if (workspaceStore_) {
        std::string saveErr;
        persisted = workspaceStore_->removeWithContent(workspace_, contentIds, &saveErr) &&
                    vault_.persist(&saveErr);
        if (!persisted) err = saveErr;
    }
    if (!persisted) {
        // Roll back the model and the in-memory vault to the pre-operation state
        // so they match the last durable snapshot; the delete is not durable.
        workspace_.restore(prevNodes, nullptr);
        if (haveImage) vault_.restoreImage(prevImage, nullptr);
        workspaceError_ = tr("Workspace persist failed: %1").arg(QString::fromStdString(err));
        emit workspaceChanged();
        return false;
    }
    emit workspaceChanged();
    return true;
}

void AppController::setWorkspaceSearchQuery(const QString &q) {
    if (workspaceSearchQuery_ == q) return;
    workspaceSearchQuery_ = q;
    emit workspaceChanged();
}

void AppController::workspaceSetSort(const QString &key, bool ascending) {
    workspaceSortKey_ = key.toLower().toStdString();
    workspaceSortAscending_ = ascending;
    emit workspaceChanged();
}

QVariantList AppController::searchRecentFiles(const QString &query) {
    QVariantList out;
    for (const auto &f : recentFilesCache_.search(query.toStdString())) {
        QVariantMap m;
        m["path"] = QString::fromStdString(f.path);
        m["type"] = QString::fromStdString(f.type);
        m["pinned"] = f.pinned;
        out.append(m);
    }
    return out;
}
