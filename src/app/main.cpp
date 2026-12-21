#include "platform/common/factory.h"
#include "ui/translations.h"
#include "ui/window.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QMediaDevices>
#include <QMessageBox>
#include <QPalette>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTextStream>
#include <QTimer>
#ifdef Q_OS_WIN
#include <QIcon>
#include <QPluginLoader>
#include <QSqlDatabase>
#include <QSslSocket>

// Exercise the unpacked runtime without opening the user profile or registering shortcuts.
static int probePackage() {
    if (QGuiApplication::platformName() != "windows" || !QSslSocket::supportsSsl() ||
        QIcon(":/icons/0.svg").pixmap(24, 24).isNull())
        return 1;
    auto db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(":memory:");
    if (!db.open())
        return 2;
    QPluginLoader media(QCoreApplication::applicationDirPath() +
                        "/plugins/multimedia/windowsmediaplugin.dll");
    if (!media.load())
        return 3;
    (void)QMediaDevices::audioInputs();
    return 0;
}
#endif

int main(int argc, char **argv) {
    if (argc >= 2 && QByteArray(argv[1]) == "--overlay")
        return ptd::PlatformFactory::runOverlay(argc, argv);
    if (argc == 3 && QByteArray(argv[1]) == "--probe-model") {
        QCoreApplication app(argc, argv);
        ptd::Engine engine;
        return ptd::Engine::probeModel(QString::fromLocal8Bit(argv[2])) ? 0 : 1;
    }
    QApplication app(argc, argv);
#ifdef Q_OS_WIN
    if (app.arguments().contains("--probe-package"))
        return probePackage();
#endif
    app.setApplicationName("PushToDictate");
    app.setOrganizationName("PushToDictate");
    app.setDesktopFileName("dev.estin.PushToDictate");
    app.setQuitOnLastWindowClosed(false);
    if (app.arguments().contains("--probe-environment")) {
        auto platform = ptd::PlatformFactory::create();
        const auto capabilities = platform->inspect().result();
        QTextStream out(stdout);
        out << "Qt platform: " << QGuiApplication::platformName()
            << "\nAudio input count: " << QMediaDevices::audioInputs().size()
            << "\nTray available: " << QSystemTrayIcon::isSystemTrayAvailable()
            << "\nGlobalShortcuts available: " << capabilities.shortcuts.available << "\n"
            << capabilities.notes.join("\n") << "\n";
        return 0;
    }
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const bool autostart = app.arguments().contains("--autostart");
    QLockFile lock(directory + "/pushtodictate.lock");
#ifdef Q_OS_WIN
    // A named pipe cannot contain a filesystem path. Scope it to the user's runtime directory.
    const QString serverName =
        "pushtodictate-" +
        QString::fromLatin1(QCryptographicHash::hash(directory.toUtf8(), QCryptographicHash::Sha256).toHex());
#else
    const QString serverName = directory + "/pushtodictate.sock";
#endif
    if (!lock.tryLock(0)) {
        if (autostart)
            return 0;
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
    if (app.arguments().contains("--smoke-test")) {
        QPalette dark;
        dark.setColor(QPalette::Window, QColor("#202428"));
        dark.setColor(QPalette::WindowText, Qt::white);
        dark.setColor(QPalette::Base, QColor("#151719"));
        dark.setColor(QPalette::Text, Qt::white);
        QApplication::setPalette(dark);
    }
    const bool useGerman = ptd::Settings().group("app").value("interfaceLanguage") == "de";
    ptd::Translations translations(useGerman);
    auto platform = ptd::PlatformFactory::create();
    ptd::Window window(*platform, headless);
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
        while (auto *peer = server.nextPendingConnection()) {
            peer->disconnectFromServer();
            peer->deleteLater();
        }
        window.showNormal();
        window.raise();
        window.activateWindow();
    });
    if (!autostart || !window.startHiddenAtLogin())
        window.show();
    if (app.arguments().contains("--smoke-test")) {
        QTimer::singleShot(100, &app, [&] {
            auto *language = window.findChild<QComboBox *>("interfaceLanguage");
            const bool german = app.arguments().contains("--expect-german");
            if (!language || language->currentData().toString() != (german ? "de" : "en")) {
                app.exit(1);
                return;
            }
            const auto speech = ptd::Settings().group("speech");
            language->setCurrentIndex(german ? 0 : 1);
            const ptd::Settings saved;
            if (saved.group("speech") != speech ||
                saved.group("app").value("interfaceLanguage").toString() != (german ? "en" : "de")) {
                app.exit(1);
                return;
            }
            auto *models = window.findChild<QComboBox *>("installedModels");
            auto *activate = window.findChild<QPushButton *>("activateModel");
            auto *recommended = window.findChild<QPushButton *>("recommendedDownload");
            auto *progress = window.findChild<QProgressBar *>("modelDownloadProgress");
            const bool installed = app.arguments().contains("--expect-installed-model");
            QMessageBox dialog(QMessageBox::Question, "Modell", "Test", QMessageBox::Yes | QMessageBox::No,
                               &window);
            const bool readableDialog = dialog.palette().color(QPalette::Window) == QColor("#fafafd") &&
                                        dialog.palette().color(QPalette::WindowText) == QColor("#242337");
            const bool correct = readableDialog && models && activate && recommended && progress &&
                                 activate->text() == (german ? "Aktivieren" : "Activate") &&
                                 models->isEnabled() == installed && activate->isEnabled() == installed &&
                                 (!models->currentData().toString().isEmpty()) == installed &&
                                 recommended->isHidden() == installed && progress->isHidden();
            if (!correct) {
                qWarning("Unexpected model selection or download controls");
                app.exit(1);
                return;
            }
#ifndef Q_OS_WIN
            // Windows registration is tested separately against an isolated registry key.
            auto *autostartToggle = window.findChild<QCheckBox *>("autostart");
            auto *hiddenToggle = window.findChild<QCheckBox *>("startHidden");
            if (!autostartToggle || !hiddenToggle) {
                app.exit(1);
                return;
            }
            autostartToggle->setChecked(true);
            hiddenToggle->setChecked(true);
            const bool managedEntry =
                platform->autostart().enabled() && autostartToggle->isChecked() && hiddenToggle->isChecked();
            // The offscreen test has no accessible tray; setup must remain visible.
            const bool safeFallback = !window.startHiddenAtLogin() && window.isVisible();
            hiddenToggle->setChecked(false);
            autostartToggle->setChecked(false);
            const bool removed = !platform->autostart().enabled();
            if (!managedEntry || !safeFallback || !removed) {
                qWarning("Unexpected autostart entry or hidden-start behavior");
                app.exit(1);
                return;
            }
#endif
            // Exercise the real preview UI twice. A retained result must not disable the next recording.
            auto *preview = window.findChild<QTextEdit *>("pendingText");
            auto *discard = window.findChild<QPushButton *>("discardPending");
            auto *hold = window.findChild<QPushButton *>("hold");
            auto verifyPreview = [&, preview, discard, hold, installed] {
                if (!preview || !discard || !hold) {
                    app.exit(1);
                    return;
                }
                const bool first = QMetaObject::invokeMethod(&window, "queuePreview", Qt::DirectConnection,
                                                             Q_ARG(QString, QString("Erstes Diktat")));
                const bool second = QMetaObject::invokeMethod(&window, "queuePreview", Qt::DirectConnection,
                                                              Q_ARG(QString, QString("Zweites Diktat")));
                const bool visible =
                    preview->isVisible() && preview->toPlainText() == "Erstes Diktat\nZweites Diktat";
                const bool canRecord = hold->isEnabled() == installed;
                discard->click();
                app.exit(first && second && visible && canRecord && !preview->isVisible() ? 0 : 1);
            };
            if (installed) {
                activate->click();
                auto *poll = new QTimer(&app);
                QObject::connect(poll, &QTimer::timeout, &app, [poll, hold, verifyPreview] {
                    if (hold && hold->isEnabled()) {
                        poll->stop();
                        verifyPreview();
                    }
                });
                poll->start(40);
            } else
                verifyPreview();
        });
    }
    const auto screenshot = app.arguments().indexOf("--screenshot");
    if (screenshot >= 0 && screenshot + 1 < app.arguments().size()) {
        QTimer::singleShot(200, &app, [&] {
            const bool success = window.grab().save(app.arguments().at(screenshot + 1));
            app.exit(success ? 0 : 1);
        });
    }
    return app.exec();
}
