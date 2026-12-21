#include "platform/common/factory.h"
#include "platform/windows/edit.h"
#include "ui/window.h"
#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QProcess>
#include <QPushButton>
#include <QScopeGuard>
#include <QTextEdit>
#include <QThread>
#include <QUuid>
#include <cstdio>

#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition)) {                                                                                  \
            qCritical("Failed at line %d: %s", __LINE__, #condition);                                        \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("PTD-Windows-Test-" + QUuid::createUuid().toString(QUuid::Id128));
    if (app.arguments().contains("--edit-child")) {
        QWidget host;
        host.resize(360, 100);
        host.setWindowTitle("PTD isolated editor");
        auto hwnd = reinterpret_cast<HWND>(host.winId());
        HWND field = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 10,
                                     10, 330, 40, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        CHECK(field);
        host.show();
        QTimer::singleShot(100, &host, [=] {
            SetForegroundWindow(hwnd);
            SetFocus(field);
        });
        QTimer verify;
        QObject::connect(&verify, &QTimer::timeout, &host, [&] {
            wchar_t data[32]{};
            GetWindowTextW(field, data, 32);
            if (QString::fromWCharArray(data) == "Grüße") {
                verify.stop();
                // Remain alive while the writer verifies the selection after delivery.
                QTimer::singleShot(500, &host, [&] { app.exit(0); });
            }
        });
        verify.start(50);
        QTimer::singleShot(15000, &host, [&] { app.exit(1); });
        return app.exec();
    }
    if (app.arguments().contains("--native-output")) {
        ptd::windows::NativeEdit backend(true);
        CHECK(backend.watch());
        QProcess child;
        child.start(app.applicationFilePath(), QStringList{"--edit-child"});
        CHECK(child.waitForStarted());
        auto cleanup = qScopeGuard([&] {
            if (child.state() != QProcess::NotRunning) {
                child.kill();
                child.waitForFinished();
            }
        });
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < 10000) {
            app.processEvents();
            QThread::msleep(150);
            const auto focused = backend.focused();
            if (focused.process != static_cast<DWORD>(child.processId()) ||
                focused.kind != ptd::FocusKind::Editable)
                continue;
            const auto target = backend.inspect();
            if (target != focused || backend.inspect() != target)
                continue;
            // Only the disposable child's exact field can receive one synthetic write.
            CHECK(backend.replace(target, "Grüße"));
            CHECK(child.waitForFinished(3000) && child.exitStatus() == QProcess::NormalExit &&
                  child.exitCode() == 0);
            std::puts("::notice::Verified native Windows output across processes.");
            return 0;
        }
        std::puts("::error::Isolated native edit focus or UI Automation verification failed.");
        return 1;
    }
    if (app.arguments().contains("--tray")) {
        auto desktop = ptd::PlatformFactory::create();
        ptd::Window window(*desktop);
        window.show();
        app.processEvents();
        auto *minimize = window.findChild<QCheckBox *>("minimizeToTray");
        auto *close = window.findChild<QCheckBox *>("closeToTray");
        auto *tray = window.findChild<QSystemTrayIcon *>();
        CHECK(tray && minimize && close && !minimize->isChecked() && close->isChecked());
        CHECK(!window.windowIcon().isNull() && !window.startHiddenAtLogin());
        if (!QSystemTrayIcon::isSystemTrayAvailable()) {
            CHECK(!minimize->isEnabled() && !close->isEnabled());
            std::puts("::notice::No system tray on this desktop. Verified visible fallback only.");
            return 0;
        }
        CHECK(tray->isVisible() && !tray->icon().isNull());
        for (int size : {16, 24, 32}) {
            const auto icon = tray->icon().pixmap(size, size).toImage();
            int light = 0, purple = 0;
            for (int y = 0; y < icon.height(); ++y)
                for (int x = 0; x < icon.width(); ++x) {
                    const auto c = icon.pixelColor(x, y);
                    if (c.alpha() < 200)
                        continue;
                    light += c.red() > 225 && c.green() > 225 && c.blue() > 225;
                    purple += c.blue() > 175 && c.blue() - c.green() > 70;
                }
            CHECK(light >= size / 2 && purple >= size * size / 4);
        }
        minimize->click();
        CHECK(ptd::Settings().group("app").value("minimizeToTray").toBool());
        window.showMinimized();
        app.processEvents();
        app.processEvents();
        CHECK(!window.isVisible());
        emit tray->activated(QSystemTrayIcon::Trigger);
        CHECK(window.isVisible() && !window.isMinimized());
        window.close();
        CHECK(!window.isVisible());
        emit tray->activated(QSystemTrayIcon::Trigger);
        CHECK(window.isVisible());
        minimize->click();
        window.showMinimized();
        app.processEvents();
        CHECK(window.isVisible() && window.isMinimized());
        std::puts("::notice::Verified Windows tray minimize, close and restore.");
        return 0;
    }
    // Use real, hidden Win32 controls. Never type into the runner's desktop.
    HWND field = CreateWindowExW(0, L"EDIT", L"ab", WS_POPUP | ES_AUTOHSCROLL, 0, 0, 100, 30, nullptr,
                                 nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(field && ptd::windows::nativeKind(field) == ptd::FocusKind::Editable);
    SendMessageW(field, EM_SETSEL, 1, 1);
    const auto current = [] { return true; };
    CHECK(!ptd::windows::insertNative(field, "blocked", [] { return false; }));
    CHECK(ptd::windows::insertNative(field, "Grüße", current));
    wchar_t result[32]{};
    GetWindowTextW(field, result, 32);
    CHECK(QString::fromWCharArray(result) == "aGrüßeb");
    // Delivery of EM_REPLACESEL is not evidence that the control accepted the text.
    SendMessageW(field, EM_SETLIMITTEXT, 7, 0);
    CHECK(!ptd::windows::insertNative(field, "ignored", current));
    SendMessageW(field, EM_SETLIMITTEXT, 128, 0);
    SendMessageW(field, EM_SETSEL, 1, 6);
    CHECK(ptd::windows::insertNative(field, "Grüße", current));
    SendMessageW(field, EM_SETPASSWORDCHAR, L'*', 0);
    CHECK(ptd::windows::nativeKind(field) == ptd::FocusKind::Protected);
    CHECK(!ptd::windows::insertNative(field, "blocked", current));
    SendMessageW(field, EM_SETPASSWORDCHAR, 0, 0);
    SendMessageW(field, EM_SETREADONLY, TRUE, 0);
    CHECK(!ptd::windows::insertNative(field, "blocked", current));
    GetWindowTextW(field, result, 32);
    CHECK(QString::fromWCharArray(result) == "aGrüßeb");
    DestroyWindow(field);
    CHECK(!ptd::windows::insertNative(field, "blocked", current));
    // Exercise the RichEdit family as well as a plain EDIT, including paragraph movement.
    auto richLibrary = LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(richLibrary);
    HWND rich = CreateWindowExW(0, L"RICHEDIT50W", L"", WS_POPUP | ES_MULTILINE, 0, 0, 300, 150, nullptr,
                                nullptr, GetModuleHandleW(nullptr), nullptr);
    CHECK(rich && ptd::windows::insertNative(rich, "Grüße\nKöln", current));
    CHECK(ptd::windows::insertNative(rich, "!", current));
    GetWindowTextW(rich, result, 32);
    CHECK(QString::fromWCharArray(result).remove('\r').remove('\n') == "GrüßeKöln!");
    DestroyWindow(rich);
    FreeLibrary(richLibrary);
    auto desktop = ptd::PlatformFactory::create();
    const auto report = desktop->inspect().result();
    CHECK(!report.paste.supported && !report.direct.supported && !report.notes.isEmpty());
    CHECK(!desktop->trigger().bound());
    desktop->trigger().bind({}, {});
    CHECK(!desktop->trigger().bound()); // Offscreen sessions cannot register a global shortcut.
    CHECK(!desktop->focus().unchanged({ptd::FocusKind::Editable, 1}));
    desktop->pasteOutput().authorize();
    CHECK(!desktop->pasteOutput().authorized() && !desktop->pasteOutput().requestPaste());
    CHECK(!desktop->directOutput().authorize());
    CHECK(desktop->directOutput().commit({}, "test") == ptd::CommitResult::Rejected);
    CHECK(!desktop->clipboard().copyForOutput("test"));
    ptd::Window window(*desktop, true);
    auto *preview = window.findChild<QTextEdit *>("pendingText");
    auto *prepare = window.findChild<QPushButton *>("prepareOutputTest");
    CHECK(preview && prepare && !prepare->isEnabled());
    CHECK(QMetaObject::invokeMethod(&window, "queuePreview", Q_ARG(QString, QString("Grüße"))));
    CHECK(preview->toPlainText() == "Grüße");
    emit desktop->session().locked();
    CHECK(preview->toPlainText().isEmpty());
}
