#include "securitor/infrastructure/secnet_transport.hpp"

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
    f.write("subjectAltName=DNS:localhost,IP:127.0.0.1\n");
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
};

void SecnetTransportTests::availability() {
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked (set SECNET_ROOT)");
    QVERIFY(SecnetTransport::unavailableReason().empty());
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

QTEST_GUILESS_MAIN(SecnetTransportTests)
#include "test_secnet_transport.moc"
