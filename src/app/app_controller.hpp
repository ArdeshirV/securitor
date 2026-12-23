#pragma once

#include "securitor/core/document_session.hpp"
#include "securitor/core/recent_files.hpp"
#include "securitor/core/settings_store_sqlite.hpp"
#include "securitor/core/recent_files_store_sqlite.hpp"
#include "securitor/core/settings.hpp"
#include "securitor/core/text_document.hpp"
#include "securitor/core/workspace_model.hpp"
#include "securitor/core/communication_model.hpp"
#include "securitor/core/communication_store_sqlite.hpp"
#include "securitor/core/workspace_store_sqlite.hpp"
#include "securitor/core/document_store_sqlite.hpp"
#include "securitor/core/clipboard_guard.hpp"
#include "securitor/core/pairing.hpp"
#include "securitor/core/pairing_store_sqlite.hpp"
#include "securitor/core/secure_database.hpp"
#include "securitor/infrastructure/secnet_transport.hpp"

#include <QObject>
#include <QTimer>
#include <QDateTime>
#include <QClipboard>
#include <QPointer>
#include "keyring.hpp"
#include <QString>
#include <QVariantList>
#include <vector>
#include <map>
#include <memory>
#include <memory>

using securitor::core::Settings;
using securitor::core::SettingsStoreSqlite;
using securitor::core::TextDocument;
using securitor::core::DocumentSession;
using securitor::core::RecentFiles;
using securitor::core::RecentFilesStoreSqlite;
using securitor::core::WorkspaceModel;
using securitor::core::WorkspaceNode;
using securitor::core::TextEncoding;
using securitor::core::CommunicationModel;
using securitor::core::CommunicationStoreSqlite;
using securitor::core::WorkspaceStoreSqlite;
using securitor::core::DocumentStoreSqlite;
using securitor::core::ClipboardGuard;
using securitor::core::PairingManager;
using securitor::core::PairedDevice;
using securitor::core::PairingStoreSqlite;
using securitor::core::SecureDatabase;
using securitor::infrastructure::SecnetTransport;

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY settingsChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY settingsChanged)
    Q_PROPERTY(bool wordWrap READ wordWrap WRITE setWordWrap NOTIFY settingsChanged)
    Q_PROPERTY(int tabSize READ tabSize WRITE setTabSize NOTIFY settingsChanged)
    Q_PROPERTY(int autoLockMinutes READ autoLockMinutes WRITE setAutoLockMinutes NOTIFY settingsChanged)
    Q_PROPERTY(int clipboardClearSeconds READ clipboardClearSeconds WRITE setClipboardClearSeconds NOTIFY settingsChanged)
    Q_PROPERTY(QString documentText READ documentText WRITE setDocumentText NOTIFY documentChanged)
    Q_PROPERTY(bool recoveryAvailable READ recoveryAvailable NOTIFY recoveryChanged)
    Q_PROPERTY(QString recoveryName READ recoveryName NOTIFY recoveryChanged)
    Q_PROPERTY(QString recoveryPreview READ recoveryPreview NOTIFY recoveryChanged)
    Q_PROPERTY(QString documentPath READ documentPath NOTIFY documentChanged)
    Q_PROPERTY(QString documentState READ documentState NOTIFY documentChanged)
    Q_PROPERTY(QString documentError READ documentError NOTIFY documentChanged)
    Q_PROPERTY(QString documentEncoding READ documentEncoding WRITE setDocumentEncoding NOTIFY documentChanged)
    Q_PROPERTY(int cursorLine READ cursorLine NOTIFY cursorChanged)
    Q_PROPERTY(int searchMatchStart READ searchMatchStart NOTIFY searchMatchChanged)
    Q_PROPERTY(int searchMatchLength READ searchMatchLength NOTIFY searchMatchChanged)
    Q_PROPERTY(int cursorColumn READ cursorColumn NOTIFY cursorChanged)
    Q_PROPERTY(int wordCount READ wordCount NOTIFY documentChanged)
    Q_PROPERTY(int charCount READ charCount NOTIFY documentChanged)
    Q_PROPERTY(int lineCount READ lineCount NOTIFY documentChanged)
    Q_PROPERTY(QVariantList tabs READ tabs NOTIFY tabsChanged)
    Q_PROPERTY(int activeTab READ activeTab NOTIFY tabsChanged)
    Q_PROPERTY(QString markdownHtml READ markdownHtml NOTIFY documentChanged)
    Q_PROPERTY(QVariantList recentFiles READ recentFilesForQml NOTIFY recentFilesChanged)
    Q_PROPERTY(QString searchQuery MEMBER searchQuery_ NOTIFY searchChanged)
    Q_PROPERTY(bool searchCaseSensitive MEMBER searchCaseSensitive_ NOTIFY searchChanged)
    Q_PROPERTY(bool searchWholeWord MEMBER searchWholeWord_ NOTIFY searchChanged)
    Q_PROPERTY(bool searchRegex MEMBER searchRegex_ NOTIFY searchChanged)
    Q_PROPERTY(QString replaceText MEMBER replaceText_ NOTIFY searchChanged)
    Q_PROPERTY(bool searchWrap MEMBER searchWrap_ NOTIFY searchChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString bencStatus READ bencStatus CONSTANT)
    Q_PROPERTY(QString bencDetail READ bencDetail CONSTANT)
    Q_PROPERTY(bool bencMlkemAvailable READ bencMlkemAvailable CONSTANT)
    Q_PROPERTY(QString secnetStatus READ secnetStatus CONSTANT)
    Q_PROPERTY(QString secnetDetail READ secnetDetail CONSTANT)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool vaultLocked READ vaultLocked NOTIFY vaultChanged)
    Q_PROPERTY(QString vaultError READ vaultError NOTIFY vaultChanged)
    Q_PROPERTY(QVariantList vaultDocuments READ vaultDocuments NOTIFY vaultChanged)
    Q_PROPERTY(bool keyringAvailable READ keyringAvailable CONSTANT)
    Q_PROPERTY(bool workspaceFileOpen READ workspaceFileOpen NOTIFY documentChanged)
    Q_PROPERTY(QVariantList workspaceItems READ workspaceItems NOTIFY workspaceChanged)
    Q_PROPERTY(QVariantList workspaceBreadcrumb READ workspaceBreadcrumb NOTIFY workspaceChanged)
    Q_PROPERTY(QString workspaceError READ workspaceError NOTIFY workspaceChanged)
    Q_PROPERTY(qulonglong workspaceTotalSize READ workspaceTotalSize NOTIFY workspaceChanged)
    Q_PROPERTY(QString workspaceSearchQuery READ workspaceSearchQuery WRITE setWorkspaceSearchQuery NOTIFY workspaceChanged)
    Q_PROPERTY(bool workspaceEncrypted READ workspaceEncrypted CONSTANT)
    Q_PROPERTY(bool peerAvailable READ peerAvailable CONSTANT)
    Q_PROPERTY(QString peerState READ peerState NOTIFY peerChanged)
    Q_PROPERTY(QString peerFingerprint READ peerFingerprint NOTIFY peerChanged)
    Q_PROPERTY(QVariantList peerMessages READ peerMessages NOTIFY peerChanged)
    Q_PROPERTY(QString peerError READ peerError NOTIFY peerChanged)
    Q_PROPERTY(QString peerTrust READ peerTrust NOTIFY peerChanged)
    Q_PROPERTY(QVariantList identities READ identities NOTIFY commChanged)
    Q_PROPERTY(QVariantList contacts READ contacts NOTIFY commChanged)
    Q_PROPERTY(QVariantList commMessages READ commMessages NOTIFY commChanged)
    Q_PROPERTY(QString commActiveConversation READ commActiveConversationId NOTIFY commChanged)
    Q_PROPERTY(QVariantList discoveredPeers READ discoveredPeers NOTIFY peerChanged)
    Q_PROPERTY(QString pairingState READ pairingState NOTIFY peerChanged)
    Q_PROPERTY(QString pairingError READ pairingError NOTIFY peerChanged)
    Q_PROPERTY(QString pairingOfferPayload READ pairingOfferPayload NOTIFY peerChanged)
    Q_PROPERTY(QVariantList pairedDevices READ pairedDevices NOTIFY peerChanged)
    Q_PROPERTY(bool qrAvailable READ qrAvailable CONSTANT)
    Q_PROPERTY(bool smsTransportAvailable READ smsTransportAvailable CONSTANT)
    Q_PROPERTY(QString smsTransportReason READ smsTransportReason CONSTANT)
    Q_PROPERTY(bool fileOpActive READ fileOpActive NOTIFY fileOpChanged)
    Q_PROPERTY(double fileOpProgress READ fileOpProgress NOTIFY fileOpChanged)
    Q_PROPERTY(QString fileOpLabel READ fileOpLabel NOTIFY fileOpChanged)
    Q_PROPERTY(QString discoveryStatus READ discoveryStatus NOTIFY peerChanged)
    Q_PROPERTY(bool peerTransferActive READ peerTransferActive NOTIFY peerChanged)
    Q_PROPERTY(double peerTransferProgress READ peerTransferProgress NOTIFY peerChanged)
    Q_PROPERTY(QString peerTransferState READ peerTransferState NOTIFY peerChanged)

public:
    ~AppController();
    explicit AppController(QObject *parent = nullptr);

    QString theme() const { return QString::fromStdString(settings_.theme); }
    void setTheme(const QString &v);
    int fontSize() const { return settings_.fontSize; }
    void setFontSize(int v);
    bool wordWrap() const { return settings_.wordWrap; }
    void setWordWrap(bool v);
    int tabSize() const { return settings_.tabSize; }
    void setTabSize(int v);
    int autoLockMinutes() const { return settings_.autoLockMinutes; }
    void setAutoLockMinutes(int v);
    int clipboardClearSeconds() const { return settings_.clipboardClearSeconds; }
    void setClipboardClearSeconds(int v);

    QString documentText() const;
    void setDocumentText(const QString &v);
    QString documentPath() const;
    QString documentState() const;
    QString documentError() const;
    QString documentEncoding() const;
    void setDocumentEncoding(const QString &encoding);
    int wordCount() const;
    int charCount() const;
    int lineCount() const;

    QString searchQuery_;
    QString replaceText_;
    bool searchCaseSensitive_ = false;
    bool searchWholeWord_ = false;
    bool searchRegex_ = false;
    bool searchWrap_ = true;

    QString statusMessage() const { return statusMessage_; }
    QString bencStatus() const;
    QString bencDetail() const;
    bool bencMlkemAvailable() const;
    QString secnetStatus() const;
    QString secnetDetail() const;
    QString appVersion() const;

    Q_INVOKABLE bool unlockVault(const QString &password);
    Q_INVOKABLE bool rememberVaultPassword(const QString &password);
    Q_INVOKABLE bool unlockVaultFromKeyring();
    Q_INVOKABLE void forgetVaultPassword();
    bool keyringAvailable() const { return Keyring::available(); }
    Q_INVOKABLE void lockVault();
    Q_INVOKABLE void notifyUserActivity();
    Q_INVOKABLE void copySecureText(const QString &text);
    Q_INVOKABLE void clearClipboardNow();
    bool clipboardOwned() const { return clipboardGuard_.owned(); }
    Q_INVOKABLE void setAutoLockOverrideMs(int ms);
    // Test-only failure injection for vault persistence.
    // Test-only: inject an inbound transport message through the same path as the timer.
    Q_INVOKABLE void peerInjectMessageForTest(const QString &text);
    Q_INVOKABLE void setPersistFailureForTest(bool fail);
    Q_INVOKABLE void setSealFailureForTest(bool fail);
    Q_INVOKABLE void setUnsealFailureForTest(bool fail);
    Q_INVOKABLE void setWorkspaceWriteFailureForTest();
    Q_INVOKABLE bool setMessageStateForTest(const QString &conversationId,
                                           const QString &messageId, int state);
    Q_INVOKABLE bool setMessageRetryCountForTest(const QString &conversationId,
                                                 const QString &messageId, int count);
    bool vaultLocked() const { return !vault_.isOpen(); }
    QString vaultError() const { return vaultError_; }
    Q_INVOKABLE QString saveDocumentToVault(const QString &name);
    Q_INVOKABLE bool openVaultDocument(const QString &id);
    Q_INVOKABLE bool removeVaultDocument(const QString &id);
    QVariantList vaultDocuments() const;
    Q_INVOKABLE bool saveSettings();
    Q_INVOKABLE bool openDocument(const QString &path);
    Q_INVOKABLE bool saveDocument();
    Q_INVOKABLE bool saveDocumentAs(const QString &path);
    Q_INVOKABLE bool saveDocumentAsForced(const QString &path);
    Q_INVOKABLE void newDocument();
    // Encrypted crash recovery: sealed draft kept inside the vault snapshot only.
    Q_INVOKABLE bool recoverDraft();
    Q_INVOKABLE bool discardRecovery();
    Q_INVOKABLE void flushRecoveryDraftForTest();
    bool recoveryAvailable() const { return recoveryAvailable_; }
    QString recoveryName() const { return recoveryName_; }
    QString recoveryPreview() const { return recoveryPreview_; }
    Q_INVOKABLE void selectTab(int index);
    Q_INVOKABLE void closeTab(int index);
    Q_INVOKABLE bool isTabModified(int index) const;
    Q_INVOKABLE void closeTabWithDecision(int index, int decision);
    QVariantList tabs() const;
    QString markdownHtml() const;
    int activeTab() const { return session_.activeIndex(); }
    Q_INVOKABLE bool goToLine(int lineNumber);
    Q_INVOKABLE void updateCursor(int offset);
    int cursorLine() const { return cursorLine_; }
    int searchMatchStart() const { return searchMatchStart_; }
    int searchMatchLength() const { return searchMatchLength_; }
    int cursorColumn() const { return cursorColumn_; }
    Q_INVOKABLE bool findNext();
    Q_INVOKABLE bool findPrevious();
    Q_INVOKABLE int replaceAll();
    Q_INVOKABLE QVariantList findAllMatches() const;
    Q_INVOKABLE void addRecentFile(const QString &path, const QString &type);
    Q_INVOKABLE void removeRecentFile(const QString &path);
    Q_INVOKABLE bool togglePinRecentFile(const QString &path);
    Q_INVOKABLE void clearRecentFiles();
    Q_INVOKABLE QVariantList searchRecentFiles(const QString &query);
    Q_INVOKABLE bool encryptFileTo(const QString &inputPath, const QString &outputPath,
                                   const QString &password, bool overwriteApproved);
    Q_INVOKABLE bool decryptFileTo(const QString &inputPath, const QString &outputPath,
                                   const QString &password, bool overwriteApproved);
    // FIPS 203 ML-KEM key generation (BENC 2.0.0) and hybrid (password + ML-KEM) file encryption.
    Q_INVOKABLE bool generateMlkemKeyFiles(const QString &publicKeyPath,
                                           const QString &secretKeyPath, int paramSetBits);
    Q_INVOKABLE bool encryptFileToAsync(const QString &inputPath, const QString &outputPath,
                                       const QString &password, const QString &publicKeyPath = QString(),
                                       bool overwriteApproved = false);
    Q_INVOKABLE bool decryptFileToAsync(const QString &inputPath, const QString &outputPath,
                                       const QString &password, const QString &secretKeyPath = QString(),
                                       bool overwriteApproved = false);
    Q_INVOKABLE void cancelFileOp();
    bool fileOpActive() const;
    double fileOpProgress() const;
    QString fileOpLabel() const;
    Q_INVOKABLE bool encryptFileHybridTo(const QString &inputPath, const QString &outputPath,
                                         const QString &password, const QString &publicKeyPath,
                                         bool overwriteApproved);
    Q_INVOKABLE bool decryptFileHybridTo(const QString &inputPath, const QString &outputPath,
                                         const QString &password, const QString &secretKeyPath,
                                         bool overwriteApproved);
    // SMS bridge payload layer: BENC text container (.bct) fragmented for SMS.
    // No OS SMS transport here; caller must show an explicit confirmation before sending.
    bool smsTransportAvailable() const { return false; }
    QString smsTransportReason() const {
        return tr("OS SMS sending is not implemented: Android requires SEND_SMS runtime "
                  "permission and distributor policy review, iOS exposes no SMS sending API, "
                  "and desktop platforms have no SMS transport. Copy the SC1 fragments "
                  "manually into an SMS app.");
    }
    Q_INVOKABLE QVariantList smsEncryptToFragments(const QString &plaintext,
                                                  const QString &password);
    Q_INVOKABLE QString smsDecryptFragments(const QVariantList &fragments,
                                            const QString &password);
    Q_INVOKABLE QVariantList fileCryptoPreflight(const QString &kind, const QString &inputPath,
                                                 const QString &outputPath, bool overwriteApproved) const;
    Q_INVOKABLE void workspaceOpenFolder(const QString &id);
    Q_INVOKABLE bool workspaceUp();
    Q_INVOKABLE bool workspaceCreateFolder(const QString &name);
    Q_INVOKABLE bool workspaceCreateFile(const QString &name, double sizeBytes);
    Q_INVOKABLE bool workspaceRename(const QString &id, const QString &newName);
    Q_INVOKABLE bool workspaceDelete(const QString &id);
    Q_INVOKABLE bool workspaceMove(const QString &id, const QString &targetFolderId);
    Q_INVOKABLE bool workspaceImportFile(const QString &name, const QString &sourcePath);
    Q_INVOKABLE bool workspaceOpenFile(const QString &id);
    Q_INVOKABLE bool workspaceSaveFile();
    Q_INVOKABLE bool workspaceIsFile(const QString &id) const;
    Q_INVOKABLE QString workspaceCopy(const QString &id, const QString &targetFolderId);
    QVariantList workspaceFolders() const;
    Q_INVOKABLE void workspaceSetSort(const QString &key, bool ascending);
    Q_INVOKABLE bool peerStartListen(int port, const QString &certFile, const QString &keyFile);
    Q_INVOKABLE bool peerStartListenMtls(int port, const QString &certFile,
                                         const QString &keyFile, const QString &caFile);
    Q_INVOKABLE bool peerConnectMtls(const QString &host, int port, const QString &caFile,
                                    const QString &serverName, const QString &clientCertFile,
                                    const QString &clientKeyFile);
    Q_INVOKABLE bool peerConnect(const QString &host, int port, const QString &caFile,
                                 const QString &serverName);
    Q_INVOKABLE bool peerConnectPinned(const QString &host, int port, const QString &caFile,
                                       const QString &serverName, const QString &pinnedFingerprint);
    Q_INVOKABLE QString pairingCode() const;
    // Secure QR pairing (short-lived one-time token over TLS; no long-term secrets in payload).
    Q_INVOKABLE QString pairingStartOffer(int port, const QString &hostOverride);
    Q_INVOKABLE void pairingCancelOffer();
    QString pairingOfferPayload() const { return QString::fromStdString(pairing_.payload()); }
    Q_INVOKABLE bool pairingSaveQr(const QString &imagePath);
    Q_INVOKABLE bool pairingImportQr(const QString &imagePath);
    Q_INVOKABLE bool pairingAcceptPayload(const QString &payload);
    Q_INVOKABLE bool pairingSendHello();
    QVariantList pairedDevices() const;
    Q_INVOKABLE bool revokePairedDevice(const QString &id);
    QString pairingState() const;
    QString pairingError() const { return pairingError_; }
    bool qrAvailable() const;
    Q_INVOKABLE bool peerSend(const QString &text);
    Q_INVOKABLE bool peerReceiveMessage();
    void handleInboundPeerMessage(const QString &text);
    Q_INVOKABLE bool peerSendFile(const QString &path);
    Q_INVOKABLE bool peerReceiveFile(const QString &dir);
    Q_INVOKABLE bool peerSendFileAsync(const QString &path);
    Q_INVOKABLE bool peerReceiveFileAsync(const QString &dir);
    Q_INVOKABLE bool peerPauseTransfer();
    Q_INVOKABLE bool peerResumeTransfer();
    Q_INVOKABLE bool peerCancelTransfer();
    bool peerTransferActive() const;
    double peerTransferProgress() const;
    QString peerTransferState() const;
    Q_INVOKABLE void peerDisconnect();
    Q_INVOKABLE bool verifyPeerFingerprint(const QString &expected);
    Q_INVOKABLE bool reconnectToLastPeer();
    Q_INVOKABLE void peerStop();
    Q_INVOKABLE bool peerStartDiscovery(int discoveryPort, int servicePort, const QString &peerId);
    Q_INVOKABLE void peerStopDiscovery();
    Q_INVOKABLE bool peerStartRelay(int port, const QString &secret);
    Q_INVOKABLE void peerStopRelay();
    Q_INVOKABLE bool peerConnectRelay(const QString &host, int port, const QString &room,
                                      const QString &caFile, const QString &certFile,
                                      const QString &keyFile, bool tlsIsServer,
                                      const QString &secret);
    QVariantList discoveredPeers() const;
    QString discoveryStatus() const { return discoveryStatus_; }
    Q_INVOKABLE QString commCreateIdentity(const QString &name, const QString &fingerprint);
    Q_INVOKABLE QString commCreateContact(const QString &name, const QString &identityId,
                                          const QString &address);
    Q_INVOKABLE bool commVerifyIdentity(const QString &id);
    Q_INVOKABLE bool commSetTrusted(const QString &contactId, bool trusted);
    Q_INVOKABLE QString commOpenConversation(const QString &contactId);
    Q_INVOKABLE QString commSendMessage(const QString &conversationId, const QString &body);
    Q_INVOKABLE bool commRetryMessage(const QString &conversationId, const QString &messageId);
    bool peerAvailable() const;
    QString peerState() const { return peerState_; }
    QString peerFingerprint() const { return peerFingerprint_; }
    QVariantList peerMessages() const { return peerMessages_; }
    QString peerError() const { return peerError_; }
    QString peerTrust() const { return peerTrust_; }
    QVariantList identities() const;
    QVariantList contacts() const;
    QVariantList commMessages() const;
    QString commActiveConversationId() const { return QString::fromStdString(commActiveConversation_); }
    QString workspaceSearchQuery() const { return workspaceSearchQuery_; }
    void setWorkspaceSearchQuery(const QString &q);
    QVariantList workspaceItems() const;
    QVariantList workspaceBreadcrumb() const;
    QString workspaceError() const { return workspaceError_; }
    qulonglong workspaceTotalSize() const { return workspace_.totalSize(); }
    bool workspaceEncrypted() const { return true; }
    bool workspaceFileOpen() const { return !workspaceFileId_.isEmpty(); }
    RecentFiles recentFiles() const;
    QVariantList recentFilesForQml() const;

signals:
    void settingsChanged();
    void documentChanged();
    void recoveryChanged();
    void fileOpChanged();
    void tabsChanged();
    void recentFilesChanged();
    void searchChanged();
    void statusMessageChanged();
    void cursorMoveRequested(int position);
    void cursorChanged();
    void searchMatchChanged();
    void workspaceChanged();
    void peerChanged();
    void commChanged();
    void vaultChanged();

private:
    void setStatus(const QString &msg);
    void resetTransientState();
    bool saveDocumentAsForcedImpl(const QString &path, bool force);
    bool saveRecentFiles(std::string *error = nullptr);
    bool saveCommMetadata(std::string *error = nullptr);
    bool saveWorkspace(std::string *error = nullptr);
    void scheduleAutoLock();

    Settings settings_;
    SecureDatabase vault_;
    std::unique_ptr<SettingsStoreSqlite> settingsStore_;
    DocumentSession session_;
    std::unique_ptr<RecentFilesStoreSqlite> recentFilesStore_;
    RecentFiles recentFilesCache_;
    QString statusMessage_;
    int cursorLine_ = 1;
    int cursorColumn_ = 1;
    int searchMatchStart_ = -1;
    int searchMatchLength_ = 0;
    WorkspaceModel workspace_;
    std::string workspaceFolderId_;
    QString workspaceSearchQuery_;
    QString workspaceError_;
    std::string workspaceSortKey_ = "name";
    bool workspaceSortAscending_ = true;
    SecnetTransport transport_;
    QString peerState_;
    QString peerFingerprint_;
    QVariantList peerMessages_;
    QString peerError_;
    CommunicationModel comm_;
    std::unique_ptr<CommunicationStoreSqlite> commStore_;
    std::unique_ptr<WorkspaceStoreSqlite> workspaceStore_;
    std::unique_ptr<DocumentStoreSqlite> documentStore_;
    QString vaultDocumentId_;
    QString workspaceFileId_;
    QString vaultError_;
    QString keyringPassword_;
    std::string commActiveConversation_;
    bool commPolling_ = false;
    QTimer *peerTimer_ = nullptr;
    QTimer *autoLockTimer_ = nullptr;
    QDateTime lastActivity_;
    int autoLockOverrideMs_ = 0;
    ClipboardGuard clipboardGuard_;
    QTimer *clipboardTimer_ = nullptr;
    QPointer<QClipboard> clipboard_;
    bool settingClipboard_ = false;
    QString discoveryStatus_;
    QString peerTrust_;
    QString lastConnectHost_;
    uint16_t lastConnectPort_ = 0;
    securitor::infrastructure::SecnetTlsParams lastConnectTls_;
    bool hadLastConnect_ = false;
    PairingManager pairing_;
    std::unique_ptr<PairingStoreSqlite> pairingStore_;
    std::vector<PairedDevice> pairedDevices_;
    QString pairingError_;
    QString lastPairingState_;
    std::map<std::string, std::string> pendingSends_; // correlation id -> message id
    bool recoveryAvailable_ = false;
    bool recoveredDraftActive_ = false;
    QString recoveryName_;
    QString recoveryPreview_;
    QTimer *recoveryTimer_ = nullptr;
    QTimer *fileOpPollTimer_ = nullptr;
    void saveRecoveryDraftNow();
    void flushPendingRecovery();
    void scheduleRecoveryIfDirty();
    void maybeClearRecoveryForSavedDoc();
    void clearRecoveryDraft(bool persistVault);
    void refreshRecoveryState();
    std::string lastTransferState_;
    bool lastTransferActive_ = false;
    uint64_t lastTransferTransferred_ = 0;
    struct FileOpState;
    std::shared_ptr<FileOpState> fileOpState_;
    void savePairingDevices();
    bool savePairingWithRollback(const std::vector<PairedDevice> &prevDevices,
                                 const std::string &prevImage, bool haveImage);
    void persistSettingsQuiet();
    bool saveWorkspaceWithRollback(const std::vector<WorkspaceNode> &prevNodes,
                                   const std::string &prevImage, bool haveImage);
    bool saveCommWithRollback(const CommunicationModel &prevComm,
                              const std::string &prevImage, bool haveImage);
    void persistCommQuiet();
};
