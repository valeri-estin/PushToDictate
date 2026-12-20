#include "edit.h"
#include "hold.h"
#include "platform/common/factory.h"
#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QClipboard>
#include <QTimer>
#include <QWidget>
#include <qt_windows.h>
#include <wtsapi32.h>

namespace ptd {
namespace {
class Shortcut final : public ITrigger, public QAbstractNativeEventFilter {
    static constexpr int hotkey = 1;
    ISessionMonitor &session_;
    QWidget receiver_;
    HWND hwnd_ = nullptr;
    bool registered_ = false;
    windows::Hold hold_;
    QTimer poll_;
    static bool down() {
        return (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    }
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *) override {
        const auto &event = *static_cast<MSG *>(message);
        if (!hwnd_ || event.hwnd != hwnd_)
            return false;
        if (event.message == WM_WTSSESSION_CHANGE &&
            (event.wParam == WTS_SESSION_LOCK || event.wParam == WTS_REMOTE_DISCONNECT ||
             event.wParam == WTS_CONSOLE_DISCONNECT)) {
            close();
            emit session_.locked();
        } else if (registered_ && event.message == WM_HOTKEY && event.wParam == hotkey &&
                   hold_.press(down() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
                               (GetAsyncKeyState(VK_MENU) & 0x8000))) {
            poll_.start();
            emit pressed();
        }
        return false;
    }

  public:
    explicit Shortcut(ISessionMonitor &session) : session_(session) {
        if (QGuiApplication::platformName() != "windows")
            return;
        auto window = reinterpret_cast<HWND>(receiver_.winId());
        if (!WTSRegisterSessionNotification(window, NOTIFY_FOR_THIS_SESSION))
            return;
        hwnd_ = window;
        qApp->installNativeEventFilter(this);
        poll_.setInterval(20);
        connect(&poll_, &QTimer::timeout, this, [this] {
            if (hold_.releaseIfUp(down())) {
                poll_.stop();
                emit released();
            }
        });
    }
    ~Shortcut() override {
        qApp->removeNativeEventFilter(this);
        close();
        if (hwnd_)
            WTSUnRegisterSessionNotification(hwnd_);
    }
    bool available() const override {
        return hwnd_ != nullptr;
    }
    bool bound() const override {
        return registered_;
    }
    bool pending() const override {
        return false;
    }
    QString dictationShortcut() const override {
        return registered_ ? QStringLiteral("Ctrl+Alt+F9") : QString();
    }
    QString confirmationShortcut() const override {
        return {};
    }
    void bind() override {
        if (registered_) {
            close();
            emit assignmentsChanged({}, {});
        } else
            restore();
    }
    void restore() override {
        if (!available() || registered_)
            return;
        if (!RegisterHotKey(hwnd_, hotkey, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F9)) {
            emit status(tr("Strg+Alt+F9 ist nicht verfügbar. Verwende die Diktattaste im Fenster."));
            return;
        }
        registered_ = true;
        emit assignmentsChanged(dictationShortcut(), {});
        emit connectionChanged();
    }
    void close() override {
        poll_.stop();
        hold_.cancel();
        if (std::exchange(registered_, false)) {
            UnregisterHotKey(hwnd_, hotkey);
            emit connectionChanged();
        }
    }
};

// Windows never falls back to simulated clipboard paste.
class Paste final : public IPasteOutput {
  public:
    QString id() const override {
        return "windows-paste";
    }
    bool authorized() const override {
        return false;
    }
    void authorize() override {}
    void close() override {}
    bool requestPaste() override {
        return false;
    }
};
class Desktop final : public IPlatformServices,
                      public IFocusGuard,
                      public IClipboard,
                      public IOverlay,
                      public IAutostart {
    ISessionMonitor session_;
    Shortcut shortcut_{session_};
    Paste paste_;
    windows::NativeEdit edit_{shortcut_.available()};
    windows::DirectOutput direct_{edit_};
    PlatformLabels labels_;

  public:
    Desktop() {
        labels_.shortcutLocation = QObject::tr("Windows · Strg+Alt+F9");
        labels_.shortcutInstructions =
            shortcut_.available()
                ? QObject::tr(
                      "Aktiviere Strg+Alt+F9 und halte F9 zum Diktieren gedrückt. Lass F9 zum Beenden los.")
                : QObject::tr("Sitzungsüberwachung nicht verfügbar. Verwende die Diktattaste im Fenster.");
        labels_.boundAction = QObject::tr("Globale Taste entfernen");
        labels_.overlayHint = QObject::tr("Das Aufnahme-Overlay ist unter Windows noch nicht verfügbar.");
        labels_.outputHint =
            QObject::tr("Direkte Ausgabe am Cursor in unterstützten Windows-, Browser- und Electron-Feldern. "
                        "Bei Änderungen oder markiertem Webtext bleibt das Diktat in der Vorschau.");
        labels_.grantDirect = QObject::tr("Direkte Windows-Ausgabe freigeben");
        labels_.directUnavailable =
            QObject::tr("Windows-Fokusprüfung nicht verfügbar. Text bleibt in der Vorschau.");
        labels_.directSetup =
            QObject::tr("Fokusüberwachung konnte nicht gestartet werden. Verwende die Vorschau.");
        labels_.directReady = QObject::tr("Windows-Ausgabe bereit. Bereite den Einfügetest vor.");
        labels_.directConnected = QObject::tr(" · Windows-Ausgabe bereit");
        labels_.directDisconnected = QObject::tr(" · Windows-Ausgabe gesperrt");
        labels_.protectedRecording = QObject::tr("Geschütztes Eingabefeld. Aufnahme verworfen.");
        labels_.directDenied = QObject::tr("Windows-Ausgabe nicht freigegeben. Text bleibt in der Vorschau.");
        labels_.directNoTarget =
            QObject::tr("Kein unterstütztes Windows-Textfeld erkannt. Text bleibt in der Vorschau.");
        labels_.directProtected = QObject::tr("Geschütztes Eingabefeld. Ergebnis verworfen.");
        labels_.directUnconfirmed =
            QObject::tr("Fokus geändert oder Ausgabe unbestätigt. Prüfe das Feld vor einer Wiederholung.");
        labels_.directActive = QObject::tr("Windows · direkte Ausgabe bereit");
        labels_.directInactive = QObject::tr("Windows · direkte Ausgabe gesperrt");
        labels_.privacy =
            QObject::tr("Manuell kopierter Text kann im Windows-Zwischenablageverlauf bleiben.");
        labels_.diagnostics = QObject::tr("Sitzung: %1\nQt: %2\nGlobale Taste: %3\nGlobale Bindung: "
                                          "%4\nAusgabe: %5\nBackend: CPU\nModell: %6");
    }
    ITrigger &trigger() override {
        return shortcut_;
    }
    ISessionMonitor &session() override {
        return session_;
    }
    IFocusGuard &focus() override {
        return *this;
    }
    IPasteOutput &pasteOutput() override {
        return paste_;
    }
    IDirectOutput &directOutput() override {
        return direct_;
    }
    IClipboard &clipboard() override {
        return *this;
    }
    IOverlay &overlay() override {
        return *this;
    }
    IAutostart &autostart() override {
        return *this;
    }
    PlatformCapabilities support() const override {
        PlatformCapabilities caps;
        caps.shortcuts = {shortcut_.available(), shortcut_.available(), shortcut_.bound()};
        caps.direct = {shortcut_.available(), shortcut_.available(), direct_.authorized()};
        return caps;
    }
    QFuture<PlatformCapabilities> inspect() const override {
        auto caps = support();
        caps.notes << QSysInfo::prettyProductName() << labels_.shortcutInstructions << labels_.outputHint;
        return QtFuture::makeReadyValueFuture(caps);
    }
    QString sessionName() const override {
        return QSysInfo::prettyProductName();
    }
    const PlatformLabels &labels() const override {
        return labels_;
    }
    AccessibilityStatus accessibility() const override {
        return shortcut_.available() ? AccessibilityStatus::Enabled : AccessibilityStatus::Unavailable;
    }
    bool enableAccessibility() override {
        return false;
    }
    bool start() override {
        return false;
    }
    FocusSnapshot snapshot() const override {
        const auto field = edit_.focused();
        return {field.kind, field.generation};
    }
    bool unchanged(const FocusSnapshot &) const override {
        return false;
    }
    void invalidate() override {
        direct_.close();
    }
    void copy(const QString &text) override {
        QApplication::clipboard()->setText(text);
    }
    bool copyForOutput(const QString &) override {
        return false;
    }
    void record(float, const QString &) override {}
    void processing() override {}
    void test() override {}
    void hide() override {}
    void shutdown() override {}
    bool update(bool, QString &error) override {
        error = QObject::tr("Autostart ist unter Windows noch nicht verfügbar.");
        return false;
    }
    bool enabled() const override {
        return false;
    }
};
} // namespace

std::unique_ptr<IPlatformServices> PlatformFactory::create() {
    return std::make_unique<Desktop>();
}
int PlatformFactory::runOverlay(int, char **) {
    return 1;
}
} // namespace ptd
