#pragma once

#include <QDBusConnection>
#include <QString>

// Linux Secret Service (org.freedesktop.secrets) adapter via D-Bus.
// Only used with explicit user consent to remember the vault password.
// Never stores plaintext secrets anywhere else.
class Keyring {
public:
    static bool available();
    static bool store(const QString &service, const QString &account, const QString &secret,
                      QString *error = nullptr);
    static bool lookup(const QString &service, const QString &account, QString *secret,
                       QString *error = nullptr);
    static bool clear(const QString &service, const QString &account, QString *error = nullptr);
};
