#include "platform/common/factory.h"
#include "platform/windows/edit.h"
#include "ui/window.h"
#include <QApplication>
#include <QCheckBox>
#include <QPushButton>
#include <QTextEdit>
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
