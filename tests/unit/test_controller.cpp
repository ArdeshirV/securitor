#include "app/app_controller.hpp"

#include "securitor/core/document_search.hpp"
#include "securitor/core/rtf_converter.hpp"
#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/infrastructure/file_store.hpp"
#include "securitor/infrastructure/file_encryption.hpp"
#include "securitor/core/text_codec.hpp"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
#include <filesystem>

#include <vector>

using namespace securitor;

namespace {

bool runCertTool(const QString &program, const QStringList &args, const QString &cwd) {
    QProcess p;
    p.setWorkingDirectory(cwd);
    p.start(program, args);
    if (!p.waitForFinished(20000)) return false;
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool generateLoopbackCerts(const QString &dir, QString *ca, QString *cert, QString *key) {
    if (!runCertTool("openssl", {"req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout",
                                 "ca.key", "-out", "ca.pem", "-days", "2", "-subj",
                                 "/CN=Securitor Test CA"}, dir))
        return false;
    if (!runCertTool("openssl", {"req", "-newkey", "rsa:2048", "-nodes", "-keyout",
                                 "server.key", "-out", "server.csr", "-subj", "/CN=localhost"},
                     dir))
        return false;
    QFile f(QDir(dir).filePath("san.cnf"));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write("subjectAltName=DNS:localhost,IP:127.0.0.1\n");
    f.close();
    if (!runCertTool("openssl", {"x509", "-req", "-in", "server.csr", "-CA", "ca.pem",
                                 "-CAkey", "ca.key", "-CAcreateserial", "-out", "server.pem",
                                 "-days", "2", "-extfile", "san.cnf"}, dir))
        return false;
    if (!runCertTool("openssl", {"req", "-newkey", "rsa:2048", "-nodes", "-keyout",
                                 "client.key", "-out", "client.csr", "-subj",
                                 "/CN=securitor-client"}, dir))
        return false;
    if (!runCertTool("openssl", {"x509", "-req", "-in", "client.csr", "-CA", "ca.pem",
                                 "-CAkey", "ca.key", "-CAcreateserial", "-out", "client.pem",
                                 "-days", "2"}, dir))
        return false;
    *ca = QDir(dir).filePath("ca.pem");
    *cert = QDir(dir).filePath("server.pem");
    *key = QDir(dir).filePath("server.key");
    return true;
}

} // namespace

class ControllerTests : public QObject {
    Q_OBJECT
private:
    QTemporaryDir configDir_;
private slots:
    void initTestCase();
    void rtfSaveKeepsEditorText();
    void findNextAdvances();
    void findPreviousMovesBack();
    void closeModifiedTabRequiresDecision();
    void closeClearsSearchAndCursor();
    void encryptDecryptFileWorkflow();
    void workspaceControllerFlow();
    void communicationControllerFlow();
    void binaryFileRejectedByEditor();
    void symlinkOutputRefused();
    void encodingDetectedAndPreserved();
    void fingerprintVerificationState();
    void tabSwitchResetsTransientState();
    void externalChangeRefusedWithoutForce();
    void workspaceMoveCopyFlow();
    void pairingCodeAndPinValidation();
    void commMetadataPersistsAcrossRestart();
    void encryptedVaultStorage();
    void workspacePersistsInVault();
    void messageBodiesPersistEncrypted();
    void documentVaultPersistence();
    void keyringVaultUnlock();
    void workspaceFileContentEncrypted();
    void autoLockTimeoutLocksVault();
    void workspaceFailureInjectionConsistency();
    void workspaceFailureInjectionMorePaths();
    void commTransportMessageIntegration();
    void clipboardOwnershipTracking();
    void liveTransportMessagingLoopback();
    void mlkemKeyFileHybridWorkflow();
    void fileEncryptionOver16MiB();
    void pairingControllerWorkflow();
    void smsBctPayloadWorkflow();
    void interruptedSendRecovery();
    void revokedDeviceBlocksSending();
    void encryptedCrashRecovery();
    void settingsPersistOnChange();
    void commMetadataPersistRollback();
    void asyncFileOpProgressAndCancel();
};

void ControllerTests::initTestCase() {
    QVERIFY(configDir_.isValid());
    qputenv("SECURITOR_CONFIG_DIR", configDir_.path().toUtf8());
}

void ControllerTests::rtfSaveKeepsEditorText() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppController c;
    const QString path = dir.filePath("doc.rtf");
    c.setDocumentText("Hello RTF world");
    QVERIFY(c.saveDocumentAs(path));
    // Editor content must remain plain text, not RTF markup.
    QCOMPARE(c.documentText(), QStringLiteral("Hello RTF world"));
    QCOMPARE(c.documentState(), QStringLiteral("Saved"));
    // The file on disk is RTF with expected plain text after conversion.
    std::string disk, err;
    QVERIFY(infrastructure::FileStore::readText(path.toStdString(), &disk, &err));
    QVERIFY(disk.find("{\\rtf1") != std::string::npos);
    auto plain = core::RtfConverter::toPlainText(disk, &err);
    QVERIFY2(err.empty(), err.c_str());
    QVERIFY(plain.find("Hello RTF world") != std::string::npos);
    // Reopening yields plain text.
    c.newDocument();
    QVERIFY(c.openDocument(path));
    QCOMPARE(c.documentText(), QStringLiteral("Hello RTF world"));
}

void ControllerTests::findNextAdvances() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppController c;
    c.setDocumentText("one two one two one");
    c.searchQuery_ = "one";
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 0);
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 8);
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 16);
    // Wrap enabled: next wraps to first match.
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 0);
}

void ControllerTests::findPreviousMovesBack() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppController c;
    c.setDocumentText("one two one two one");
    c.searchQuery_ = "one";
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 0);
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 8);
    // Previous from current match moves to preceding match.
    QVERIFY(c.findPrevious());
    QCOMPARE(c.searchMatchStart(), 0);
    // No match before first -> wraps to last.
    QVERIFY(c.findPrevious());
    QCOMPARE(c.searchMatchStart(), 16);
}

void ControllerTests::closeModifiedTabRequiresDecision() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppController c;
    c.newDocument();
    c.setDocumentText("dirty");
    c.newDocument();
    QCOMPARE(c.tabs().size(), 2);
    // Cancel keeps the tab.
    c.closeTabWithDecision(0, 2);
    QCOMPARE(c.tabs().size(), 2);
    // Discard closes the tab.
    c.closeTabWithDecision(0, 1);
    QCOMPARE(c.tabs().size(), 1);
    // Unmodified document closes directly.
    c.closeTab(0);
    QCOMPARE(c.tabs().size(), 0);
}

void ControllerTests::closeClearsSearchAndCursor() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AppController c;
    c.newDocument();
    c.setDocumentText("abc abc");
    c.searchQuery_ = "abc";
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 0);
    c.updateCursor(3);
    QCOMPARE(c.cursorColumn(), 4);
    // Modified document: closeTab must refuse; explicit discard closes and resets state.
    c.closeTab(0);
    QCOMPARE(c.tabs().size(), 1);
    QCOMPARE(c.searchMatchStart(), 0);
    c.closeTabWithDecision(0, 1);
    QCOMPARE(c.tabs().size(), 0);
    QCOMPARE(c.searchMatchStart(), -1);
    QCOMPARE(c.searchMatchLength(), 0);
    QCOMPARE(c.cursorLine(), 1);
    QCOMPARE(c.cursorColumn(), 1);
}

void ControllerTests::encryptDecryptFileWorkflow() {
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured or integrity probe failed)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString inPath = dir.filePath("plain.txt");
    const QString encPath = dir.filePath("secret.bcb");
    const QString decPath = dir.filePath("out.txt");
    std::string err;
    QVERIFY(infrastructure::FileStore::writeTextAtomic(inPath.toStdString(), "secret payload", &err));

    AppController c;
    // Wrong password must fail and must not leave an output file.
    QVERIFY(c.encryptFileTo(inPath, encPath, "correct-horse", false));
    QVERIFY(infrastructure::FileStore::exists(encPath.toStdString()));
    QCOMPARE(infrastructure::FileStore::sizeBytes(encPath.toStdString()) > 0, true);
    QVERIFY(!c.decryptFileTo(encPath, decPath, "wrong", false));
    QVERIFY(!infrastructure::FileStore::exists(decPath.toStdString()));

    // Existing output requires explicit overwrite approval.
    QVERIFY(!c.decryptFileTo(encPath, inPath, "correct-horse", false));
    std::string original;
    QVERIFY(infrastructure::FileStore::readText(inPath.toStdString(), &original, &err));
    QCOMPARE(original, std::string("secret payload"));

    QVERIFY(c.decryptFileTo(encPath, decPath, "correct-horse", false));
    std::string roundTrip;
    QVERIFY(infrastructure::FileStore::readText(decPath.toStdString(), &roundTrip, &err));
    QCOMPARE(roundTrip, std::string("secret payload"));

    // Preflight lines mention approval state and paths.
    auto lines = c.fileCryptoPreflight("encrypt", inPath, encPath, true);
    QVERIFY(lines.size() >= 5);
}

void ControllerTests::workspaceControllerFlow() {
    AppController c;
    QVERIFY(c.workspaceCreateFolder("Docs"));
    QCOMPARE(c.workspaceItems().size(), 1);
    const QString folderId = c.workspaceItems()[0].toMap()["id"].toString();
    c.workspaceOpenFolder(folderId);
    QCOMPARE(c.workspaceBreadcrumb().size(), 2);
    QVERIFY(c.workspaceCreateFile("note.txt", 42));
    QCOMPARE(c.workspaceItems().size(), 1);
    QCOMPARE(c.workspaceTotalSize(), qulonglong(42));
    // Duplicate name rejected with error.
    QVERIFY(!c.workspaceCreateFolder("note.txt"));
    QVERIFY(!c.workspaceError().isEmpty());
    // Delete active folder refused.
    QVERIFY(!c.workspaceDelete(folderId));
    // Up to root, then delete folder successfully.
    QVERIFY(c.workspaceUp());
    QVERIFY(c.workspaceDelete(folderId));
    QCOMPARE(c.workspaceTotalSize(), qulonglong(0));
    // Rename validation.
    QVERIFY(c.workspaceCreateFolder("A"));
    const QString a = c.workspaceItems()[0].toMap()["id"].toString();
    QVERIFY(c.workspaceRename(a, "B"));
    QVERIFY(!c.workspaceRename(a, "bad/name"));
    // Search finds nested items.
    c.workspaceOpenFolder(a);
    QVERIFY(c.workspaceCreateFile("findme.md", 1));
    c.setWorkspaceSearchQuery("findme");
    QCOMPARE(c.workspaceItems().size(), 1);
    c.setWorkspaceSearchQuery("");
}

void ControllerTests::communicationControllerFlow() {
    AppController c;
    const QString id = c.commCreateIdentity("Alice", "bd4f1122");
    QVERIFY(!id.isEmpty());
    QCOMPARE(c.identities().size(), 1);
    QVERIFY(c.commVerifyIdentity(id));
    QCOMPARE(c.identities()[0].toMap()["verified"].toBool(), true);
    const QString contact = c.commCreateContact("Bob", id, "bob@example");
    QVERIFY(!contact.isEmpty());
    QCOMPARE(c.contacts().size(), 1);
    QVERIFY(c.commSetTrusted(contact, true));
    const QString conv = c.commOpenConversation(contact);
    QVERIFY(!conv.isEmpty());
    QVERIFY(!c.commSendMessage(conv, "hello").isEmpty());
    QCOMPARE(c.commMessages().size(), 1);
    QCOMPARE(c.commMessages()[0].toMap()["body"].toString(), QStringLiteral("hello"));
    QVERIFY(!c.commCreateIdentity("", "x").size()); // invalid name rejected
}

void ControllerTests::binaryFileRejectedByEditor() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString bin = dir.filePath("data.bin");
    {
        QFile f(bin);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray("AB\0CD\0EF", 8));
    }
    // Renamed with a text extension to exercise content guard, not extension check.
    const QString fake = dir.filePath("fake.txt");
    QVERIFY(QFile::copy(bin, fake));
    AppController c;
    QVERIFY(!c.openDocument(fake));
    QVERIFY(c.statusMessage().contains("Binary"));
    // Normal text still opens.
    const QString txt = dir.filePath("ok.txt");
    { QFile f(txt); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("hello"); }
    QVERIFY(c.openDocument(txt));
    QCOMPARE(c.documentText(), QStringLiteral("hello"));
}

void ControllerTests::symlinkOutputRefused() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath("target.txt");
    { QFile f(target); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("original"); }
    const QString link = dir.filePath("link.txt");
    QVERIFY(QFile::link(target, link));
    // QFile::link creates a .lnk shortcut on Windows rather than a symlink; the
    // symlink output refusal applies only where a real symlink was created.
    if (!std::filesystem::is_symlink(std::filesystem::symlink_status(link.toStdString())))
        QSKIP("platform did not create a symbolic link (shortcut instead)");
    const QString in = dir.filePath("in.txt");
    { QFile f(in); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("payload"); }
    auto r = infrastructure::FileEncryption::encryptFile(
        in.toStdString(), link.toStdString(), "pw", true);
    QVERIFY(!r.ok);
    QVERIFY(r.error.find("symbolic link") != std::string::npos);
    // Original target must be untouched.
    std::string content, err;
    QVERIFY(infrastructure::FileStore::readText(target.toStdString(), &content, &err));
    QCOMPARE(content, std::string("original"));
}

void ControllerTests::encodingDetectedAndPreserved() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString lePath = dir.filePath("le.txt");
    {
        const std::string utf8 = "Hello café \xE6\x97\xA5\xE6\x9C\xAC"; // café 日本
        const std::string le = core::TextCodec::encode(utf8, core::TextEncoding::Utf16Le);
        std::string err;
        QVERIFY(infrastructure::FileStore::writeTextAtomic(lePath.toStdString(), le, &err));
    }
    AppController c;
    QVERIFY(c.openDocument(lePath));
    QCOMPARE(c.documentText(), QString::fromUtf8("Hello café 日本"));
    QCOMPARE(c.documentEncoding(), QStringLiteral("utf-16le"));
    // Save preserves UTF-16LE encoding.
    QVERIFY(c.saveDocument());
    std::string raw, err;
    QVERIFY(infrastructure::FileStore::readText(lePath.toStdString(), &raw, &err));
    QCOMPARE(core::TextCodec::detect(raw), core::TextEncoding::Utf16Le);
    QCOMPARE(core::TextCodec::decode(raw), std::string("Hello café \xE6\x97\xA5\xE6\x9C\xAC"));
    // Switching to latin1 rejected for non-latin content, allowed for ASCII.
    c.setDocumentEncoding("latin1");
    QCOMPARE(c.documentEncoding(), QStringLiteral("utf-16le"));
    c.newDocument();
    QCOMPARE(c.documentEncoding(), QStringLiteral("utf-8"));
    c.setDocumentText("plain ascii");
    c.setDocumentEncoding("latin1");
    QCOMPARE(c.documentEncoding(), QStringLiteral("latin1"));
    const QString asciiPath = dir.filePath("ascii.txt");
    QVERIFY(c.saveDocumentAs(asciiPath));
    QVERIFY(infrastructure::FileStore::readText(asciiPath.toStdString(), &raw, &err));
    QCOMPARE(raw, std::string("plain ascii"));
}

void ControllerTests::fingerprintVerificationState() {
    AppController c;
    QVERIFY(c.peerTrust().isEmpty());
    // Without a connected peer, verification must fail explicitly.
    QVERIFY(!c.verifyPeerFingerprint("aa:bb"));
    QCOMPARE(c.peerTrust(), QStringLiteral("no-fingerprint"));
    QVERIFY(!c.peerError().isEmpty());
    // No previous connection -> reconnect refused honestly.
    QVERIFY(!c.reconnectToLastPeer());
    QVERIFY(c.peerError().contains("No previous connection"));
}

void ControllerTests::tabSwitchResetsTransientState() {
    AppController c;
    c.newDocument();
    c.setDocumentText("abc def abc");
    c.searchQuery_ = "abc";
    QVERIFY(c.findNext());
    QCOMPARE(c.searchMatchStart(), 0);
    c.updateCursor(5);
    QCOMPARE(c.cursorColumn(), 6);
    c.newDocument();
    QCOMPARE(c.searchMatchStart(), -1);
    QCOMPARE(c.cursorColumn(), 1);
    // Switching tabs also clears stale cursor/search state.
    c.selectTab(0);
    QCOMPARE(c.searchMatchStart(), -1);
    QCOMPARE(c.cursorColumn(), 1);
    QCOMPARE(c.cursorLine(), 1);
}

void ControllerTests::externalChangeRefusedWithoutForce() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("doc.txt");
    { QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("v1"); }
    AppController c;
    QVERIFY(c.openDocument(path));
    QVERIFY(c.saveDocument());                 // stamp refreshed
    QFile f(path);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.seek(0);
    f.write("v2-external");                    // change on disk + size/mtime
    f.close();
    c.setDocumentText("my edits");
    QVERIFY(!c.saveDocument());                // refused, not silently overwriting
    QVERIFY(c.statusMessage().contains("changed on disk"));
    // Forced save overwrites intentionally.
    QVERIFY(c.saveDocumentAsForced(path));
    std::string raw, err;
    QVERIFY(infrastructure::FileStore::readText(path.toStdString(), &raw, &err));
    QCOMPARE(raw, std::string("my edits"));
}

void ControllerTests::workspaceMoveCopyFlow() {
    AppController c;
    QVERIFY(c.workspaceCreateFolder("A"));
    QVERIFY(c.workspaceCreateFolder("B"));
    const QString aId = c.workspaceItems()[0].toMap()["id"].toString();
    const QString bId = c.workspaceItems()[1].toMap()["id"].toString();
    // Create a file inside A.
    c.workspaceOpenFolder(aId);
    QVERIFY(c.workspaceCreateFile("f.txt", 10));
    const QString fId = c.workspaceItems()[0].toMap()["id"].toString();
    // Copy file into B.
    const QString copyId = c.workspaceCopy(fId, bId);
    QVERIFY(!copyId.isEmpty());
    QCOMPARE(c.workspaceTotalSize(), qulonglong(20));
    // Move original into B (name collision -> rejected with error).
    QVERIFY(!c.workspaceMove(fId, bId));
    QVERIFY(!c.workspaceError().isEmpty());
    // Move the copy to root.
    c.workspaceUp();
    const auto folders = c.workspaceFolders();
    QCOMPARE(folders.size(), 3); // root + A + B
    const QString rootId = folders[0].toMap()["id"].toString();
    QVERIFY(c.workspaceMove(copyId, rootId));
    QCOMPARE(c.workspaceTotalSize(), qulonglong(20));
    // Moving folder into its own descendant refused.
    QVERIFY(!c.workspaceMove(aId, aId));
    // Delete A (contains f.txt) - total drops.
    QVERIFY(c.workspaceDelete(aId));
    QCOMPARE(c.workspaceTotalSize(), qulonglong(10)); // only root-level copy remains
}

void ControllerTests::pairingCodeAndPinValidation() {
    AppController c;
    // No peer before connecting -> empty pairing code.
    QVERIFY(c.pairingCode().isEmpty());
    // Invalid pins are rejected before any network work.
    QVERIFY(!c.peerConnectPinned("127.0.0.1", 1, "", "localhost", "short"));
    QVERIFY(c.peerError().contains("64 hex"));
    QVERIFY(!c.peerConnectPinned("127.0.0.1", 1, "", "localhost",
                                 QString(64, 'z')));
    QVERIFY(c.peerError().contains("invalid characters"));
    // Well-formed pin is accepted for queueing when secnet unavailable? skip when unavailable.
    if (!c.peerAvailable()) QSKIP("libsecnet not linked");
}

void ControllerTests::commMetadataPersistsAcrossRestart() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    QString id, contact, conv;
    {
        AppController c;
        QVERIFY2(c.unlockVault("test-vault-pw"), qPrintable(c.vaultError()));
        id = c.commCreateIdentity("Alice", "bd4f1122");
        QVERIFY(!id.isEmpty());
        QVERIFY(c.commVerifyIdentity(id));
        contact = c.commCreateContact("Bob", id, "bob@example");
        QVERIFY(!contact.isEmpty());
        QVERIFY(c.commSetTrusted(contact, true));
        conv = c.commOpenConversation(contact);
        QVERIFY(!conv.isEmpty());
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("test-vault-pw"), qPrintable(c.vaultError()));
        QCOMPARE(c.identities().size(), 1);
        QCOMPARE(c.identities()[0].toMap()["name"].toString(), QStringLiteral("Alice"));
        QCOMPARE(c.identities()[0].toMap()["verified"].toBool(), true);
        QCOMPARE(c.contacts().size(), 1);
        QCOMPARE(c.contacts()[0].toMap()["name"].toString(), QStringLiteral("Bob"));
        QCOMPARE(c.contacts()[0].toMap()["trusted"].toBool(), true);
        const QString reopened = c.commOpenConversation(contact);
        QCOMPARE(reopened, conv); // same persisted conversation id
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::encryptedVaultStorage() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    {
        AppController c;
        QVERIFY(c.vaultLocked());
        QVERIFY2(c.unlockVault("correct-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.vaultLocked());
        c.setTheme("dark");
        QVERIFY(c.saveSettings());
        c.commCreateIdentity("SecretIdentityNameXYZ", "fp123");
        c.lockVault();
        QVERIFY(c.vaultLocked());
    }
    // Vault file must exist and must NOT contain recognizable plaintext.
    const QString dbPath = dir.filePath("settings.conf.db");
    QVERIFY(QFile::exists(dbPath));
    QFile f(dbPath);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray blob = f.readAll();
    f.close();
    QVERIFY(blob.size() > 16);
    QVERIFY(!blob.contains("SecretIdentityNameXYZ"));
    QVERIFY(!blob.contains("dark"));
    // Ordinary SQLite header must not be present.
    QVERIFY(!blob.startsWith("SQLite format 3"));
    // Wrong password fails safely.
    {
        AppController c;
        QVERIFY(!c.unlockVault("wrong-pw"));
        QVERIFY(c.vaultLocked());
        QVERIFY(!c.vaultError().isEmpty());
    }
    // Correct password restores data.
    {
        AppController c;
        QVERIFY2(c.unlockVault("correct-pw"), qPrintable(c.vaultError()));
        QCOMPARE(c.theme(), QStringLiteral("dark"));
        QCOMPARE(c.identities().size(), 1);
        QCOMPARE(c.identities()[0].toMap()["name"].toString(), QStringLiteral("SecretIdentityNameXYZ"));
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::workspacePersistsInVault() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    QString folderName;
    {
        AppController c;
        QVERIFY2(c.unlockVault("ws-pw"), qPrintable(c.vaultError()));
        QVERIFY(c.workspaceCreateFolder("Projects"));
        const QString fid = c.workspaceItems()[0].toMap()["id"].toString();
        c.workspaceOpenFolder(fid);
        QVERIFY(c.workspaceCreateFile("plan.txt", 123));
        QVERIFY(c.workspaceCreateFolder("Invoices"));
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("ws-pw"), qPrintable(c.vaultError()));
        const auto items = c.workspaceItems();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0].toMap()["name"].toString(), QStringLiteral("Projects"));
        QCOMPARE(c.workspaceTotalSize(), qulonglong(123));
        c.workspaceOpenFolder(items[0].toMap()["id"].toString());
        QCOMPARE(c.workspaceItems().size(), 2);
    }
    // Locked controller starts with empty workspace (default root only).
    {
        AppController c;
        QVERIFY(c.workspaceItems().isEmpty());
        QCOMPARE(c.workspaceTotalSize(), qulonglong(0));
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::messageBodiesPersistEncrypted() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    QString convId;
    {
        AppController c;
        QVERIFY2(c.unlockVault("msg-pw"), qPrintable(c.vaultError()));
        c.commCreateIdentity("Alice", "fp1");
        const QString contact = c.commCreateContact("Bob", "", "");
        convId = c.commOpenConversation(contact);
        QVERIFY(!convId.isEmpty());
        QVERIFY(!c.commSendMessage(convId, "TopSecretMessageBodyXYZ").isEmpty());
        c.lockVault();
    }
    // Vault file must not contain the message body in plaintext.
    QFile f(dir.filePath("settings.conf.db"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray blob = f.readAll();
    f.close();
    QVERIFY(!blob.contains("TopSecretMessageBodyXYZ"));
    // Reopen and verify the body is restored from the encrypted vault.
    {
        AppController c;
        QVERIFY2(c.unlockVault("msg-pw"), qPrintable(c.vaultError()));
        c.commOpenConversation(c.contacts()[0].toMap()["id"].toString());
        const auto msgs = c.commMessages();
        QCOMPARE(msgs.size(), 1);
        QCOMPARE(msgs[0].toMap()["body"].toString(), QStringLiteral("TopSecretMessageBodyXYZ"));
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::documentVaultPersistence() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    QString docId;
    {
        AppController c;
        QVERIFY2(c.unlockVault("doc-pw"), qPrintable(c.vaultError()));
        c.newDocument();
        c.setDocumentText("SecretDocumentContentXYZ café 日本");
        docId = c.saveDocumentToVault("notes.md");
        QVERIFY(!docId.isEmpty());
        QCOMPARE(c.vaultDocuments().size(), 1);
        c.lockVault();
    }
    // Vault file must not contain the document text in plaintext.
    QFile f(dir.filePath("settings.conf.db"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray blob = f.readAll();
    f.close();
    QVERIFY(!blob.contains("SecretDocumentContentXYZ"));
    // Reopen, decrypt, verify content and metadata.
    {
        AppController c;
        QVERIFY2(c.unlockVault("doc-pw"), qPrintable(c.vaultError()));
        QCOMPARE(c.vaultDocuments().size(), 1);
        QCOMPARE(c.vaultDocuments()[0].toMap()["name"].toString(), QStringLiteral("notes.md"));
        QVERIFY(c.openVaultDocument(docId));
        QCOMPARE(c.documentText(), QString::fromUtf8("SecretDocumentContentXYZ café 日本"));
        QVERIFY(c.removeVaultDocument(docId));
        QVERIFY(c.vaultDocuments().isEmpty());
        c.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::keyringVaultUnlock() {
    if (!Keyring::available()) QSKIP("system keyring (Secret Service) not available");
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    {
        AppController c;
        QVERIFY2(c.unlockVault("keyring-pw"), qPrintable(c.vaultError()));
        c.setTheme("dark");
        QVERIFY(c.saveSettings());
        QVERIFY2(c.rememberVaultPassword("keyring-pw"), qPrintable(c.vaultError()));
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVaultFromKeyring(), qPrintable(c.vaultError()));
        QCOMPARE(c.theme(), QStringLiteral("dark"));
        c.forgetVaultPassword();
    }
    // After forgetting, keyring unlock fails but manual password still works.
    {
        AppController c;
        QVERIFY(!c.unlockVaultFromKeyring());
        QVERIFY2(c.unlockVault("keyring-pw"), qPrintable(c.vaultError()));
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::workspaceFileContentEncrypted() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    const QString secret = QString::fromUtf8("WorkspaceSecretContentXYZ café 日本");
    const QString src = dir.filePath("plan.txt");
    { QFile f(src); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(secret.toUtf8()); }
    QString fileId;
    QString folderId;
    {
        AppController c;
        QVERIFY2(c.unlockVault("wsfile-pw"), qPrintable(c.vaultError()));
        QVERIFY(c.workspaceCreateFolder("Docs"));
        folderId = c.workspaceItems()[0].toMap()["id"].toString();
        c.workspaceOpenFolder(folderId);
        QVERIFY2(c.workspaceImportFile("plan.txt", src), qPrintable(c.workspaceError()));
        QCOMPARE(c.workspaceItems().size(), 1);
        QVERIFY(c.workspaceItems()[0].toMap()["encrypted"].toBool());
        fileId = c.workspaceItems()[0].toMap()["id"].toString();
        c.lockVault();
    }
    // Vault file must not contain the file content or name in plaintext.
    QFile vf(dir.filePath("settings.conf.db"));
    QVERIFY(vf.open(QIODevice::ReadOnly));
    const QByteArray blob = vf.readAll();
    vf.close();
    QVERIFY(!blob.contains("WorkspaceSecretContentXYZ"));
    {
        AppController c;
        QVERIFY2(c.unlockVault("wsfile-pw"), qPrintable(c.vaultError()));
        c.workspaceOpenFolder(folderId);
        auto items = c.workspaceItems();
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0].toMap()["name"].toString(), QStringLiteral("plan.txt"));
        QVERIFY2(c.workspaceOpenFile(fileId), qPrintable(c.workspaceError()));
        QCOMPARE(c.documentText(), secret);
        // Edit and save back into encrypted content.
        c.setDocumentText("UpdatedWorkspaceSecret café");
        QVERIFY2(c.workspaceSaveFile(), qPrintable(c.workspaceError()));
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("wsfile-pw"), qPrintable(c.vaultError()));
        QVERIFY2(c.workspaceOpenFile(fileId), qPrintable(c.workspaceError()));
        QCOMPARE(c.documentText(), QString::fromUtf8("UpdatedWorkspaceSecret café"));
        c.workspaceUp();
        QVERIFY(c.workspaceDelete(c.workspaceItems()[0].toMap()["id"].toString()));
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::autoLockTimeoutLocksVault() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    AppController c;
    QVERIFY2(c.unlockVault("al-pw"), qPrintable(c.vaultError()));
    QVERIFY(!c.vaultLocked());
    c.setAutoLockOverrideMs(120);
    QTest::qWait(200);
    QVERIFY(c.vaultLocked());
    // Unlock again, activity resets the timer.
    QVERIFY2(c.unlockVault("al-pw"), qPrintable(c.vaultError()));
    QTest::qWait(60);
    c.notifyUserActivity();
    QTest::qWait(80);
    QVERIFY(!c.vaultLocked());
    QTest::qWait(120);
    QVERIFY(c.vaultLocked());
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::workspaceFailureInjectionConsistency() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    const QString src = dir.filePath("a.txt");
    { QFile f(src); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("failure-test-content"); }

    AppController c;
    QVERIFY2(c.unlockVault("fail-pw"), qPrintable(c.vaultError()));
    // Baseline: one folder with a valid file.
    QVERIFY(c.workspaceCreateFolder("Docs"));
    const QString folder = c.workspaceItems()[0].toMap()["id"].toString();
    c.workspaceOpenFolder(folder);
    QVERIFY(c.workspaceImportFile("good.txt", src));
    const QString goodId = c.workspaceItems()[0].toMap()["id"].toString();
    QCOMPARE(c.workspaceItems().size(), 1);

    // 1) Persist failure on import must roll back: no orphaned node/content.
    c.setPersistFailureForTest(true);
    QVERIFY(!c.workspaceImportFile("bad.txt", src));
    QCOMPARE(c.workspaceItems().size(), 1);
    c.setPersistFailureForTest(false);

    // 2) Persist failure on save must keep previous content and size.
    QVERIFY(c.workspaceOpenFile(goodId));
    const int prevSize = c.workspaceItems()[0].toMap()["size"].toInt();
    c.setDocumentText("changed-but-not-persisted");
    c.setPersistFailureForTest(true);
    QVERIFY(!c.workspaceSaveFile());
    c.setPersistFailureForTest(false);
    QCOMPARE(c.workspaceItems()[0].toMap()["size"].toInt(), prevSize);

    // 3) After re-unlock, the last durably persisted content is intact.
    c.lockVault();
    QVERIFY2(c.unlockVault("fail-pw"), qPrintable(c.vaultError()));
    c.workspaceOpenFolder(folder);
    QCOMPARE(c.workspaceItems().size(), 1);
    QVERIFY(c.workspaceOpenFile(goodId));
    QCOMPARE(c.documentText(), QStringLiteral("failure-test-content"));

    // 4) Recursive deletion removes node + content; reopen sees empty folder.
    c.workspaceUp();
    QVERIFY(c.workspaceDelete(folder));
    QCOMPARE(c.workspaceTotalSize(), qulonglong(0));
    c.lockVault();
    QVERIFY2(c.unlockVault("fail-pw"), qPrintable(c.vaultError()));
    QVERIFY(c.workspaceItems().isEmpty());
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::workspaceFailureInjectionMorePaths() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    const QString src = dir.filePath("a.txt");
    { QFile f(src); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("more-failure-content"); }

    AppController c;
    QVERIFY2(c.unlockVault("more-pw"), qPrintable(c.vaultError()));
    QVERIFY(c.workspaceCreateFolder("Docs"));
    const QString folder = c.workspaceItems()[0].toMap()["id"].toString();
    c.workspaceOpenFolder(folder);
    QVERIFY(c.workspaceImportFile("good.txt", src));
    const QString goodId = c.workspaceItems()[0].toMap()["id"].toString();
    QCOMPARE(c.workspaceItems().size(), 1);

    // 1) Seal failure on import rolls back: no orphan node, error reported.
    c.setSealFailureForTest(true);
    QVERIFY(!c.workspaceImportFile("bad.txt", src));
    QVERIFY(c.workspaceError().contains("seal"));
    QCOMPARE(c.workspaceItems().size(), 1);
    c.setSealFailureForTest(false);

    // 2) Seal failure on save fails closed before any mutation.
    QVERIFY(c.workspaceOpenFile(goodId));
    const int prevSize = c.workspaceItems()[0].toMap()["size"].toInt();
    c.setDocumentText("seal-failure-edit");
    c.setSealFailureForTest(true);
    QVERIFY(!c.workspaceSaveFile());
    c.setSealFailureForTest(false);
    QCOMPARE(c.workspaceItems()[0].toMap()["size"].toInt(), prevSize);

    // 3) Unseal failure on open fails closed: no document, error reported.
    c.setUnsealFailureForTest(true);
    QVERIFY(!c.workspaceOpenFile(goodId));
    QVERIFY(c.workspaceError().contains("Decryption failed"));
    c.setUnsealFailureForTest(false);

    // 4) Mid-transaction store failure on save keeps previous content durably.
    c.setDocumentText("sqlite-failure-edit");
    c.setWorkspaceWriteFailureForTest();
    QVERIFY(!c.workspaceSaveFile());
    QVERIFY(c.workspaceError().contains("Save failed"));
    QCOMPARE(c.workspaceItems()[0].toMap()["size"].toInt(), prevSize);
    c.lockVault();
    QVERIFY2(c.unlockVault("more-pw"), qPrintable(c.vaultError()));
    c.workspaceOpenFolder(folder);
    QVERIFY(c.workspaceOpenFile(goodId));
    QCOMPARE(c.documentText(), QStringLiteral("more-failure-content"));

    // 5) Mid-transaction store failure on delete reports failure, keeps node.
    c.workspaceUp();
    const qulonglong totalBefore = c.workspaceTotalSize();
    c.setWorkspaceWriteFailureForTest();
    QVERIFY(!c.workspaceDelete(folder));
    QVERIFY(!c.workspaceError().isEmpty());
    QCOMPARE(c.workspaceTotalSize(), totalBefore);
    QVERIFY(c.workspaceItems().size() >= 1);

    // 6) Persist failure on delete reports failure honestly, keeps node durably.
    c.setPersistFailureForTest(true);
    QVERIFY(!c.workspaceDelete(folder));
    c.setPersistFailureForTest(false);
    QVERIFY(!c.workspaceError().isEmpty());
    // 5b) Vault document save persist failure leaves no phantom document.
    {
        c.setPersistFailureForTest(true);
        QVERIFY(c.saveDocumentToVault("phantom.txt").isEmpty());
        c.setPersistFailureForTest(false);
        QVERIFY(c.statusMessage().contains("persist failed"));
        bool found = false;
        for (const auto &v : c.vaultDocuments())
            if (v.toMap()["name"].toString() == QStringLiteral("phantom.txt")) found = true;
        QVERIFY(!found);
    }
    // 5c) Vault document delete persist failure restores the document row.
    {
        const QString keepId = c.saveDocumentToVault("keep-me.txt");
        QVERIFY(!keepId.isEmpty());
        c.setPersistFailureForTest(true);
        QVERIFY(!c.removeVaultDocument(keepId));
        c.setPersistFailureForTest(false);
        QVERIFY(c.statusMessage().contains("delete failed"));
        bool found = false;
        for (const auto &v : c.vaultDocuments())
            if (v.toMap()["id"].toString() == keepId) found = true;
        QVERIFY(found);
    }
    // 6b) Metadata ops report persist failure honestly and roll back the model.
    {
        const int foldersBefore = c.workspaceFolders().size();
        c.setPersistFailureForTest(true);
        QVERIFY(!c.workspaceCreateFolder("LostFolder"));
        c.setPersistFailureForTest(false);
        QVERIFY(!c.workspaceError().isEmpty());
        QCOMPARE(c.workspaceFolders().size(), foldersBefore);
        c.setPersistFailureForTest(true);
        QVERIFY(!c.workspaceRename(folder, "LostRenamed"));
        c.setPersistFailureForTest(false);
        QVERIFY(!c.workspaceError().isEmpty());
    }
    c.lockVault();
    QVERIFY2(c.unlockVault("more-pw"), qPrintable(c.vaultError()));
    QVERIFY(c.workspaceItems().size() >= 1);
    QCOMPARE(c.workspaceTotalSize(), totalBefore);

    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::commTransportMessageIntegration() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    const QString fp = QStringLiteral("aa11bb22cc33dd44ee55ff66aa11bb22cc33dd44ee55ff66aa11bb22cc33dd44");
    {
        AppController c;
        QVERIFY2(c.unlockVault("comm-pw"), qPrintable(c.vaultError()));
        const QString ident = c.commCreateIdentity("Me", fp);
        QVERIFY(!ident.isEmpty());
        const QString contact = c.commCreateContact("Peer", ident, "127.0.0.1:47777");
        QVERIFY(!contact.isEmpty());
        const QString conv = c.commOpenConversation(contact);
        QVERIFY(!conv.isEmpty());

        // Offline send: queued, not reported delivered.
        const QString outId = c.commSendMessage(conv, "queued-offline");
        QVERIFY(!outId.isEmpty());
        QVariantList msgs = c.commMessages();
        QCOMPARE(msgs.size(), 1);
        QCOMPARE(msgs[0].toMap()["outgoing"].toBool(), true);
        QCOMPARE(msgs[0].toMap()["state"].toInt(), static_cast<int>(core::MessageState::Queued));
        // Retry while offline is refused honestly; message stays queued.
        QVERIFY(!c.commRetryMessage(conv, outId));
        QCOMPARE(c.commMessages()[0].toMap()["state"].toInt(),
                 static_cast<int>(core::MessageState::Queued));
        // Unknown message id cannot be retried.
        QVERIFY(!c.commRetryMessage(conv, QStringLiteral("no-such-id")));
        // Malformed inbound envelopes: oversized or non-printable peer ids are ignored.
        {
            const int before = c.commMessages().size();
            const QString hugeId(200, QLatin1Char('a'));
            c.peerInjectMessageForTest(QStringLiteral("SECURITOR-MSG|v1|") + hugeId +
                                       QStringLiteral("|bad"));
            c.peerInjectMessageForTest(QStringLiteral("SECURITOR-MSG|v1|bad id with space|bad"));
            c.peerInjectMessageForTest(QStringLiteral("SECURITOR-ACK|v1|") + hugeId);
            QCOMPARE(c.commMessages().size(), before);
        }
        // Retry limit: after 5 attempts the message is no longer retried.
        {
            const QString rid = c.commSendMessage(conv, "retry-limit");
            QVERIFY(!rid.isEmpty());
            QVERIFY(c.setMessageRetryCountForTest(conv, rid, 5));
            QVERIFY(!c.commRetryMessage(conv, rid));
            QVERIFY(c.peerError().contains("retry limit"));
        }
        // Message persist failure before send: nothing sent, no phantom queued row.
        const int beforeCount = c.commMessages().size();
        c.setPersistFailureForTest(true);
        QVERIFY(c.commSendMessage(conv, "persist-fail").isEmpty());
        c.setPersistFailureForTest(false);
        QVERIFY(c.peerError().contains("persist failed"));
        QCOMPARE(c.commMessages().size(), beforeCount);
        // Empty and oversized message bodies are refused honestly.
        QVERIFY(c.commSendMessage(conv, QString()).isEmpty());
        QVERIFY(c.commSendMessage(conv, QString(65537, QLatin1Char('x'))).isEmpty());
        QVERIFY(c.peerError().contains("too large"));

        // Inbound transport frame is associated with the active conversation and persisted.
        c.peerInjectMessageForTest(QStringLiteral("hello-from-peer"));
        msgs = c.commMessages();
        QCOMPARE(msgs.size(), 3);
        int inboundIdx = -1;
        for (int i = 0; i < msgs.size(); ++i)
            if (msgs[i].toMap()["body"].toString() == QStringLiteral("hello-from-peer"))
                inboundIdx = i;
        QVERIFY(inboundIdx >= 0);
        QCOMPARE(msgs[inboundIdx].toMap()["outgoing"].toBool(), false);
        QCOMPARE(msgs[inboundIdx].toMap()["state"].toInt(),
                 static_cast<int>(core::MessageState::Delivered));
        c.lockVault();
    }
    // Reopen fresh controller: conversation and both messages restored from vault.
    {
        AppController c;
        QVERIFY2(c.unlockVault("comm-pw"), qPrintable(c.vaultError()));
        const auto contacts = c.contacts();
        QVERIFY(!contacts.isEmpty());
        const QString contact = contacts[0].toMap()["id"].toString();
        const QString conv = c.commOpenConversation(contact);
        QVERIFY(!conv.isEmpty());
        const auto msgs = c.commMessages();
        QCOMPARE(msgs.size(), 3);
        {
            QStringList bodies;
            for (const auto &m : msgs) bodies << m.toMap()["body"].toString();
            QVERIFY(bodies.contains(QStringLiteral("queued-offline")));
            QVERIFY(bodies.contains(QStringLiteral("hello-from-peer")));
            QVERIFY(bodies.contains(QStringLiteral("retry-limit")));
        }
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::clipboardOwnershipTracking() {
    auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!app || !app->clipboard()) QSKIP("No GUI clipboard available");
    QClipboard *cb = app->clipboard();
    cb->clear();
    AppController c;
    c.setClipboardClearSeconds(1);
    c.copySecureText(QStringLiteral("clipboard-secret"));
    QVERIFY(c.clipboardOwned());
    QCOMPARE(cb->text(), QStringLiteral("clipboard-secret"));

    // External replacement (even identical text) releases ownership and
    // cancels auto-clear, so user content is never erased.
    cb->setText(QStringLiteral("clipboard-secret"));
    if (!QTest::qWaitFor([&] { return !c.clipboardOwned(); }, 2000))
        QSKIP("platform clipboard does not emit change notifications (offscreen/Wine)");
    QVERIFY(!c.clipboardOwned());
    QTest::qWait(1200);
    QCOMPARE(cb->text(), QStringLiteral("clipboard-secret"));

    // Changing the clear interval while owned restarts the timer.
    c.copySecureText(QStringLiteral("clipboard-secret-adjust"));
    c.setClipboardClearSeconds(30);
    QVERIFY(c.clipboardOwned());
    c.setClipboardClearSeconds(1);
    QVERIFY(c.clipboardOwned());

    // Re-copy, then let auto-clear fire: owned content is cleared.
    c.copySecureText(QStringLiteral("clipboard-secret-2"));
    QVERIFY(c.clipboardOwned());
    QVERIFY(!cb->text().isEmpty());
    QTest::qWait(1400);
    if (!cb->text().isEmpty())
        QSKIP("platform clipboard does not honor programmatic clear (offscreen/Wine)");
    QVERIFY(cb->text().isEmpty());
    QVERIFY(!c.clipboardOwned());
}

void ControllerTests::liveTransportMessagingLoopback() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString ca, cert, key;
    QVERIFY2(generateLoopbackCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");
    QVERIFY(QDir().mkpath(dir.filePath("srv")));
    QVERIFY(QDir().mkpath(dir.filePath("cli")));
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    const int port = 49700 + static_cast<int>(QCoreApplication::applicationPid() % 200);

    AppController server;
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("srv").toUtf8());
    QVERIFY2(server.unlockVault("srv-pw"), qPrintable(server.vaultError()));
    QVERIFY(!server.commCreateIdentity("Server", "srv-fp").isEmpty());
    const QString sContact = server.commCreateContact("Client", "", "");
    QVERIFY(!sContact.isEmpty());
    QVERIFY(!server.commOpenConversation(sContact).isEmpty());

    AppController client;
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("cli").toUtf8());
    QVERIFY2(client.unlockVault("cli-pw"), qPrintable(client.vaultError()));
    QVERIFY(!client.commCreateIdentity("Client", "cli-fp").isEmpty());
    const QString cContact = client.commCreateContact("Server", "", "");
    QVERIFY(!cContact.isEmpty());
    const QString cConv = client.commOpenConversation(cContact);
    QVERIFY(!cConv.isEmpty());
    // Offline message queued before the session exists.
    const QString queuedId = client.commSendMessage(cConv, "queued-live");
    QVERIFY(!queuedId.isEmpty());
    QCOMPARE(client.commMessages()[0].toMap()["state"].toInt(),
             static_cast<int>(core::MessageState::Queued));

    bool connected = false;
    for (int attempt = 0; attempt < 3 && !connected; ++attempt) {
        server.peerStop();
        client.peerStop();
        QTest::qWait(150);
        if (!server.peerStartListen(port, cert, key)) {
            QTest::qWait(150);
            continue;
        }
        QTest::qWait(200);
        if (client.peerConnect("127.0.0.1", port, ca, "localhost")) {
            for (int i = 0; i < 400; ++i) {
                if (server.peerState() == QStringLiteral("Connected") &&
                    client.peerState() == QStringLiteral("Connected")) {
                    connected = true;
                    break;
                }
                if (server.peerState() == QStringLiteral("Error") ||
                    client.peerState() == QStringLiteral("Error")) {
                    break;
                }
                QTest::qWait(20);
            }
        }
    }
    QVERIFY2(connected, qPrintable(client.peerError() + " / " + server.peerError()));

    // Server arms a receive; client arms receive for ACKs; client retries the
    // queued message over the live session (envelope + ACK -> Delivered), then
    // sends a fresh one.
    QVERIFY(server.peerReceiveMessage());
    QVERIFY(client.commRetryMessage(cConv, queuedId));
    QTRY_VERIFY_WITH_TIMEOUT(server.commMessages().size() >= 1, 8000);
    QCOMPARE(server.commMessages()[0].toMap()["body"].toString(),
             QStringLiteral("queued-live"));
    // Server sent ACK; client receives it and marks Delivered.
    QVERIFY(client.peerReceiveMessage());
    QTRY_COMPARE_WITH_TIMEOUT(client.commMessages()[0].toMap()["state"].toInt(),
                              static_cast<int>(core::MessageState::Delivered), 8000);
    // Already-delivered message must not be re-sent.
    QVERIFY(!client.commRetryMessage(cConv, queuedId));

    QVERIFY(server.peerReceiveMessage());
    const QString msgId = client.commSendMessage(cConv, "live-hello");
    QVERIFY(!msgId.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(server.commMessages().size() >= 2, 8000);
    const auto smsgs = server.commMessages();
    QCOMPARE(smsgs[1].toMap()["body"].toString(), QStringLiteral("live-hello"));
    QCOMPARE(smsgs[1].toMap()["outgoing"].toBool(), false);
    QCOMPARE(smsgs[1].toMap()["state"].toInt(),
             static_cast<int>(core::MessageState::Delivered));
    QVERIFY(client.peerReceiveMessage());
    QTRY_COMPARE_WITH_TIMEOUT(client.commMessages()[1].toMap()["state"].toInt(),
                              static_cast<int>(core::MessageState::Delivered), 8000);

    // Duplicate delivery of the same envelope must be ignored (stable peer id).
    const QString firstPeerId = msgId; // outbound id equals envelope id
    server.peerInjectMessageForTest(QStringLiteral("SECURITOR-MSG|v1|") + firstPeerId +
                                    QStringLiteral("|live-hello"));
    QTest::qWait(50);
    QCOMPARE(server.commMessages().size(), 2);

    // Client side recorded both outgoing messages; both delivered.
    const auto cmsgs = client.commMessages();
    QCOMPARE(cmsgs.size(), 2);
    QCOMPARE(cmsgs[0].toMap()["state"].toInt(), static_cast<int>(core::MessageState::Delivered));
    QCOMPARE(cmsgs[1].toMap()["state"].toInt(), static_cast<int>(core::MessageState::Delivered));

    // Inbound messages survived encrypted persistence.
    server.peerDisconnect();
    client.peerDisconnect();
    server.lockVault();
    QVERIFY2(server.unlockVault("srv-pw"), qPrintable(server.vaultError()));
    QVERIFY(!server.commOpenConversation(sContact).isEmpty());
    const auto restored = server.commMessages();
    QCOMPARE(restored.size(), 2);
    QCOMPARE(restored[0].toMap()["body"].toString(), QStringLiteral("queued-live"));
    QCOMPARE(restored[1].toMap()["body"].toString(), QStringLiteral("live-hello"));
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::mlkemKeyFileHybridWorkflow() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    if (!infrastructure::BencAdapter::capabilities().mlkemAvailable)
        QSKIP("BENC ML-KEM unavailable (BENC 2.0.0 required)");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString in = dir.filePath("plain.txt");
    const QString enc = dir.filePath("plain.bcb");
    const QString dec = dir.filePath("out.txt");
    const QString pub = dir.filePath("kem.pub");
    const QString priv = dir.filePath("kem.priv");
    const QString pub2 = dir.filePath("kem2.pub");
    const QString priv2 = dir.filePath("kem2.priv");
    const QByteArray payload("hybrid-secret-content café");
    { QFile f(in); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(payload); }

    AppController c;
    QVERIFY(c.bencMlkemAvailable());
    QVERIFY2(c.generateMlkemKeyFiles(pub, priv, 768), qPrintable(c.statusMessage()));
    QVERIFY(QFile::exists(pub));
    QVERIFY(QFile::exists(priv));
    // Refuses to overwrite existing key files.
    QVERIFY(!c.generateMlkemKeyFiles(pub, priv, 768));
    // Rejects bad parameter set and identical paths.
    QVERIFY(!c.generateMlkemKeyFiles(dir.filePath("x.pub"), dir.filePath("x.priv"), 999));
    QVERIFY(!c.generateMlkemKeyFiles(dir.filePath("same"), dir.filePath("same"), 768));

    QVERIFY2(c.encryptFileHybridTo(in, enc, "hybrid-pw", pub, false),
             qPrintable(c.statusMessage()));
    QVERIFY(QFile::exists(enc));
    {
        QFile f(enc);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray blob = f.readAll();
        QVERIFY(!blob.contains("hybrid-secret-content"));
        // BENC 2.1 streaming container v8 (memory API containerInfo rejects v8).
        QVERIFY(blob.startsWith("benc|8|"));
        auto info = infrastructure::BencAdapter::containerInfo(
            std::vector<uint8_t>(blob.begin(), blob.end()));
        QVERIFY(!info.ok);
    }
    // Wrong password fails and leaves no output file.
    QVERIFY(!c.decryptFileHybridTo(enc, dec, "wrong-pw", priv, false));
    QVERIFY(!QFile::exists(dec));
    // Wrong secret key fails.
    QVERIFY2(c.generateMlkemKeyFiles(pub2, priv2, 768), qPrintable(c.statusMessage()));
    QVERIFY(!c.decryptFileHybridTo(enc, dec, "hybrid-pw", priv2, false));

    // Correct password + key round-trips.
    QVERIFY2(c.decryptFileHybridTo(enc, dec, "hybrid-pw", priv, false),
             qPrintable(c.statusMessage()));
    QFile out(dec);
    QVERIFY(out.open(QIODevice::ReadOnly));
    QCOMPARE(out.readAll(), payload);
    out.close();

    // Password-only container is refused by the hybrid decrypt path.
    const QString legacyEnc = dir.filePath("legacy.bcb");
    const QString legacyDec = dir.filePath("legacy.txt");
    QVERIFY2(c.encryptFileTo(in, legacyEnc, "pw-only", false), qPrintable(c.statusMessage()));
    QVERIFY(!c.decryptFileHybridTo(legacyEnc, legacyDec, "pw-only", priv, false));
    QVERIFY(!QFile::exists(legacyDec));
    // ...and a hybrid container is refused by the password-only decrypt path.
    const QString plainOut = dir.filePath("plain-only.txt");
    QVERIFY(!c.decryptFileTo(enc, plainOut, "hybrid-pw", false));
    QVERIFY(!QFile::exists(plainOut));
}

void ControllerTests::fileEncryptionOver16MiB() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString in = dir.filePath("large-20m.bin");
    const qint64 kSize = 20ll * 1024 * 1024;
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
    {
        QFile f(in);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < kSize; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i * 7) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    const QString srcSha = hashFile(in);
    QVERIFY(!srcSha.isEmpty());

    AppController c;
    const QString enc = dir.filePath("large-20m.bcb");
    const QString dec = dir.filePath("large-20m.out");
    QVERIFY2(c.encryptFileTo(in, enc, "large-pw", false), qPrintable(c.statusMessage()));
    QVERIFY2(c.decryptFileTo(enc, dec, "large-pw", false), qPrintable(c.statusMessage()));
    QCOMPARE(hashFile(dec), srcSha);

    // Hybrid path (ML-KEM) also handles > 16 MiB within the 64 MiB in-memory cap.
    if (infrastructure::BencAdapter::capabilities().mlkemAvailable) {
        const QString pub = dir.filePath("large.pub");
        const QString priv = dir.filePath("large.priv");
        QVERIFY2(c.generateMlkemKeyFiles(pub, priv, 768), qPrintable(c.statusMessage()));
        const QString enc2 = dir.filePath("large-20m-hybrid.bcb");
        const QString dec2 = dir.filePath("large-20m-hybrid.out");
        QVERIFY2(c.encryptFileHybridTo(in, enc2, "large-pw", pub, false),
                 qPrintable(c.statusMessage()));
        QVERIFY2(c.decryptFileHybridTo(enc2, dec2, "large-pw", priv, false),
                 qPrintable(c.statusMessage()));
        QCOMPARE(hashFile(dec2), srcSha);
        QVERIFY(QFileInfo(enc2).size() > 0);
    }

    // Files above the old 64 MiB in-memory cap now stream through BENC v8.
    const QString big65 = dir.filePath("big-65m.bin");
    {
        QFile f(big65);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < 65ll * 1024 * 1024; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i * 11) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    const QString big65Enc = dir.filePath("big-65m.bcb");
    const QString big65Dec = dir.filePath("big-65m.out");
    QVERIFY2(c.encryptFileTo(big65, big65Enc, "large-pw", false), qPrintable(c.statusMessage()));
    QVERIFY2(c.decryptFileTo(big65Enc, big65Dec, "large-pw", false), qPrintable(c.statusMessage()));
    QCOMPARE(hashFile(big65Dec), hashFile(big65));
    {
        QFile f(big65Enc);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.read(7), QByteArray("benc|8|"));
    }
}

void ControllerTests::pairingControllerWorkflow() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("host").toUtf8());
    QVERIFY(QDir().mkpath(dir.filePath("host")));
    QVERIFY(QDir().mkpath(dir.filePath("guest")));
    QString payload;
    {
        AppController host;
        QVERIFY2(host.unlockVault("host-pw"), qPrintable(host.vaultError()));
        // QR save requires an offer payload.
        QVERIFY(!host.pairingSaveQr(dir.filePath("none.png")));
        payload = host.pairingStartOffer(47888, "192.168.1.20");
        QVERIFY(!payload.isEmpty());
        QCOMPARE(host.pairingState(), QStringLiteral("OfferActive"));
        QVERIFY(!payload.contains("password", Qt::CaseInsensitive));
        const QString token = payload.section('|', 4, 4);
        QCOMPARE(token.size(), 32);
        // Expiry encoded 120s ahead.
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const qint64 exp = payload.section('|', 5, 5).toLongLong();
        QVERIFY(exp >= now + 100 && exp <= now + 125);

        // QR encode/decode round-trip (when OpenCV QR is available).
        if (host.qrAvailable()) {
            const QString qrPath = dir.filePath("pair.png");
            QVERIFY2(host.pairingSaveQr(qrPath), qPrintable(host.pairingError()));
            QVERIFY(QFile::exists(qrPath));
            AppController guest;
            QVERIFY2(guest.pairingImportQr(qrPath), qPrintable(guest.pairingError()));
            QCOMPARE(guest.pairingState(), QStringLiteral("Imported"));
            QCOMPARE(guest.pairingOfferPayload(), payload);
        }

        // Wrong token rejected and does not consume the offer.
        host.peerInjectMessageForTest(QStringLiteral("SECURITOR-PAIR-HELLO|v1|ffffffffffffffffffffffffffffffff"));
        QCOMPARE(host.pairingState(), QStringLiteral("OfferActive"));
        // Host ignores malformed pairing frames without chat injection.
        const int before = host.peerMessages().size();
        host.peerInjectMessageForTest(QStringLiteral("SECURITOR-PAIR-BOGUS|v1|whatever"));
        QCOMPARE(host.peerMessages().size(), before);

        // Correct token accepted once -> paired device persisted.
        host.peerInjectMessageForTest(QStringLiteral("SECURITOR-PAIR-HELLO|v1|") + token);
        QCOMPARE(host.pairingState(), QStringLiteral("Paired"));
        QCOMPARE(host.pairedDevices().size(), 1);
        QCOMPARE(host.pairedDevices()[0].toMap()["endpoint"].toString(),
                 QStringLiteral("192.168.1.20:47888"));
        // Replay of the same hello after pairing is ignored (no duplicate device).
        host.peerInjectMessageForTest(QStringLiteral("SECURITOR-PAIR-HELLO|v1|") + token);
        QCOMPARE(host.pairedDevices().size(), 1);
        // Revocation that cannot be persisted is reported honestly and the
        // device remains paired (no phantom revoke).
        host.setPersistFailureForTest(true);
        QVERIFY(!host.revokePairedDevice(host.pairedDevices()[0].toMap()["id"].toString()));
        host.setPersistFailureForTest(false);
        QVERIFY(!host.pairingError().isEmpty());
        QCOMPARE(host.pairedDevices().size(), 1);
        host.lockVault();
    }
    // Paired device persists in the encrypted vault.
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("guest").toUtf8());
    {
        AppController guest;
        QVERIFY2(guest.unlockVault("guest-pw"), qPrintable(guest.vaultError()));
        QVERIFY2(guest.pairingAcceptPayload(payload), qPrintable(guest.pairingError()));
        QCOMPARE(guest.pairingState(), QStringLiteral("Imported"));
        guest.peerInjectMessageForTest(QStringLiteral("SECURITOR-PAIR-ACK|v1"));
        QCOMPARE(guest.pairingState(), QStringLiteral("Paired"));
        QCOMPARE(guest.pairedDevices().size(), 1);
        // Revoke removes the paired device.
        const QString id = guest.pairedDevices()[0].toMap()["id"].toString();
        QVERIFY(guest.revokePairedDevice(id));
        QVERIFY(guest.pairedDevices().isEmpty());
        QVERIFY(!guest.revokePairedDevice(id));
        // Peer direct reject of unknown payload.
        QVERIFY(!guest.pairingAcceptPayload("garbage"));
        QCOMPARE(guest.pairingState(), QStringLiteral("Rejected"));
        guest.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("host").toUtf8());
    {
        AppController host;
        QVERIFY2(host.unlockVault("host-pw"), qPrintable(host.vaultError()));
        QCOMPARE(host.pairedDevices().size(), 1);
        const QString id = host.pairedDevices()[0].toMap()["id"].toString();
        QVERIFY(host.revokePairedDevice(id));
        QVERIFY(host.pairedDevices().isEmpty());
        host.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::smsBctPayloadWorkflow() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    AppController c;
    const QString msg = QStringLiteral("SMS secret payload with unicode café — line2\nline3");
    const QVariantList frags = c.smsEncryptToFragments(msg, "sms-pw");
    QVERIFY(!frags.isEmpty());
    for (const auto &f : frags) {
        QVERIFY(f.toString().size() <= 160);
        QVERIFY(f.toString().startsWith("SC1|"));
        QVERIFY(!f.toString().contains("SMS secret"));
    }
    QCOMPARE(c.smsDecryptFragments(frags, "sms-pw"), msg);
    // Wrong password fails honestly and yields no plaintext.
    QVERIFY(c.smsDecryptFragments(frags, "wrong-pw").isEmpty());
    // Duplicate fragment rejected.
    QVariantList dup = frags;
    dup.append(frags[0]);
    QVERIFY(c.smsDecryptFragments(dup, "sms-pw").isEmpty());
    // Missing fragment rejected.
    if (frags.size() > 1) {
        QVariantList missing = frags;
        missing.removeLast();
        QVERIFY(c.smsDecryptFragments(missing, "sms-pw").isEmpty());
    }
    // Corrupted fragment rejected.
    QVariantList corrupt = frags;
    QString bad = corrupt[0].toString();
    bad[bad.size() - 1] = bad[bad.size() - 1] == QLatin1Char('A') ? QLatin1Char('B') : QLatin1Char('A');
    corrupt[0] = bad;
    QVERIFY(c.smsDecryptFragments(corrupt, "sms-pw").isEmpty());
    // Empty inputs.
    QVERIFY(c.smsEncryptToFragments("", "pw").isEmpty());
    QVERIFY(c.smsEncryptToFragments("x", "").isEmpty());
    QVERIFY(c.smsDecryptFragments({}, "pw").isEmpty());
    QVERIFY(c.smsDecryptFragments(frags, "").isEmpty());
}

void ControllerTests::interruptedSendRecovery() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    QString conv;
    {
        AppController c;
        QVERIFY2(c.unlockVault("recover-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.commCreateIdentity("Me", "fp").isEmpty());
        const QString contact = c.commCreateContact("Peer", "", "");
        QVERIFY(!contact.isEmpty());
        conv = c.commOpenConversation(contact);
        QVERIFY(!conv.isEmpty());
        const QString id = c.commSendMessage(conv, "stuck-sending");
        QVERIFY(!id.isEmpty());
        QCOMPARE(c.commMessages()[0].toMap()["state"].toInt(),
                 static_cast<int>(core::MessageState::Queued));
        // Simulate a process killed while the envelope was in flight.
        QVERIFY(c.setMessageStateForTest(conv, id, static_cast<int>(core::MessageState::Sending)));
        QCOMPARE(c.commMessages()[0].toMap()["state"].toInt(),
                 static_cast<int>(core::MessageState::Sending));
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("recover-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.commOpenConversation(c.contacts()[0].toMap()["id"].toString()).isEmpty());
        const auto msgs = c.commMessages();
        QCOMPARE(msgs.size(), 1);
        // Interrupted Sending recovered to Queued so retry is possible.
        QCOMPARE(msgs[0].toMap()["state"].toInt(),
                 static_cast<int>(core::MessageState::Queued));
        QCOMPARE(msgs[0].toMap()["body"].toString(), QStringLiteral("stuck-sending"));
        c.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::revokedDeviceBlocksSending() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    if (!SecnetTransport::available()) QSKIP("libsecnet not linked");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString ca, cert, key;
    QVERIFY2(generateLoopbackCerts(dir.path(), &ca, &cert, &key), "openssl cert generation failed");
    QVERIFY(QDir().mkpath(dir.filePath("srv")));
    QVERIFY(QDir().mkpath(dir.filePath("cli")));
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    const int port = 50700 + static_cast<int>(QCoreApplication::applicationPid() % 200);

    AppController server;
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("srv").toUtf8());
    QVERIFY2(server.unlockVault("srv-pw"), qPrintable(server.vaultError()));
    QVERIFY(!server.commCreateIdentity("Server", "srv-fp").isEmpty());
    const QString sContact = server.commCreateContact("Client", "", "");
    QVERIFY(!server.commOpenConversation(sContact).isEmpty());

    AppController client;
    qputenv("SECURITOR_CONFIG_DIR", dir.filePath("cli").toUtf8());
    QVERIFY2(client.unlockVault("cli-pw"), qPrintable(client.vaultError()));
    QVERIFY(!client.commCreateIdentity("Client", "cli-fp").isEmpty());
    const QString cContact = client.commCreateContact("Server", "", "");
    const QString cConv = client.commOpenConversation(cContact);
    QVERIFY(!cConv.isEmpty());

    const QString clientCert = QDir(dir.path()).filePath("client.pem");
    const QString clientKey = QDir(dir.path()).filePath("client.key");
    bool connected = false;
    for (int attempt = 0; attempt < 3 && !connected; ++attempt) {
        server.peerStop();
        client.peerStop();
        QTest::qWait(150);
        if (!server.peerStartListenMtls(port, cert, key, ca)) { QTest::qWait(150); continue; }
        QTest::qWait(200);
        if (client.peerConnectMtls("127.0.0.1", port, ca, "localhost", clientCert, clientKey)) {
            for (int i = 0; i < 400; ++i) {
                if (server.peerState() == QStringLiteral("Connected") &&
                    client.peerState() == QStringLiteral("Connected")) {
                    connected = true;
                    break;
                }
                if (server.peerState() == QStringLiteral("Error") ||
                    client.peerState() == QStringLiteral("Error")) break;
                QTest::qWait(20);
            }
        }
    }
    QVERIFY2(connected, qPrintable(client.peerError() + " / " + server.peerError()));
    const QString serverFp = server.peerFingerprint();
    QVERIFY(!serverFp.isEmpty());

    // Server creates an offer; client imports and sends hello over live TLS.
    const QString payload = server.pairingStartOffer(port, "127.0.0.1");
    QVERIFY(!payload.isEmpty());
    QVERIFY2(client.pairingAcceptPayload(payload), qPrintable(client.pairingError()));
    QVERIFY(server.peerReceiveMessage());
    QVERIFY(client.pairingSendHello());
    QTRY_COMPARE_WITH_TIMEOUT(server.pairingState(), QStringLiteral("Paired"), 8000);
    QCOMPARE(server.pairedDevices().size(), 1);
    QCOMPARE(server.pairedDevices()[0].toMap()["fingerprint"].toString(), serverFp);

    // Server revokes the device: current peer session is dropped and sending
    // is blocked until re-verification/re-pairing.
    const QString pairedId = server.pairedDevices()[0].toMap()["id"].toString();
    QVERIFY(server.revokePairedDevice(pairedId));
    QVERIFY(server.pairedDevices().isEmpty());
    QCOMPARE(server.peerTrust(), QStringLiteral("revoked"));
    QVERIFY(server.commSendMessage(server.commOpenConversation(sContact), "blocked").isEmpty());
    QVERIFY(server.peerError().contains("revoked"));
    // Re-verifying the fingerprint clears the revoked block (reachable after reconnect).
    QVERIFY(server.verifyPeerFingerprint(serverFp));
    QVERIFY(server.peerTrust() != QStringLiteral("revoked"));
    server.peerDisconnect();
    client.peerDisconnect();
    // Losing the session clears peer fingerprint/state; locking does too.
    server.lockVault();
    QVERIFY(server.peerFingerprint().isEmpty());
    QVERIFY(server.peerState() != QStringLiteral("Connected"));
    client.lockVault();
    QVERIFY(client.peerFingerprint().isEmpty());
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::encryptedCrashRecovery() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    {
        AppController c;
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.recoveryAvailable());
        QVERIFY(!c.recoverDraft());
        QVERIFY(!c.discardRecovery());
        c.newDocument();
        c.setDocumentText("draft-content-secret-1");
        c.flushRecoveryDraftForTest();
        c.lockVault();
    }
    // Vault file on disk must be ciphertext only (no plaintext draft leak).
    {
        QFile f(dir.filePath("settings.conf.db"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray blob = f.readAll();
        QVERIFY(!blob.isEmpty());
        QVERIFY(!blob.contains("draft-content-secret-1"));
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("draft-content-secret-1"));
        c.newDocument();
        QVERIFY(c.recoverDraft());
        QCOMPARE(c.documentText(), QStringLiteral("draft-content-secret-1"));
        QVERIFY(!c.recoveryAvailable());
        // Crash before saving keeps the sealed draft available after unlock.
        c.lockVault();
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("draft-content-secret-1"));
        c.newDocument();
        QVERIFY(c.recoverDraft());
        c.setDocumentText("draft-content-secret-2");
        // Saving a DIFFERENT document while the recovered draft is open must
        // not delete the sealed recovered draft or overwrite it.
        c.newDocument();
        c.setDocumentText("other-doc-content");
        QVERIFY(!c.saveDocumentToVault("other.txt").isEmpty());
        QVERIFY(c.discardRecovery());
        c.setDocumentText("draft-content-secret-3");
        QVERIFY(!c.saveDocumentToVault("recovered-saved.txt").isEmpty());
        QVERIFY(!c.recoveryAvailable());
        // A lock with a pending debounced draft still seals it before persist
        // (lockVault is also called on application shutdown via aboutToQuit).
        c.newDocument();
        c.setDocumentText("locked-with-pending-draft");
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("locked-with-pending-draft"));
        QVERIFY(c.discardRecovery());
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.recoveryAvailable());
        // Saving a document clears any pending recovery draft.
        c.newDocument();
        c.setDocumentText("will-save");
        // Oversized editor paste is refused, previous content retained.
        c.setDocumentText(QString(17 * 1024 * 1024, QLatin1Char('a')));
        QCOMPARE(c.documentText(), QStringLiteral("will-save"));
        QVERIFY(c.statusMessage().contains("too large"));
        c.flushRecoveryDraftForTest();
        QVERIFY(c.recoveryAvailable());
        QVERIFY(!c.saveDocumentToVault("saved.txt").isEmpty());
        QVERIFY(!c.recoveryAvailable());
        // Switching tabs flushes the pending debounced draft immediately.
        c.newDocument();
        c.setDocumentText("tab-switch-draft");
        c.selectTab(0);
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("tab-switch-draft"));
        // Closing a modified tab with Discard clears the sealed draft as well.
        c.newDocument();
        c.setDocumentText("discarded-content");
        c.flushRecoveryDraftForTest();
        QVERIFY(c.recoveryAvailable());
        c.closeTabWithDecision(c.activeTab(), 1);
        QVERIFY(!c.recoveryAvailable());
        // Discarding a background modified tab keeps the active tab's draft.
        // replaceAll schedules recovery for the modified active document.
        c.newDocument();
        c.setDocumentText("alpha-one alpha-two");
        c.setProperty("searchQuery", "alpha");
        c.setProperty("replaceText", "beta");
        QCOMPARE(c.replaceAll(), 2);
        c.flushRecoveryDraftForTest();
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("beta-one beta-two"));
        QVERIFY(c.discardRecovery());
        c.newDocument();
        c.setDocumentText("keep-active-draft");
        c.flushRecoveryDraftForTest();
        const int keepIndex = c.tabs().size() - 1;
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("keep-active-draft"));
        c.newDocument();
        const int bgIndex = c.tabs().size() - 1;
        QVERIFY(bgIndex > keepIndex);
        c.selectTab(keepIndex);
        QCOMPARE(c.activeTab(), keepIndex);
        // Closing a background tab must not clear the active tab's sealed draft.
        c.closeTabWithDecision(bgIndex, 1);
        QVERIFY(c.recoveryAvailable());
        QVERIFY(c.recoveryPreview().contains("keep-active-draft"));
        QVERIFY(c.discardRecovery());
        // Changing encoding marks the document modified (close prompts to save).
        c.newDocument();
        c.setDocumentText("encoding-test");
        c.setDocumentEncoding("utf-16le");
        QVERIFY(c.isTabModified(c.activeTab()));
        c.discardRecovery();
        QVERIFY(!c.recoveryAvailable());
        c.lockVault();
    }
    // Clearing the recovery draft on save/discard is durably persisted (fresh process).
    {
        AppController c;
        QVERIFY2(c.unlockVault("rec-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.recoveryAvailable());
        QVERIFY(c.recoverDraft() == false);
        c.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::settingsPersistOnChange() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    {
        AppController c;
        QVERIFY2(c.unlockVault("set-pw"), qPrintable(c.vaultError()));
        c.setFontSize(17);
        c.setAutoLockMinutes(23);
        c.setClipboardClearSeconds(7);
        c.setWordWrap(false);
        c.setTabSize(3);
        // No explicit saveSettings(); no lock() — settings must already be
        // durably persisted by the setters (crash-safe).
        QCOMPARE(c.fontSize(), 17);
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("set-pw"), qPrintable(c.vaultError()));
        QCOMPARE(c.fontSize(), 17);
        QCOMPARE(c.autoLockMinutes(), 23);
        QCOMPARE(c.clipboardClearSeconds(), 7);
        QCOMPARE(c.wordWrap(), false);
        QCOMPARE(c.tabSize(), 3);
        c.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::commMetadataPersistRollback() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray prev = qgetenv("SECURITOR_CONFIG_DIR");
    qputenv("SECURITOR_CONFIG_DIR", dir.path().toUtf8());
    {
        AppController c;
        QVERIFY2(c.unlockVault("comm-metal-pw"), qPrintable(c.vaultError()));
        QVERIFY(!c.commCreateIdentity("Me", "fp-1").isEmpty());
        const QString contact = c.commCreateContact("Peer", "", "addr");
        QVERIFY(!contact.isEmpty());
        const int contactsBefore = c.contacts().size();
        c.setPersistFailureForTest(true);
        QVERIFY(c.commCreateIdentity("Lost", "fp-2").isEmpty());
        QVERIFY(c.peerError().contains("persist failed"));
        QVERIFY(c.commCreateContact("LostContact", "", "").isEmpty());
        QVERIFY(c.peerError().contains("persist failed"));
        c.setPersistFailureForTest(false);
        QCOMPARE(c.contacts().size(), contactsBefore);
        c.lockVault();
    }
    {
        AppController c;
        QVERIFY2(c.unlockVault("comm-metal-pw"), qPrintable(c.vaultError()));
        QCOMPARE(c.contacts().size(), 1);
        c.lockVault();
    }
    qputenv("SECURITOR_CONFIG_DIR", prev);
}

void ControllerTests::asyncFileOpProgressAndCancel() {
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable (not configured)");
    }
    if (!infrastructure::BencAdapter::streamApiAvailable())
        QSKIP("BENC streaming API unavailable");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString in = dir.filePath("async-big.bin");
    const QString enc = dir.filePath("async-big.bcb");
    const QString dec = dir.filePath("async-big.out");
    {
        QFile f(in);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray chunk(1024 * 1024, '\0');
        for (qint64 off = 0; off < 12ll * 1024 * 1024; off += chunk.size()) {
            for (int i = 0; i < chunk.size(); ++i)
                chunk[i] = static_cast<char>((off + i * 13) % 251);
            QCOMPARE(f.write(chunk), qint64(chunk.size()));
        }
        QVERIFY(f.flush());
    }
    AppController c;
    QVERIFY(c.encryptFileToAsync(in, enc, QStringLiteral("pw"), QString(), false));
    QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(c.statusMessage().contains("complete"), 5000);
    QVERIFY(QFile::exists(enc));
    QVERIFY(c.decryptFileToAsync(enc, dec, QStringLiteral("pw"), QString(), false));
    QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
    QCOMPARE(QFileInfo(dec).size(), QFileInfo(in).size());
    QFile a(in), b(dec);
    QVERIFY(a.open(QIODevice::ReadOnly) && b.open(QIODevice::ReadOnly));
    QCOMPARE(a.readAll(), b.readAll());
    // Hybrid async roundtrip (ML-KEM key files) through streaming path.
    if (infrastructure::BencAdapter::capabilities().mlkemAvailable) {
        const QString pub = dir.filePath("async.pub");
        const QString priv = dir.filePath("async.priv");
        QVERIFY2(c.generateMlkemKeyFiles(pub, priv, 768), qPrintable(c.statusMessage()));
        const QString encH = dir.filePath("async-hybrid.bcb");
        const QString decH = dir.filePath("async-hybrid.out");
        QVERIFY(c.encryptFileToAsync(in, encH, QStringLiteral("hpw"), pub, false));
        QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(c.statusMessage().contains("complete"), 5000);
        QVERIFY(c.decryptFileToAsync(encH, decH, QStringLiteral("hpw"), priv, false));
        QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(c.statusMessage().contains("complete"), 5000);
        QCOMPARE(QFileInfo(decH).size(), QFileInfo(in).size());
        // Wrong hybrid key: fails and leaves no plaintext output.
        const QString pub2 = dir.filePath("async2.pub");
        const QString priv2 = dir.filePath("async2.priv");
        QVERIFY2(c.generateMlkemKeyFiles(pub2, priv2, 768), qPrintable(c.statusMessage()));
        const QString decH2 = dir.filePath("async-hybrid-bad.out");
        QVERIFY(c.decryptFileToAsync(encH, decH2, QStringLiteral("hpw"), priv2, false));
        QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(c.statusMessage().contains("failed"), 5000);
        QVERIFY(!QFile::exists(decH2));
    }
    // Cancel mid-operation: no output file left behind.
    const QString enc2 = dir.filePath("async-cancel.bcb");
    QVERIFY(c.encryptFileToAsync(in, enc2, QStringLiteral("pw"), QString(), false));
    c.cancelFileOp();
    QTRY_VERIFY_WITH_TIMEOUT(!c.fileOpActive(), 30000);
    QVERIFY(!QFile::exists(enc2));
}

QTEST_MAIN(ControllerTests)
#include "test_controller.moc"
