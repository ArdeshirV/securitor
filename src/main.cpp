#include "app/app_controller.hpp"

#include "securitor/core/logger.hpp"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Securitor"));
    QGuiApplication::setOrganizationName(QStringLiteral("Securitor"));
    QGuiApplication::setApplicationVersion(QStringLiteral(SECURITOR_VERSION));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption smokeOpt(QStringLiteral("smoke"), QStringLiteral("Start briefly and exit cleanly"));
    parser.addOption(smokeOpt);
    parser.process(app);

    securitor::core::Logger::init(securitor::core::Logger::defaultPath(), securitor::core::LogLevel::Info);
    securitor::core::Logger::log(securitor::core::LogLevel::Info, "Securitor application starting");

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    AppController controller;
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &controller,
                     [&controller](Qt::ApplicationState st) {
                         if (st != Qt::ApplicationActive) controller.lockVault();
                     });
    // Flush pending recovery drafts and persist before shutdown so a normal
    // exit never loses unsaved content.
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller,
                     [&controller] { controller.lockVault(); });
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        securitor::core::Logger::log(securitor::core::LogLevel::Error, "QML root load failed");
        return 1;
    }

    if (parser.isSet(smokeOpt)) {
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    }
    const int rc = app.exec();
    securitor::core::Logger::log(securitor::core::LogLevel::Info, "Securitor application exiting");
    securitor::core::Logger::shutdown();
    return rc;
}
