#include "keyring.hpp"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#define SECURITOR_KEYRING_WIN 1
#elif defined(Q_OS_ANDROID)
#define SECURITOR_KEYRING_ANDROID 1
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

#elif defined(SECURITOR_KEYRING_ANDROID)

#include <QJniEnvironment>
#include <QJniObject>
#include <QCoreApplication>
#include <QtCore/qcoreapplication_platform.h>
#include <QByteArray>

namespace {

bool newException(JNIEnv *e) {
    if (!e || !e->ExceptionCheck()) return false;
    e->ExceptionClear();
    return true;
}

QString aliasFor(const QString &service, const QString &account) {
    return QStringLiteral("securitor_kr_aes_") +
           QString::number(static_cast<uint>(qHash(service + QLatin1Char('/') + account, 0)), 16);
}

QString prefKey(const QString &service, const QString &account) {
    return service + QLatin1Char('/') + account;
}

jbyteArray toJBytes(JNIEnv *env, const QByteArray &data) {
    jbyteArray arr = env->NewByteArray(static_cast<jsize>(data.size()));
    if (arr && !data.isEmpty())
        env->SetByteArrayRegion(arr, 0, static_cast<jsize>(data.size()),
                                reinterpret_cast<const jbyte *>(data.constData()));
    return arr;
}

QByteArray fromJBytes(JNIEnv *env, jobject arrObj) {
    auto arr = static_cast<jbyteArray>(arrObj);
    if (!arr) return {};
    const jsize n = env->GetArrayLength(arr);
    QByteArray out(static_cast<int>(n), Qt::Uninitialized);
    if (n > 0) env->GetByteArrayRegion(arr, 0, n, reinterpret_cast<jbyte *>(out.data()));
    return out;
}

QJniObject keyStore(JNIEnv *env) {
    QJniObject ks = QJniObject::callStaticObjectMethod(
        "java/security/KeyStore", "getInstance",
        "(Ljava/lang/String;)Ljava/security/KeyStore;",
        QJniObject::fromString(QStringLiteral("AndroidKeyStore")).object<jstring>());
    if (newException(env) || !ks.isValid()) return QJniObject();
    ks.callMethod<void>("load", "(Ljava/security/KeyStore$LoadStoreParameter;)V",
                        static_cast<jobject>(nullptr));
    if (newException(env)) return QJniObject();
    return ks;
}

QJniObject getOrCreateKey(JNIEnv *env, const QString &alias, QString *error) {
    QJniObject ks = keyStore(env);
    if (!ks.isValid()) {
        if (error) *error = QStringLiteral("AndroidKeyStore unavailable");
        return QJniObject();
    }
    QJniObject aliasStr = QJniObject::fromString(alias);
    QJniObject key = ks.callObjectMethod(
        "getKey", "(Ljava/lang/String;)Ljava/security/Key;", aliasStr.object<jstring>());
    if (newException(env)) return QJniObject();
    if (key.isValid()) return key;

    QJniObject kg = QJniObject::callStaticObjectMethod(
        "javax/crypto/KeyGenerator", "getInstance",
        "(Ljava/lang/String;Ljava/lang/String;)Ljavax/crypto/KeyGenerator;",
        QJniObject::fromString(QStringLiteral("AES")).object<jstring>(),
        QJniObject::fromString(QStringLiteral("AndroidKeyStore")).object<jstring>());
    if (newException(env) || !kg.isValid()) {
        if (error) *error = QStringLiteral("AES key generator unavailable in AndroidKeyStore");
        return QJniObject();
    }
    constexpr jint kPurposeEncryptDecrypt = 3;
    QJniObject builder = QJniObject::callStaticObjectMethod(
        "android/security/keystore/KeyGenParameterSpec$Builder", "newBuilder",
        "(Ljava/lang/String;I)Landroid/security/keystore/KeyGenParameterSpec$Builder;",
        aliasStr.object<jstring>(), kPurposeEncryptDecrypt);
    if (newException(env) || !builder.isValid()) {
        if (error) *error = QStringLiteral("cannot build KeyGenParameterSpec");
        return QJniObject();
    }
    jclass strCls = env->FindClass("java/lang/String");
    jobjectArray modes = env->NewObjectArray(1, strCls, env->NewStringUTF("GCM"));
    jobjectArray paddings = env->NewObjectArray(1, strCls, env->NewStringUTF("NoPadding"));
    builder = builder.callObjectMethod(
        "setBlockModes", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;",
        modes);
    env->DeleteLocalRef(modes);
    builder = builder.callObjectMethod(
        "setEncryptionPaddings", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;",
        paddings);
    env->DeleteLocalRef(paddings);
    builder = builder.callObjectMethod(
        "setKeySize", "(I)Landroid/security/keystore/KeyGenParameterSpec$Builder;", jint(256));
    builder = builder.callObjectMethod(
        "setUserAuthenticationRequired",
        "(Z)Landroid/security/keystore/KeyGenParameterSpec$Builder;", jboolean(false));
    QJniObject spec = builder.callObjectMethod(
        "build", "()Landroid/security/keystore/KeyGenParameterSpec;");
    if (newException(env) || !spec.isValid()) {
        if (error) *error = QStringLiteral("cannot build KeyGenParameterSpec");
        return QJniObject();
    }
    kg.callMethod<void>("init", "(Ljava/security/spec/AlgorithmParameterSpec;)V", spec.object<jobject>());
    if (newException(env)) {
        if (error) *error = QStringLiteral("key generator init failed");
        return QJniObject();
    }
    QJniObject gen = kg.callObjectMethod("generateKey", "()Ljavax/crypto/SecretKey;");
    if (newException(env) || !gen.isValid()) {
        if (error) *error = QStringLiteral("AndroidKeyStore key generation failed");
        return QJniObject();
    }
    return gen;
}

QJniObject prefs(JNIEnv *env, QString *error) {
    QJniObject ctxObj = QNativeInterface::QAndroidApplication::context();
    if (!ctxObj.isValid()) {
        if (error) *error = QStringLiteral("Android application context unavailable");
        return QJniObject();
    }
    QJniObject p = ctxObj.callObjectMethod(
        "getSharedPreferences",
        "(Ljava/lang/String;I)Landroid/content/SharedPreferences;",
        QJniObject::fromString(QStringLiteral("securitor_keyring")).object<jstring>(), jint(0));
    if (newException(env) || !p.isValid()) {
        if (error) *error = QStringLiteral("SharedPreferences unavailable");
        return QJniObject();
    }
    return p;
}

QString hexEncode(const QByteArray &in) { return QString::fromLatin1(in.toHex()); }
QByteArray hexDecode(const QString &s) { return QByteArray::fromHex(s.toLatin1()); }

} // namespace

bool Keyring::available() { return true; }

bool Keyring::store(const QString &service, const QString &account, const QString &secret,
                    QString *error) {
    QJniEnvironment env;
    JNIEnv *e = env.jniEnv();
    if (!e) { if (error) *error = QStringLiteral("JNI environment unavailable"); return false; }
    QJniObject key = getOrCreateKey(e, aliasFor(service, account), error);
    if (!key.isValid()) return false;
    QJniObject cipher = QJniObject::callStaticObjectMethod(
        "javax/crypto/Cipher", "getInstance",
        "(Ljava/lang/String;)Ljavax/crypto/Cipher;",
        QJniObject::fromString(QStringLiteral("AES/GCM/NoPadding")).object<jstring>());
    if (newException(e) || !cipher.isValid()) {
        if (error) *error = QStringLiteral("AES/GCM cipher unavailable");
        return false;
    }
    cipher.callMethod<void>("init", "(ILjava/security/Key;)V", jint(1 /* ENCRYPT_MODE */),
                            key.object<jobject>());
    if (newException(e)) { if (error) *error = QStringLiteral("cipher init failed"); return false; }
    jbyteArray pt = toJBytes(e, secret.toUtf8());
    QJniObject out = cipher.callObjectMethod("doFinal", "([B)[B", pt);
    e->DeleteLocalRef(pt);
    if (newException(e) || !out.isValid()) {
        if (error) *error = QStringLiteral("keyring encryption failed");
        return false;
    }
    QByteArray ct = fromJBytes(e, out.object<jobject>());
    QJniObject iv = cipher.callObjectMethod("getIV", "()[B");
    QByteArray ivBytes = fromJBytes(e, iv.object<jobject>());
    if (newException(e) || ct.isEmpty() || ivBytes.isEmpty()) {
        if (error) *error = QStringLiteral("keyring encryption produced no output");
        return false;
    }
    QJniObject p = prefs(e, error);
    if (!p.isValid()) return false;
    QJniObject editor = p.callObjectMethod("edit", "()Landroid/content/SharedPreferences$Editor;");
    QJniObject val = QJniObject::fromString(hexEncode(ivBytes) + QLatin1Char(':') + hexEncode(ct));
    editor = editor.callObjectMethod(
        "putString", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/SharedPreferences$Editor;",
        QJniObject::fromString(prefKey(service, account)).object<jstring>(), val.object<jstring>());
    editor.callMethod<jboolean>("commit", "()Z");
    if (newException(e)) {
        if (error) *error = QStringLiteral("cannot persist keyring entry");
        return false;
    }
    return true;
}

bool Keyring::lookup(const QString &service, const QString &account, QString *secret,
                     QString *error) {
    QJniEnvironment env;
    JNIEnv *e = env.jniEnv();
    if (!e) { if (error) *error = QStringLiteral("JNI environment unavailable"); return false; }
    QJniObject ks = keyStore(e);
    if (!ks.isValid()) { if (error) *error = QStringLiteral("AndroidKeyStore unavailable"); return false; }
    QJniObject key = ks.callObjectMethod(
        "getKey", "(Ljava/lang/String;)Ljava/security/Key;",
        QJniObject::fromString(aliasFor(service, account)).object<jstring>());
    if (newException(e)) return false;
    if (!key.isValid()) {
        if (error) *error = QStringLiteral("keyring key missing for this device");
        return false;
    }
    QJniObject p = prefs(e, error);
    if (!p.isValid()) return false;
    QJniObject stored = p.callObjectMethod(
        "getString", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;",
        QJniObject::fromString(prefKey(service, account)).object<jstring>(),
        QJniObject::fromString(QStringLiteral("")).object<jstring>());
    if (newException(e)) return false;
    const QString blob = stored.toString();
    const int sep = blob.indexOf(QLatin1Char(':'));
    if (sep <= 0) {
        if (error) *error = QStringLiteral("keyring entry missing");
        return false;
    }
    const QByteArray ivBytes = hexDecode(blob.left(sep));
    const QByteArray ct = hexDecode(blob.mid(sep + 1));
    QJniObject cipher = QJniObject::callStaticObjectMethod(
        "javax/crypto/Cipher", "getInstance",
        "(Ljava/lang/String;)Ljavax/crypto/Cipher;",
        QJniObject::fromString(QStringLiteral("AES/GCM/NoPadding")).object<jstring>());
    if (newException(e) || !cipher.isValid()) {
        if (error) *error = QStringLiteral("AES/GCM cipher unavailable");
        return false;
    }
    jbyteArray ivArr = toJBytes(e, ivBytes);
    QJniObject gcmSpec("javax/crypto/spec/GCMParameterSpec", "(I[B)V", jint(128), ivArr);
    e->DeleteLocalRef(ivArr);
    if (newException(e) || !gcmSpec.isValid()) {
        if (error) *error = QStringLiteral("cannot construct GCM spec");
        return false;
    }
    cipher.callMethod<void>(
        "init", "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V",
        jint(2 /* DECRYPT_MODE */), key.object<jobject>(), gcmSpec.object<jobject>());
    if (newException(e)) {
        if (error) *error = QStringLiteral("keyring key invalidated or unavailable (re-enter password)");
        return false;
    }
    jbyteArray ctArr = toJBytes(e, ct);
    QJniObject pt = cipher.callObjectMethod("doFinal", "([B)[B", ctArr);
    e->DeleteLocalRef(ctArr);
    if (newException(e) || !pt.isValid()) {
        if (error) *error = QStringLiteral("keyring decryption failed (key invalidated or tampered)");
        return false;
    }
    QByteArray plain = fromJBytes(e, pt.object<jobject>());
    if (secret) *secret = QString::fromUtf8(plain);
    if (!plain.isEmpty()) plain.fill('\0');
    return true;
}

bool Keyring::clear(const QString &service, const QString &account, QString *error) {
    QJniEnvironment env;
    JNIEnv *e = env.jniEnv();
    if (!e) { if (error) *error = QStringLiteral("JNI environment unavailable"); return false; }
    QJniObject p = prefs(e, error);
    if (!p.isValid()) return false;
    QJniObject editor = p.callObjectMethod("edit", "()Landroid/content/SharedPreferences$Editor;");
    editor = editor.callObjectMethod(
        "remove", "(Ljava/lang/String;)Landroid/content/SharedPreferences$Editor;",
        QJniObject::fromString(prefKey(service, account)).object<jstring>());
    editor.callMethod<jboolean>("commit", "()Z");
    if (newException(e)) return false;
    QJniObject ks = keyStore(e);
    if (ks.isValid()) {
        const QString alias = aliasFor(service, account);
        ks.callMethod<void>("deleteEntry", "(Ljava/lang/String;)V",
                            QJniObject::fromString(alias).object<jstring>());
        newException(e);
    }
    return true;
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
