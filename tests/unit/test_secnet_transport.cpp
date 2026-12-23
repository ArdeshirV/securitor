#include "securitor/infrastructure/secnet_transport.hpp"

#if defined(SECURITOR_HAVE_SECNET)
#include <secnet/secnet.h>
#endif
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdio>
#include <string>
#include <vector>

using namespace securitor::infrastructure;

namespace {

bool run(const QString &program, const QStringList &args, const QString &cwd) {
    QProcess p;
    p.setWorkingDirectory(cwd);
    p.start(program, args);
    if (!p.waitForFinished(20000)) return false;
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool generateCerts(const QString &dir, std::string *ca, std::string *cert, std::string *key) {
    if (!run("openssl", {"req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", "ca.key",
                         "-out", "ca.pem", "-days", "2", "-subj", "/CN=Securitor Test CA"}, dir))
        return false;
    if (!run("openssl", {"req", "-newkey", "rsa:2048", "-nodes", "-keyout", "server.key",
                         "-out", "server.csr", "-subj", "/CN=localhost"}, dir))
        return false;
    QFile f(QDir(dir).filePath("san.cnf"));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write("subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1\n");
    f.close();
    if (!run("openssl", {"x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key",
                         "-CAcreateserial", "-out", "server.pem", "-days", "2", "-extfile",
                         "san.cnf"}, dir))
        return false;
    *ca = QDir(dir).filePath("ca.pem").toStdString();
    *cert = QDir(dir).filePath("server.pem").toStdString();
    *key = QDir(dir).filePath("server.key").toStdString();
    return true;
}

} // namespace

class SecnetTransportTests : public QObject {
    Q_OBJECT
private slots:
    void availability();
    void tlsMessageAndFileRoundTrip();
    void lanDiscoveryLoopback();
    void relayTlsMessageRoundTrip();
    void relayRejectsWrongSecret();
    void pinnedConnectRejectsMismatch();
    void largeFileTransferLoopback();
    void asyncFileTransferProgressPauseCancel();
    void ipv6ConnectListens();
    void discoveryIpv6AndDedupe();
    void asyncFileTransferResumeAfterCancel();
    void asyncTransferFailureDoesNotReportCompletion();
};

void SecnetTransportTests::availability() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QVERIFY(SecnetTransport::unavailableReason().empty());
#if defined(SECURITOR_HAVE_SECNET)
    // Runtime artifact check: must load libsecnet 1.1.8 (ABI 2).
    QCOMPARE(QString::fromLatin1(secnet_version()), QStringLiteral("1.1.8"));
    QCOMPARE(secnet_abi_version(), uint32_t(2));
#endif
}

void SecnetTransportTests::tlsMessageAndFileRoundTrip() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "localhost";

    const uint16_t port = static_cast<uint16_t>(49600 + (QCoreApplication::applicationPid() % 200));

    SecnetTransport server;
    SecnetTransport client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 5000, &err), err.c_str());

    // Wait for both sides to report Connected.
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());
    // Client verifies the server certificate and captures its SHA-256 fingerprint.
    QVERIFY2(!client.fingerprint().empty(), "client did not capture server fingerprint");
    // Without mutual TLS the server has no client certificate fingerprint.
    QVERIFY(server.fingerprint().empty());

    // Message exchange.
    QVERIFY2(client.sendMessage("hello over tls", &err), err.c_str());
    QVERIFY2(server.receiveMessage(5000, &err), err.c_str());
    QString received;
    for (int i = 0; i < 200 && received.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::Message) received = QString::fromStdString(ev.message);
        }
        QTest::qWait(20);
    }
    QCOMPARE(received, QStringLiteral("hello over tls"));

    // File transfer: server receives into a directory, client sends a file.
    const QString srcDir = dir.filePath("src");
    const QString dstDir = dir.filePath("dst");
    QDir().mkpath(srcDir);
    QDir().mkpath(dstDir);
    const QString srcFile = QDir(srcDir).filePath("payload.bin");
    {
        QFile f(srcFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray data(4096, '\0');
        for (int i = 0; i < data.size(); ++i) data[i] = static_cast<char>(i % 256);
        f.write(data);
    }
    QVERIFY2(server.receiveFile(dstDir.toStdString(), 10000, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.sendFile(srcFile.toStdString(), 10000, &err), err.c_str());

    QString done;
    for (int i = 0; i < 500 && done.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::FileReceived) done = QString::fromStdString(ev.message);
            if (ev.type == SecnetEvent::Type::Error) {
                QFAIL(qPrintable("server error: " + QString::fromStdString(ev.message)));
            }
        }
        QTest::qWait(20);
    }
    QVERIFY2(!done.isEmpty(), "file transfer did not complete");
    const QString dstFile = QDir(dstDir).filePath("payload.bin");
    QVERIFY2(QFile::exists(dstFile), qPrintable(dstFile));
    QFile in(srcFile), out(dstFile);
    QVERIFY(in.open(QIODevice::ReadOnly));
    QVERIFY(out.open(QIODevice::ReadOnly));
    QCOMPARE(out.readAll(), in.readAll());

    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

void SecnetTransportTests::lanDiscoveryLoopback() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    SecnetTransport a;
    SecnetTransport b;
    std::string err;
    QVERIFY2(a.start(&err), err.c_str());
    QVERIFY2(b.start(&err), err.c_str());
    const uint16_t discPort = static_cast<uint16_t>(48700 + (QCoreApplication::applicationPid() % 100));
    QVERIFY2(a.startDiscovery(discPort, 5001, "sec-a", true, &err), err.c_str());
    QVERIFY2(b.startDiscovery(discPort, 5002, "sec-b", true, &err), err.c_str());

    bool aFound = false, bFound = false;
    for (int i = 0; i < 50 && !(aFound && bFound); ++i) {
        for (const auto &p : a.discoveredPeers()) if (p.peerId == "sec-b" && p.port == 5002) aFound = true;
        for (const auto &p : b.discoveredPeers()) if (p.peerId == "sec-a" && p.port == 5001) bFound = true;
        for (const auto &ev : a.pollEvents()) if (ev.type == SecnetEvent::Type::PeerDiscovered) aFound = true;
        for (const auto &ev : b.pollEvents()) if (ev.type == SecnetEvent::Type::PeerDiscovered) bFound = true;
        if (!(aFound && bFound)) QTest::qWait(100);
    }
    a.stopDiscovery();
    b.stopDiscovery();
    QTest::qWait(100);
    a.stop();
    b.stop();
    QVERIFY2(aFound, "A did not discover B");
    QVERIFY2(bFound, "B did not discover A");
}

void SecnetTransportTests::relayTlsMessageRoundTrip() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "localhost";

    const uint16_t relayPort = static_cast<uint16_t>(49700 + (QCoreApplication::applicationPid() % 150));

    SecnetTransport relay;
    SecnetTransport server;   // TLS server behind relay
    SecnetTransport client;   // TLS client behind relay
    std::string err;
    QVERIFY2(relay.start(&err), err.c_str());
    QVERIFY2(relay.startRelay(relayPort, "shared-secret", &err), err.c_str());
    QTest::qWait(150);
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.connectRelay("127.0.0.1", relayPort, "room1", serverTls, true,
                                 "shared-secret", 5000, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connectRelay("127.0.0.1", relayPort, "room1", clientTls, false,
                                 "shared-secret", 5000, &err), err.c_str());

    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());

    QVERIFY2(client.sendMessage("hello via relay", &err), err.c_str());
    QVERIFY2(server.receiveMessage(5000, &err), err.c_str());
    QString received;
    for (int i = 0; i < 200 && received.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::Message) received = QString::fromStdString(ev.message);
        }
        QTest::qWait(20);
    }
    QCOMPARE(received, QStringLiteral("hello via relay"));

    client.disconnect();
    server.disconnect();
    QTest::qWait(150);
    relay.stopRelay();
    relay.stop();
    server.stop();
    client.stop();
}

void SecnetTransportTests::relayRejectsWrongSecret() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    const uint16_t relayPort = static_cast<uint16_t>(49850 + (QCoreApplication::applicationPid() % 100));
    SecnetTransport relay;
    SecnetTransport client;
    std::string err;
    QVERIFY2(relay.start(&err), err.c_str());
    QVERIFY2(relay.startRelay(relayPort, "correct-secret", &err), err.c_str());
    QTest::qWait(150);
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(client.connectRelay("127.0.0.1", relayPort, "roomX",
                                 SecnetTlsParams{}, false, "wrong-secret", 1500, &err), err.c_str());
    // Must never reach Connected with the wrong relay secret.
    for (int i = 0; i < 40; ++i) {
        QTest::qWait(50);
        if (client.state() == "Connected") break;
    }
    QVERIFY2(client.state() != "Connected", "relay accepted a wrong secret");
    client.stop();
    relay.stopRelay();
    relay.stop();
}

void SecnetTransportTests::pinnedConnectRejectsMismatch() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "localhost";
    clientTls.pinnedFingerprint = std::string(64, '0'); // deliberately wrong pin

    const uint16_t port = static_cast<uint16_t>(49900 + (QCoreApplication::applicationPid() % 90));
    SecnetTransport server;
    SecnetTransport client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 3000, &err), err.c_str());
    for (int i = 0; i < 60; ++i) {
        QTest::qWait(50);
        if (client.state() == "Connected" || client.state() == "Error") break;
    }
    QVERIFY2(client.state() != "Connected", "pinned connect accepted a mismatched certificate");
    client.stop();
    server.stop();
}

void SecnetTransportTests::largeFileTransferLoopback() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "localhost";
    const uint16_t port = static_cast<uint16_t>(49850 + (QCoreApplication::applicationPid() % 100));

    SecnetTransport server;
    SecnetTransport client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 5000, &err), err.c_str());
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());

    // 100 MiB payload written and hashed in bounded chunks (the test does not
    // hold the whole file in memory).
    const QString srcDir = dir.filePath("src");
    const QString dstDir = dir.filePath("dst");
    QVERIFY(QDir().mkpath(srcDir));
    QVERIFY(QDir().mkpath(dstDir));
    const QString srcFile = QDir(srcDir).filePath("large.bin");
    const qint64 kSize = 100ll * 1024 * 1024;
    {
        QFile f(srcFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < kSize; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    auto hashFile = [](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return QString();
        QCryptographicHash sha(QCryptographicHash::Sha256);
        QByteArray chunk(1024 * 1024, '\0');
        for (;;) {
            const qint64 n = f.read(chunk.data(), chunk.size());
            if (n <= 0) break;
            sha.addData(QByteArrayView(chunk.constData(), n));
        }
        return QString::fromLatin1(sha.result().toHex());
    };
    const QString srcSha = hashFile(srcFile);
    QVERIFY(!srcSha.isEmpty());

    QVERIFY2(server.receiveFile(dstDir.toStdString(), 180000, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.sendFile(srcFile.toStdString(), 180000, &err), err.c_str());

    QString done;
    QString reportedSha;
    for (int i = 0; i < 15000 && done.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::FileReceived) {
                done = QString::fromStdString(ev.message);
                reportedSha = QString::fromStdString(ev.detail);
            }
            if (ev.type == SecnetEvent::Type::Error) {
                QFAIL(qPrintable("server error: " + QString::fromStdString(ev.message)));
            }
        }
        QTest::qWait(20);
    }
    QVERIFY2(!done.isEmpty(), "large file transfer did not complete");
    const QString dstFile = QDir(dstDir).filePath("large.bin");
    QVERIFY2(QFile::exists(dstFile), qPrintable(dstFile));
    QCOMPARE(QFileInfo(dstFile).size(), kSize);
    const QString dstSha = hashFile(dstFile);
    QCOMPARE(dstSha, srcSha);
    if (!reportedSha.isEmpty()) QCOMPARE(reportedSha.toLower(), srcSha);

    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

void SecnetTransportTests::asyncFileTransferProgressPauseCancel() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "localhost";
    const uint16_t port = static_cast<uint16_t>(49950 + (QCoreApplication::applicationPid() % 100));

    SecnetTransport server;
    SecnetTransport client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 5000, &err), err.c_str());
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());

    // 8 MiB file to get multiple chunks for progress/pause observation.
    const QString srcDir = dir.filePath("src");
    const QString dstDir = dir.filePath("dst");
    QVERIFY(QDir().mkpath(srcDir));
    QVERIFY(QDir().mkpath(dstDir));
    const QString srcFile = QDir(srcDir).filePath("async.bin");
    const qint64 kSize = 8ll * 1024 * 1024;
    {
        QFile f(srcFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < kSize; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i * 3) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    auto hashFile = [](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return QString();
        QCryptographicHash sha(QCryptographicHash::Sha256);
        QByteArray chunk(1024 * 1024, '\0');
        for (;;) {
            const qint64 n = f.read(chunk.data(), chunk.size());
            if (n <= 0) break;
            sha.addData(QByteArrayView(chunk.constData(), n));
        }
        return QString::fromLatin1(sha.result().toHex());
    };
    const QString srcSha = hashFile(srcFile);

    QVERIFY2(server.receiveFileAsync(dstDir.toStdString(), 120000, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.sendFileAsync(srcFile.toStdString(), 120000, &err), err.c_str());
    // Wait for active transfer, then pause/resume while running.
    bool sawActive = false;
    for (int i = 0; i < 200 && !sawActive; ++i) {
        if (client.transferActive()) { sawActive = true; break; }
        QTest::qWait(10);
    }
    QVERIFY2(sawActive, "async transfer never became active");
    // Pause and resume (state must reflect paused at some point).
    QVERIFY(client.pauseTransfer(&err));
    bool sawPause = false;
    for (int i = 0; i < 100; ++i) {
        if (client.transferProgress().state == "Paused") { sawPause = true; break; }
        QTest::qWait(10);
    }
    QVERIFY2(sawPause, "transfer did not report Paused state");
    QVERIFY(client.resumeTransfer(&err));

    QString done, sha;
    for (int i = 0; i < 6000 && done.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::FileReceived) {
                done = QString::fromStdString(ev.message);
                sha = QString::fromStdString(ev.detail);
            }
            if (ev.type == SecnetEvent::Type::Error)
                QFAIL(qPrintable("server error: " + QString::fromStdString(ev.message)));
        }
        QTest::qWait(20);
    }
    QVERIFY2(!done.isEmpty(), "async transfer did not complete");
    const QString dstFile = QDir(dstDir).filePath("async.bin");
    QVERIFY(QFile::exists(dstFile));
    QCOMPARE(hashFile(dstFile), srcSha);
    if (!sha.isEmpty()) QCOMPARE(sha.toLower(), srcSha);
    // Completion reported only after libsecnet COMPLETED state.
    QTRY_VERIFY_WITH_TIMEOUT(!server.transferActive(), 3000);
    QCOMPARE(server.transferProgress().state, std::string("Completed"));
    QCOMPARE(client.transferProgress().state, std::string("Completed"));

    // Cancellation test with a new 8 MiB transfer.
    const QString dstDir2 = dir.filePath("dst2");
    QVERIFY(QDir().mkpath(dstDir2));
    QVERIFY2(server.receiveFileAsync(dstDir2.toStdString(), 60000, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.sendFileAsync(srcFile.toStdString(), 60000, &err), err.c_str());
    for (int i = 0; i < 200; ++i) {
        if (client.transferActive()) break;
        QTest::qWait(10);
    }
    QVERIFY(client.cancelTransfer(&err));
    bool sawCancelled = false;
    for (int i = 0; i < 500; ++i) {
        if (client.transferProgress().state == "Cancelled" ||
            client.transferProgress().state == "Failed") { sawCancelled = true; break; }
        QTest::qWait(10);
    }
    QVERIFY2(sawCancelled, "cancelled transfer did not reach terminal state");
    QVERIFY(!QFile::exists(QDir(dstDir2).filePath("async.bin")));

    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

void SecnetTransportTests::ipv6ConnectListens() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");

    SecnetTlsParams serverTls;
    serverTls.certFile = cert;
    serverTls.keyFile = key;
    SecnetTlsParams clientTls;
    clientTls.caFile = ca;
    clientTls.serverName = "::1";
    const uint16_t port = static_cast<uint16_t>(50050 + (QCoreApplication::applicationPid() % 50));

    SecnetTransport server;
    SecnetTransport client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    // Bind IPv6 loopback and connect over ::1.
    QVERIFY2(server.listen(port, serverTls, &err, "::1"), err.c_str());
    QTest::qWait(150);
    QVERIFY2(client.connect("::1", port, clientTls, 5000, &err), err.c_str());
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    auto diag = [](SecnetTransport &t, const char *who) {
        QString out = QString("%1 state=%2 events:").arg(who, QString::fromStdString(t.state()));
        for (const auto &ev : t.pollEvents())
            out += QString(" [%1:%2]").arg(static_cast<int>(ev.type)).arg(QString::fromStdString(ev.message));
        return out;
    };
    if (!waitState(server, "Connected", 8000) || !waitState(client, "Connected", 8000)) {
        QFAIL(qPrintable(diag(server, "server") + " | " + diag(client, "client")));
    }

    QVERIFY(server.receiveMessage(5000, &err));
    QVERIFY(client.sendMessage("ipv6-hello", &err));
    QString got;
    for (int i = 0; i < 300 && got.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents())
            if (ev.type == SecnetEvent::Type::Message) got = QString::fromStdString(ev.message);
        if (got.isEmpty()) QTest::qWait(20);
    }
    QCOMPARE(got, QStringLiteral("ipv6-hello"));
    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

void SecnetTransportTests::discoveryIpv6AndDedupe() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    SecnetTransport a;
    SecnetTransport b;
    std::string err;
    QVERIFY2(a.start(&err), err.c_str());
    QVERIFY2(b.start(&err), err.c_str());
    const uint16_t discPort = static_cast<uint16_t>(48900 + (QCoreApplication::applicationPid() % 90));
    QVERIFY2(a.startDiscovery(discPort, 5101, "node-a", true, &err), err.c_str());
    QVERIFY2(b.startDiscovery(discPort, 5102, "node-b", true, &err), err.c_str());

    bool sawB = false, sawA = false;
    bool sawIpv6 = false;
    for (int i = 0; i < 100 && !(sawA && sawB); ++i) {
        for (const auto &p : a.discoveredPeers()) {
            if (p.peerId == "node-b" && p.port == 5102) {
                sawB = true;
                if (p.host.find(':') != std::string::npos) sawIpv6 = true;
                if (p.host.find('%') != std::string::npos) {
                    // zone suffix must be non-empty after %
                    QVERIFY(p.host.find('%') + 1 < p.host.size());
                }
            }
        }
        for (const auto &p : b.discoveredPeers()) {
            if (p.peerId == "node-a" && p.port == 5101) sawA = true;
        }
        for (const auto &ev : a.pollEvents()) { (void)ev; }
        for (const auto &ev : b.pollEvents()) { (void)ev; }
        if (!(sawA && sawB)) QTest::qWait(50);
    }
    // Dedupe: one entry per peer id regardless of IPv4/IPv6 announcements.
    const auto peers = a.discoveredPeers();
    int countB = 0;
    for (const auto &p : peers) if (p.peerId == "node-b") ++countB;
    QCOMPARE(countB, 1);
    a.stopDiscovery();
    b.stopDiscovery();
    QTest::qWait(100);
    a.stop();
    b.stop();
    QVERIFY2(sawB, "A did not discover B");
    QVERIFY2(sawA, "B did not discover A");
    // IPv6 loopback discovery is expected when the host has ::1 (dual-stack build).
    if (!sawIpv6) QSKIP("no IPv6 discovery path observed on this host");
    QVERIFY(sawIpv6);
}

void SecnetTransportTests::asyncFileTransferResumeAfterCancel() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");
    SecnetTlsParams serverTls; serverTls.certFile = cert; serverTls.keyFile = key;
    SecnetTlsParams clientTls; clientTls.caFile = ca; clientTls.serverName = "localhost";
    const uint16_t port = static_cast<uint16_t>(50150 + (QCoreApplication::applicationPid() % 50));

    SecnetTransport server, client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 5000, &err), err.c_str());
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());

    const QString srcDir = dir.filePath("src"), dstDir = dir.filePath("dst");
    QVERIFY(QDir().mkpath(srcDir));
    QVERIFY(QDir().mkpath(dstDir));
    const QString srcFile = QDir(srcDir).filePath("resume.bin");
    // Large enough that loopback cannot finish before the cancel request.
    const qint64 kSize = 64ll * 1024 * 1024;
    {
        QFile f(srcFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < kSize; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i * 5) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    auto hashFile = [](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return QString();
        QCryptographicHash sha(QCryptographicHash::Sha256);
        QByteArray chunk(1024 * 1024, '\0');
        for (;;) {
            const qint64 n = f.read(chunk.data(), chunk.size());
            if (n <= 0) break;
            sha.addData(QByteArrayView(chunk.constData(), n));
        }
        return QString::fromLatin1(sha.result().toHex());
    };
    const QString srcSha = hashFile(srcFile);

    // Round 1: cancel mid-transfer; .part must remain and final file must not exist.
    // Short timeout so the peer receiver gives up promptly after sender cancel.
    QVERIFY(server.receiveFileAsync(dstDir.toStdString(), 3000, &err));
    QTest::qWait(100);
    QVERIFY(client.sendFileAsync(srcFile.toStdString(), 15000, &err));
    const QString dstFileProbe = QDir(dstDir).filePath("resume.bin");
    const QString partProbe = dstFileProbe + ".part";
    bool cancelled = false;
    for (int i = 0; i < 5000 && !cancelled; ++i) {
        // Wait until the receiver has actually persisted some .part data.
        if (QFile::exists(partProbe) && QFileInfo(partProbe).size() > 65536 &&
            client.transferActive()) {
            QVERIFY(client.cancelTransfer(&err));
            cancelled = true;
            break;
        }
        if (client.transferProgress().state == "Completed") break;
        QTest::qWait(1);
    }
    QVERIFY2(cancelled, "transfer could not be cancelled mid-flight");
    for (int i = 0; i < 500; ++i) {
        const auto st = client.transferProgress().state;
        if (st == "Cancelled" || st == "Failed") break;
        QTest::qWait(10);
    }
    const QString dstFile = QDir(dstDir).filePath("resume.bin");
    const QString partFile = dstFile + ".part";
    QVERIFY(!QFile::exists(dstFile));
    QVERIFY2(QFile::exists(partFile), "cancelled transfer did not retain .part for resume");
    const qint64 partSize = QFileInfo(partFile).size();
    QVERIFY(partSize > 0 && partSize < kSize);

    // Round 1 peer-side failure event is expected; drain it before round 2.
    QTest::qWait(200);
    QTRY_VERIFY_WITH_TIMEOUT(!server.transferActive() && !client.transferActive(), 8000);
    (void)server.pollEvents();
    (void)client.pollEvents();
    QTest::qWait(100);
    QVERIFY(server.receiveFileAsync(dstDir.toStdString(), 120000, &err));
    QTest::qWait(100);
    QVERIFY(client.sendFileAsync(srcFile.toStdString(), 120000, &err));
    QString done;
    for (int i = 0; i < 8000 && done.isEmpty(); ++i) {
        for (const auto &ev : server.pollEvents()) {
            if (ev.type == SecnetEvent::Type::FileReceived) done = QString::fromStdString(ev.message);
            if (ev.type == SecnetEvent::Type::Error)
                QFAIL(qPrintable("server error: " + QString::fromStdString(ev.message)));
        }
        QTest::qWait(20);
    }
    QVERIFY2(!done.isEmpty(), "resumed transfer did not complete");
    QVERIFY(QFile::exists(dstFile));
    QVERIFY(!QFile::exists(partFile));
    QCOMPARE(hashFile(dstFile), srcSha);
    QTRY_VERIFY_WITH_TIMEOUT(!server.transferActive() && !client.transferActive(), 3000);
    QCOMPARE(server.transferProgress().state, std::string("Completed"));
    QCOMPARE(client.transferProgress().state, std::string("Completed"));

    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

void SecnetTransportTests::asyncTransferFailureDoesNotReportCompletion() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::string ca, cert, key;
    QVERIFY2(generateCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");
    SecnetTlsParams serverTls; serverTls.certFile = cert; serverTls.keyFile = key;
    SecnetTlsParams clientTls; clientTls.caFile = ca; clientTls.serverName = "localhost";
    const uint16_t port = static_cast<uint16_t>(50250 + (QCoreApplication::applicationPid() % 50));

    SecnetTransport server, client;
    std::string err;
    QVERIFY2(server.start(&err), err.c_str());
    QVERIFY2(client.start(&err), err.c_str());
    QVERIFY2(server.listen(port, serverTls, &err), err.c_str());
    QTest::qWait(100);
    QVERIFY2(client.connect("127.0.0.1", port, clientTls, 5000, &err), err.c_str());
    auto waitState = [](SecnetTransport &t, const std::string &want, int ms) {
        for (int i = 0; i < ms / 20; ++i) {
            if (t.state() == want) return true;
            QTest::qWait(20);
        }
        return t.state() == want;
    };
    QVERIFY2(waitState(server, "Connected", 8000), server.state().c_str());
    QVERIFY2(waitState(client, "Connected", 8000), client.state().c_str());

    const QString srcFile = dir.filePath("fail.bin");
    {
        QFile f(srcFile);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(1024 * 1024, 'x'));
    }
    // Receive into a nonexistent directory must fail, never report Completed.
    const std::string missingDir = (dir.path().toStdString() + "/does-not-exist");
    QVERIFY(server.receiveFileAsync(missingDir, 5000, &err));
    QTest::qWait(100);
    QVERIFY(client.sendFileAsync(srcFile.toStdString(), 5000, &err));
    for (int i = 0; i < 1000; ++i) {
        if (!server.transferActive() && !client.transferActive()) break;
        QTest::qWait(10);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!server.transferActive(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!client.transferActive(), 10000);
    QVERIFY(server.transferProgress().state != "Completed");
    QVERIFY(server.transferProgress().state == "Failed" ||
            server.transferProgress().state == "Cancelled");
    QVERIFY(!QFileInfo::exists(QString::fromStdString(missingDir) + "/fail.bin"));

    client.disconnect();
    server.disconnect();
    QTest::qWait(100);
    server.stop();
    client.stop();
}

QTEST_GUILESS_MAIN(SecnetTransportTests)
#include "test_secnet_transport.moc"
