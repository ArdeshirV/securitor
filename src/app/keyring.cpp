#include "keyring.hpp"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#define SECURITOR_KEYRING_WIN 1
#elif defined(Q_OS_MACOS) || defined(Q_OS_IOS)
#define SECURITOR_KEYRING_APPLE 1
#elif defined(Q_OS_LINUX) || defined(Q_OS_UNIX)
#if !defined(Q_OS_ANDROID)
#define SECURITOR_KEYRING_LINUX 1
#endif
#endif

#if defined(SECURITOR_KEYRING_LINUX)
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QMap>
#include <QThread>
#include <QVariantMap>
#include <QDBusMetaType>

namespace {

constexpr const char *kService = "org.freedesktop.secrets";
constexpr const char *kServicePath = "/org/freedesktop/secrets";
constexpr const char *kServiceIface = "org.freedesktop.Secret.Service";
constexpr const char *kItemIface = "org.freedesktop.Secret.Item";
constexpr const char *kCollectionIface = "org.freedesktop.Secret.Collection";

QDBusMessage call(const QString &path, const QString &iface, const QString &method,
                  const QVariantList &args) {
    QDBusMessage msg = QDBusMessage::createMethodCall(QString::fromLatin1(kService), path,
                                                      iface, method);
    msg.setArguments(args);
    return QDBusConnection::sessionBus().call(msg, QDBus::Block, 5000);
}

bool openPlainSession(QString *sessionPath, QString *error) {
    QVariantList args;
    args << QStringLiteral("plain") << QVariant::fromValue(QDBusVariant(QString()));
    QDBusMessage reply = call(QString::fromLatin1(kServicePath),
                              QString::fromLatin1(kServiceIface),
                              QStringLiteral("OpenSession"), args);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 1) {
        if (error) *error = reply.errorMessage().isEmpty() ? "OpenSession failed" : reply.errorMessage();
        return false;
    }
    // OpenSession returns (output v, result o): the session path is the second argument.
    QDBusObjectPath sessionObj;
    for (const QVariant &v : reply.arguments()) {
        if (v.canConvert<QDBusObjectPath>()) { sessionObj = v.value<QDBusObjectPath>(); break; }
        if (v.canConvert<QDBusVariant>()) {
            const QVariant inner = v.value<QDBusVariant>().variant();
            if (inner.canConvert<QDBusObjectPath>()) { sessionObj = inner.value<QDBusObjectPath>(); break; }
        }
    }
    *sessionPath = sessionObj.path();
    if (sessionPath->isEmpty()) {
        if (error) *error = "OpenSession returned invalid path";
        return false;
    }
    return true;
}

QString defaultCollectionPath(QString *error) {
    QDBusMessage reply = call(QString::fromLatin1(kServicePath), QString::fromLatin1(kServiceIface),
                              QStringLiteral("ReadAlias"), {QVariant::fromValue(QStringLiteral("default"))});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        if (error) *error = reply.errorMessage().isEmpty() ? "ReadAlias failed" : reply.errorMessage();
        return {};
    }
    QDBusObjectPath obj;
    for (const QVariant &v : reply.arguments()) {
        if (v.canConvert<QDBusObjectPath>()) { obj = v.value<QDBusObjectPath>(); break; }
        if (v.canConvert<QDBusVariant>() && v.value<QDBusVariant>().variant().canConvert<QDBusObjectPath>())
            obj = v.value<QDBusVariant>().variant().value<QDBusObjectPath>();
    }
    return obj.path();
}

QVariant secretStruct(const QString &session, const QByteArray &value) {
    QDBusArgument arg;
    arg.beginStructure();
    arg << QDBusObjectPath(session) << QByteArray() << value << QStringLiteral("text/plain");
    arg.endStructure();
    return QVariant::fromValue(arg);
}

void unlockPaths(const QList<QDBusObjectPath> &paths) {
    if (paths.isEmpty()) return;
    QDBusMessage reply = call(QString::fromLatin1(kServicePath), QString::fromLatin1(kServiceIface),
                              QStringLiteral("Unlock"), {QVariant::fromValue(paths)});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() < 2) return;
    const auto locked = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().at(1));
    if (locked.isEmpty()) return;
    // Prompt object for interactive unlock.
    const QString prompt = locked.first().path();
    if (prompt.isEmpty() || prompt == "/") return;
    call(prompt, QStringLiteral("org.freedesktop.Secret.Prompt"), QStringLiteral("Prompt"),
         {QVariant::fromValue(QString())});
    // Poll until prompt completes (bounded).
    for (int i = 0; i < 50; ++i) {
        QThread::msleep(100);
        QDBusMessage done = call(prompt, QStringLiteral("org.freedesktop.DBus.Properties"),
                                 QStringLiteral("Get"),
                                 {QStringLiteral("org.freedesktop.Secret.Prompt"),
                                  QStringLiteral("Dismissed")});
        (void)done;
        if (i > 20) break;
    }
}

QList<QDBusObjectPath> searchItems(const QString &service, const QString &account, QString *error) {
    qDBusRegisterMetaType<QMap<QString, QString>>();
    QMap<QString, QString> attrs;
    attrs["service"] = service;
    attrs["account"] = account;
    qDBusRegisterMetaType<QMap<QString, QString>>();
    QDBusMessage reply = call(QString::fromLatin1(kServicePath), QString::fromLatin1(kServiceIface),
                              QStringLiteral("SearchItems"), {QVariant::fromValue(attrs)});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        if (error) *error = reply.errorMessage().isEmpty() ? "SearchItems failed" : reply.errorMessage();
        return {};
    }
    QList<QDBusObjectPath> result = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().at(0));
    if (reply.arguments().size() > 1) {
        const auto unlocked = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().at(1));
        result.append(unlocked);
    }
    return result;
}

} // namespace

bool Keyring::available() {
    if (!QDBusConnection::sessionBus().isConnected()) return false;
    QDBusMessage reply = call(QString::fromLatin1(kServicePath), QString::fromLatin1(kServiceIface),
                              QStringLiteral("ReadAlias"),
                              {QVariant::fromValue(QStringLiteral("default"))});
    return reply.type() == QDBusMessage::ReplyMessage;
}

bool Keyring::store(const QString &service, const QString &account, const QString &secret,
                    QString *error) {
    qDBusRegisterMetaType<QMap<QString, QString>>();
    QString session;
    if (!openPlainSession(&session, error)) return false;
    QString collection = defaultCollectionPath(error);
    if (collection.isEmpty()) return false;

    QMap<QString, QString> attrs;
    attrs["service"] = service;
    attrs["account"] = account;
    qDBusRegisterMetaType<QMap<QString, QString>>();

    QVariantMap props;
    props["org.freedesktop.Secret.Item.Label"] = QStringLiteral("Securitor vault");
    props["org.freedesktop.Secret.Item.Attributes"] = QVariant::fromValue(attrs);

    QVariantList args;
    args << QVariant::fromValue(props) << secretStruct(session, secret.toUtf8()) << true;
    QDBusMessage reply = call(collection, QString::fromLatin1(kCollectionIface),
                              QStringLiteral("CreateItem"), args);
    if (reply.type() != QDBusMessage::ReplyMessage) {
        if (error) *error = reply.errorMessage().isEmpty() ? "CreateItem failed" : reply.errorMessage();
        return false;
    }
    return true;
}

bool Keyring::lookup(const QString &service, const QString &account, QString *secret,
                     QString *error) {
    auto paths = searchItems(service, account, error);
    if (paths.isEmpty()) {
        // Try unlocking via prompt then search again.
        QString ignored;
        auto all = searchItems(service, account, &ignored);
        (void)all;
        if (error) *error = "no matching keyring entry";
        return false;
    }
    unlockPaths(paths);
    const QString itemPath = paths.first().path();
    QString session;
    if (!openPlainSession(&session, error)) return false;
    QDBusMessage get = call(itemPath, QString::fromLatin1(kItemIface),
                            QStringLiteral("GetSecret"),
                            {QVariant::fromValue(QDBusObjectPath(session))});
    if (get.type() != QDBusMessage::ReplyMessage || get.arguments().isEmpty()) {
        if (error) *error = get.errorMessage().isEmpty() ? "GetSecret failed" : get.errorMessage();
        return false;
    }
    const QDBusArgument arg = get.arguments().at(0).value<QDBusArgument>();
    QDBusObjectPath sess;
    QByteArray params, value;
    QString contentType;
    arg.beginStructure();
    arg >> sess >> params >> value >> contentType;
    arg.endStructure();
    if (secret) *secret = QString::fromUtf8(value);
    return true;
}

bool Keyring::clear(const QString &service, const QString &account, QString *error) {
    auto paths = searchItems(service, account, error);
    if (paths.isEmpty()) return true; // nothing to remove is success
    bool ok = true;
    for (const auto &p : paths) {
        QDBusMessage reply = call(p.path(), QString::fromLatin1(kItemIface),
                                  QStringLiteral("Delete"), {});
        // Delete may return a prompt path; ignore result path, only check type.
        if (reply.type() != QDBusMessage::ReplyMessage) ok = false;
    }
    return ok;
}

#elif defined(SECURITOR_KEYRING_WIN)

#include <windows.h>
#include <wincred.h>

namespace {
QString targetName(const QString &service, const QString &account) {
    return QStringLiteral("Securitor:") + service + QLatin1Char('/') + account;
}
QString errText(const QString &what, DWORD code) {
    return QStringLiteral("%1 failed (Windows error %2)").arg(what).arg(static_cast<int>(code));
}
} // namespace

bool Keyring::available() { return true; }

bool Keyring::store(const QString &service, const QString &account, const QString &secret,
                    QString *error) {
    const QString target = targetName(service, account);
    const QByteArray targetBytes = target.toUtf8();
    const QByteArray secretBytes = secret.toUtf8();
    CREDENTIALW cred;
    ZeroMemory(&cred, sizeof(cred));
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = reinterpret_cast<LPWSTR>(const_cast<wchar_t *>(
        reinterpret_cast<const wchar_t *>(target.utf16())));
    cred.CredentialBlobSize = static_cast<DWORD>(secretBytes.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char *>(secretBytes.constData()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.UserName = reinterpret_cast<LPWSTR>(const_cast<wchar_t *>(
        reinterpret_cast<const wchar_t *>(account.utf16())));
    if (!CredWriteW(&cred, 0)) {
        if (error) *error = errText(QStringLiteral("CredWrite"), GetLastError());
        return false;
    }
    return true;
}

bool Keyring::lookup(const QString &service, const QString &account, QString *secret,
                     QString *error) {
    const QString target = targetName(service, account);
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(reinterpret_cast<LPCWSTR>(target.utf16()), CRED_TYPE_GENERIC, 0, &cred)) {
        if (error) *error = errText(QStringLiteral("CredRead"), GetLastError());
        return false;
    }
    if (secret) {
        *secret = QString::fromUtf8(reinterpret_cast<const char *>(cred->CredentialBlob),
                                    static_cast<int>(cred->CredentialBlobSize));
    }
    SecureZeroMemory(cred->CredentialBlob, cred->CredentialBlobSize);
    CredFree(cred);
    return true;
}

bool Keyring::clear(const QString &service, const QString &account, QString *error) {
    const QString target = targetName(service, account);
    if (!CredDeleteW(reinterpret_cast<LPCWSTR>(target.utf16()), CRED_TYPE_GENERIC, 0)) {
        const DWORD code = GetLastError();
        if (code == ERROR_NOT_FOUND) return true;
        if (error) *error = errText(QStringLiteral("CredDelete"), code);
        return false;
    }
    return true;
}

#elif defined(SECURITOR_KEYRING_APPLE)

#include <Security/Security.h>

namespace {
QByteArray cfData(const QString &s) { return s.toUtf8(); }
} // namespace

bool Keyring::available() { return true; }

bool Keyring::store(const QString &service, const QString &account, const QString &secret,
                    QString *error) {
    // Delete any existing item first so the write is deterministic.
    QString ignored;
    clear(service, account, &ignored);
    const QByteArray svc = service.toUtf8();
    const QByteArray acct = account.toUtf8();
    const QByteArray value = secret.toUtf8();
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        if (error) *error = "cannot allocate keychain query";
        return false;
    }
    CFDataRef svcData = CFDataCreate(kCFAllocatorDefault,
                                     reinterpret_cast<const UInt8 *>(svc.constData()),
                                     svc.size());
    CFDataRef acctData = CFDataCreate(kCFAllocatorDefault,
                                      reinterpret_cast<const UInt8 *>(acct.constData()),
                                      acct.size());
    CFDataRef valData = CFDataCreate(kCFAllocatorDefault,
                                     reinterpret_cast<const UInt8 *>(value.constData()),
                                     value.size());
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, svcData);
    CFDictionarySetValue(query, kSecAttrAccount, acctData);
    CFDictionarySetValue(query, kSecValueData, valData);
    OSStatus st = SecItemAdd(query, nullptr);
    CFRelease(query);
    CFRelease(svcData);
    CFRelease(acctData);
    CFRelease(valData);
    if (st != errSecSuccess) {
        if (error) *error = QStringLiteral("Keychain SecItemAdd failed (OSStatus %1)").arg(static_cast<int>(st));
        return false;
    }
    return true;
}

bool Keyring::lookup(const QString &service, const QString &account, QString *secret,
                     QString *error) {
    const QByteArray svc = service.toUtf8();
    const QByteArray acct = account.toUtf8();
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        if (error) *error = "cannot allocate keychain query";
        return false;
    }
    CFDataRef svcData = CFDataCreate(kCFAllocatorDefault,
                                     reinterpret_cast<const UInt8 *>(svc.constData()),
                                     svc.size());
    CFDataRef acctData = CFDataCreate(kCFAllocatorDefault,
                                      reinterpret_cast<const UInt8 *>(acct.constData()),
                                      acct.size());
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, svcData);
    CFDictionarySetValue(query, kSecAttrAccount, acctData);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef result = nullptr;
    OSStatus st = SecItemCopyMatching(query, &result);
    CFRelease(query);
    CFRelease(svcData);
    CFRelease(acctData);
    if (st != errSecSuccess || !result) {
        if (error) *error = QStringLiteral("Keychain SecItemCopyMatching failed (OSStatus %1)").arg(static_cast<int>(st));
        if (result) CFRelease(result);
        return false;
    }
    const CFDataRef data = static_cast<const CFDataRef>(result);
    const CFIndex len = CFDataGetLength(data);
    const UInt8 *bytes = CFDataGetBytePtr(data);
    if (secret) *secret = QString::fromUtf8(reinterpret_cast<const char *>(bytes),
                                            static_cast<int>(len));
    CFRelease(result);
    return true;
}

bool Keyring::clear(const QString &service, const QString &account, QString *error) {
    const QByteArray svc = service.toUtf8();
    const QByteArray acct = account.toUtf8();
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        if (error) *error = "cannot allocate keychain query";
        return false;
    }
    CFDataRef svcData = CFDataCreate(kCFAllocatorDefault,
                                     reinterpret_cast<const UInt8 *>(svc.constData()),
                                     svc.size());
    CFDataRef acctData = CFDataCreate(kCFAllocatorDefault,
                                      reinterpret_cast<const UInt8 *>(acct.constData()),
                                      acct.size());
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, svcData);
    CFDictionarySetValue(query, kSecAttrAccount, acctData);
    OSStatus st = SecItemDelete(query);
    CFRelease(query);
    CFRelease(svcData);
    CFRelease(acctData);
    if (st == errSecSuccess || st == errSecItemNotFound) return true;
    if (error) *error = QStringLiteral("Keychain SecItemDelete failed (OSStatus %1)").arg(static_cast<int>(st));
    return false;
}

#else // Android / other: no platform keychain adapter

bool Keyring::available() { return false; }

bool Keyring::store(const QString &, const QString &, const QString &,
                    QString *error) {
    if (error) *error = "system keyring not available on this platform (manual password only)";
    return false;
}

bool Keyring::lookup(const QString &, const QString &, QString *,
                     QString *error) {
    if (error) *error = "system keyring not available on this platform (manual password only)";
    return false;
}

bool Keyring::clear(const QString &, const QString &, QString *error) {
    if (error) *error = "system keyring not available on this platform (manual password only)";
    return false;
}

#endif
