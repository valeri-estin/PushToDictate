#include "ui/overlay.h"
#include "ui/window.h"
#include <QApplication>
#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMediaDevices>
#include <QPixmap>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
int main(int argc, char **argv) {
    if (argc == 2 && QByteArray(argv[1]) == "--overlay")
        return ptd::runOverlay(argc, argv);
    if (argc == 3 && QByteArray(argv[1]) == "--probe-model") {
        QCoreApplication app(argc, argv);
        ptd::Engine engine;
        return ptd::Engine::probeModel(QString::fromLocal8Bit(argv[2])) ? 0 : 1;
    }
    QApplication app(argc, argv);
    app.setApplicationName("PushToDictate");
    app.setOrganizationName("PushToDictate");
    app.setDesktopFileName("dev.estin.PushToDictate");
    app.setQuitOnLastWindowClosed(false);
    if (app.arguments().contains("--probe-environment")) {
        ptd::Portal portal;
        QTextStream out(stdout);
        out << "Qt platform: " << QGuiApplication::platformName()
            << "\nAudio input count: " << QMediaDevices::audioInputs().size()
            << "\nTray available: " << QSystemTrayIcon::isSystemTrayAvailable()
            << "\nGlobalShortcuts available: " << portal.available() << "\n";
        return 0;
    }
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QLockFile lock(directory + "/pushtodictate.lock");
    const QString serverName = directory + "/pushtodictate.sock";
    if (!lock.tryLock(0)) {
        QLocalSocket client;
        client.connectToServer(serverName);
        if (client.waitForConnected(500)) {
            client.write("show");
            client.waitForBytesWritten(500);
        }
        return 0;
    }
    QLocalServer server;
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(serverName);
    server.listen(serverName);
    const bool headless =
        app.arguments().contains("--smoke-test") || app.arguments().contains("--screenshot");
    ptd::Window window(headless);
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
        while (auto *peer = server.nextPendingConnection()) {
            peer->disconnectFromServer();
            peer->deleteLater();
        }
        window.showNormal();
        window.raise();
        window.activateWindow();
    });
    window.show();
    if (app.arguments().contains("--smoke-test"))
        QTimer::singleShot(100, &app, &QCoreApplication::quit);
    const auto screenshot = app.arguments().indexOf("--screenshot");
    if (screenshot >= 0 && screenshot + 1 < app.arguments().size()) {
        QTimer::singleShot(200, &app, [&] {
            const bool success = window.grab().save(app.arguments().at(screenshot + 1));
            app.exit(success ? 0 : 1);
        });
    }
    return app.exec();
}
