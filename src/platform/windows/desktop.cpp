#include "autostart.h"
#include "edit.h"
#include "hold.h"
#include "overlay.h"
#include "platform/common/factory.h"
#include "shortcut.h"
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
    ISessionMonitor &session_;
    QWidget receiver_;
    HWND hwnd_ = nullptr;
    windows::Registration registration_;
    windows::ShortcutDialog *editor_ = nullptr;
    windows::Hold hold_;
    QTimer poll_;
    static bool down(UINT vk) {
        return (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
    }
    bool pressedNow() const {
        const auto chord = registration_.chord();
        // Windows reports AltGr as Ctrl+Right Alt on many international layouts.
        if ((chord.mods & MOD_ALT) && down(VK_RMENU) && down(VK_CONTROL))
            return false;
        return down(chord.vk) && (!(chord.mods & MOD_CONTROL) || down(VK_CONTROL)) &&
               (!(chord.mods & MOD_ALT) || down(VK_MENU)) && (!(chord.mods & MOD_SHIFT) || down(VK_SHIFT));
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
        } else if (!pending() && registration_.matches(event) && hold_.press(pressedNow())) {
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
            if (hold_.releaseIfUp(down(registration_.chord().vk))) {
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
        return !registration_.name().isEmpty();
    }
    bool pending() const override {
        return editor_ != nullptr;
    }
    QString dictationShortcut() const override {
        return registration_.name();
    }
    QString confirmationShortcut() const override {
        return {};
    }
    void bind(const QString &stored, const SaveShortcut &save) override {
        if (!available() || pending() || poll_.isActive() || !save)
            return;
        windows::ShortcutDialog editor(
            QApplication::activeWindow(), stored,
            [this, &save](const QString &name) { return registration_.apply(hwnd_, name, save); });
        editor_ = &editor;
        emit connectionChanged();
        const int result = editor.exec();
        editor_ = nullptr;
        if (result == QDialog::Accepted)
            emit assignmentsChanged(dictationShortcut(), {});
        emit connectionChanged();
    }
    void restore(const QString &stored) override {
        if (!available() || bound() || pending() || stored.isEmpty())
            return;
        const auto error = registration_.apply(hwnd_, stored, {});
        if (!error.isEmpty())
            emit status(error);
        emit connectionChanged();
    }
    void close() override {
        if (editor_)
            editor_->reject();
        poll_.stop();
        hold_.cancel();
        if (bound()) {
            registration_.clear(hwnd_);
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
class Desktop final : public IPlatformServices, public IFocusGuard, public IClipboard {
    ISessionMonitor session_;
    Shortcut shortcut_{session_};
    windows::Overlay overlay_{shortcut_.available()};
    windows::Autostart login_;
    Paste paste_;
    windows::NativeEdit edit_{shortcut_.available()};
    windows::DirectOutput direct_{edit_};
    PlatformLabels labels_;

  public:
    Desktop() {
        labels_.shortcutLocation = QObject::tr("Windows · systemweite Tastenkombination");
        labels_.shortcutInstructions =
            shortcut_.available()
                ? QObject::tr("Halte die gewählte Kombination zum Diktieren gedrückt. Lass die Haupttaste "
                              "zum Beenden los. Die Belegung gilt auch in anderen Anwendungen.")
                : QObject::tr("Sitzungsüberwachung nicht verfügbar. Verwende die Diktattaste im Fenster.");
        labels_.overlayHint =
            overlay_.available()
                ? QObject::tr("Oben mittig auf dem aktiven Bildschirm. Das Overlay zeigt Pegel und Dauer "
                              "ohne Diktattext. Klicks gehen an das Fenster darunter.")
                : QObject::tr("Overlay nicht verfügbar. Verwende die Statusanzeige im Fenster.");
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
        labels_.directNoTarget = QObject::tr(
            "Kein stabiler externer Fokus. Klicke ins Zielfeld und warte kurz vor dem Tastendruck.");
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
    ITypingApps *typingApps() override {
        return shortcut_.available() ? &edit_ : nullptr;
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
        return overlay_;
    }
    IAutostart &autostart() override {
        return login_;
    }
    PlatformCapabilities support() const override {
        PlatformCapabilities caps;
        caps.autostart = {true, true, login_.enabled()};
        caps.minimizeToTray = true;
        caps.synchronousShortcut = true;
        caps.preferThemeIcon = false;
        caps.shortcuts = {shortcut_.available(), shortcut_.available(), shortcut_.bound()};
        caps.overlay = {overlay_.available(), overlay_.available(), false};
        caps.direct = {shortcut_.available(), shortcut_.available(), direct_.authorized()};
        return caps;
    }
    QFuture<PlatformCapabilities> inspect() const override {
        auto caps = support();
        caps.notes << QSysInfo::prettyProductName() << labels_.shortcutInstructions << labels_.outputHint
                   << labels_.overlayHint;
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
};
} // namespace

std::unique_ptr<IPlatformServices> PlatformFactory::create() {
    return std::make_unique<Desktop>();
}
int PlatformFactory::runOverlay(int, char **) {
    return 1;
}
} // namespace ptd
