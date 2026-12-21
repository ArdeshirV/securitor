#include "keyring.hpp"

#include <QtGlobal>

#if defined(Q_OS_LINUX) || defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && !defined(Q_OS_ANDROID)
#define SECURITOR_KEYRING_LINUX 1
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

#else // non-Linux: no Secret Service / D-Bus keyring

bool Keyring::available() { return false; }

bool Keyring::store(const QString &, const QString &, const QString &,
                    QString *error) {
    if (error) *error = "system keyring (Linux Secret Service) not available on this platform";
    return false;
}

bool Keyring::lookup(const QString &, const QString &, QString *,
                     QString *error) {
    if (error) *error = "system keyring (Linux Secret Service) not available on this platform";
    return false;
}

bool Keyring::clear(const QString &, const QString &, QString *error) {
    if (error) *error = "system keyring (Linux Secret Service) not available on this platform";
    return false;
}

#endif
