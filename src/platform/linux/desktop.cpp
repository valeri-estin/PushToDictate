#include "accessibility/focus.h"
#include "diagnostics.h"
#include "fcitx/fcitx_output.h"
#include "kde/overlay.h"
#include "platform/common/factory.h"
#include "portal/output.h"
#include "portal/portal.h"
#include "session.h"
#include <QApplication>
#include <QClipboard>
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtConcurrentRun>

namespace ptd {
namespace {
PlatformLabels desktopLabels() {
    PlatformLabels labels{
        .directUnavailable = QObject::tr("Fcitx5-Adapter nicht erreichbar. Text bleibt in Vorschau."),
        .shortcutLocation = QObject::tr("Die Auswahl erfolgt in den KDE-Systemeinstellungen."),
        .shortcutInstructions = QObject::tr(
            "Wähle im KDE-Dialog die Aktion „Zum Diktieren halten“, drücke deine Taste und bestätige "
            "mit Anwenden. Für eine Maus-Seitentaste kann ein separates Remapping auf F13 nötig sein."),
        .overlayHint = QObject::tr("LayerShellQt unter Wayland. Bei fehlender Funktion den Tray nutzen."),
        .outputHint =
            QObject::tr("Automatische Ausgabe prüft das Eingabefeld beim Start und vor dem Einfügen. "
                        "Bei unklarem oder geändertem Fokus bleibt das Ergebnis in der Vorschau. "
                        "Kopieren kann im KDE-Zwischenablageverlauf sichtbar bleiben."),
        .grantDirect = QObject::tr("Fcitx5 verbinden · direkte Textausgabe"),
        .directSetup =
            QObject::tr("Fcitx5-Adapter nicht erreichbar. Prüfe Installation und KDE-Eingabemethode."),
        .directReady =
            QObject::tr("Fcitx5 verbunden. Bereite den Einfügetest in einem leeren Eingabefeld vor."),
        .privacy = QObject::tr(
            "Audio bleibt im Arbeitsspeicher. Verlauf wird lokal im Klartext gespeichert. Kopierte "
            "Texte können im KDE-Zwischenablageverlauf verbleiben."),
        .diagnostics = QObject::tr("Sitzung: %1\nQt: %2\nGlobalShortcuts: %3\nGlobale Bindung: %4\nAusgabe: "
                                   "%5\nBackend: CPU\nModell: %6"),
        .directConnected = QObject::tr(" · Fcitx5 verbunden"),
        .directDisconnected = QObject::tr(" · Fcitx5 nicht verbunden"),
        .pasteGranted = QObject::tr(" · Portal freigegeben"),
        .protectedRecording = QObject::tr("Geschützter Fcitx5-Eingabekontext. Aufnahme verworfen."),
        .directDenied = QObject::tr("Fcitx5 nicht verbunden. Text in Vorschau."),
        .directNoTarget =
            QObject::tr("Kein zulässiger Fcitx5-Eingabekontext beim Start erkannt. Text in Vorschau."),
        .directProtected = QObject::tr("Geschützter Fcitx5-Eingabekontext. Ergebnis verworfen."),
        .directUnconfirmed =
            QObject::tr("Fcitx5-Übernahme nicht bestätigt. Prüfe das Zielfeld vor einer Wiederholung."),
        .directActive = QObject::tr("Ausgabeweg: Fcitx5 verbunden"),
        .directInactive = QObject::tr("Ausgabeweg: Fcitx5 nicht verbunden"),
        .pasteActive = QObject::tr("Ausgabeweg: Desktop-Portal freigegeben"),
        .pasteInactive = QObject::tr("Ausgabeweg: Desktop-Portal nicht freigegeben"),
    };
    if (!kdeSession()) {
        labels.shortcutLocation = QObject::tr("Globale Tasten werden über das Desktop-Portal eingerichtet.");
        labels.shortcutInstructions =
            QObject::tr("Wähle die Diktattaste im Systemdialog. Ohne GlobalShortcuts kannst du die Taste im "
                        "Diktatfenster gedrückt halten.");
        labels.outputHint = QObject::tr("Bei unklarem Fokus bleibt der Text in der Vorschau. Kopierter Text "
                                        "kann im Zwischenablageverlauf verbleiben.");
        labels.privacy = QObject::tr("Audio bleibt im Arbeitsspeicher. Verlauf wird lokal im Klartext "
                                     "gespeichert. Kopierter Text kann im Zwischenablageverlauf verbleiben.");
        labels.directSetup = QObject::tr(
            "Fcitx5-Adapter nicht erreichbar. Prüfe die Eingabemethode und das PushToDictate-Add-on.");
    }
    if (!overlayCandidate())
        labels.overlayHint = QObject::tr("Overlay nicht verfügbar. Verwende die Statusanzeige im Fenster.");
    return labels;
}
class Autostart final : public IAutostart {
  public:
    bool enabled() const override {
        QFile entry(entryPath());
        return entry.open(QIODevice::ReadOnly) &&
               entry.readAll().contains("\" --autostart\nTerminal=false\nX-PushToDictate-Managed=true");
    }
    bool update(bool enabled, QString &error) override {
        const auto directory =
            QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart";
        const auto path = entryPath();
        if (QFile::exists(path)) {
            QFile existing(path);
            if (!existing.open(QIODevice::ReadOnly) ||
                !existing.readAll().contains("X-PushToDictate-Managed=true")) {
                error = QObject::tr("Vorhandener fremder Autostart-Eintrag bleibt erhalten.");
                return false;
            }
        }
        if (!enabled)
            return !QFile::exists(path) || QFile::remove(path);
        if (!QDir().mkpath(directory)) {
            error = QObject::tr("Autostart-Verzeichnis nicht beschreibbar.");
            return false;
        }
        auto executable = QCoreApplication::applicationFilePath();
        executable.replace("\\", "\\\\")
            .replace("\"", "\\\"")
            .replace("$", "\\$")
            .replace("`", "\\`")
            .replace("%", "%%");
        if (executable.contains('\n') || executable.contains('\r'))
            return false;
        const QByteArray entry = "[Desktop Entry]\nType=Application\nName=PushToDictate\nExec=\"" +
                                 executable.toUtf8() +
                                 "\" --autostart\nTerminal=false\nX-PushToDictate-Managed=true\n";
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(entry) != entry.size() || !file.commit()) {
            error = file.errorString();
            return false;
        }
        return true;
    }

  private:
    static QString entryPath() {
        return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
               "/autostart/dev.estin.PushToDictate.desktop";
    }
};
class Clipboard final : public IClipboard {
  public:
    void copy(const QString &text) override {
        QApplication::clipboard()->setText(text);
    }
    bool copyForOutput(const QString &text) override {
        auto *clipboard = QApplication::clipboard();
        clipboard->setText(text);
        if (clipboard->ownsClipboard())
            return true;
        // On Plasma Wayland, a background client may not own the clipboard. Klipper is the running desktop's
        // clipboard manager.
        if (!kdeSession())
            return false;
        const auto bus = QDBusConnection::sessionBus();
        auto set = QDBusMessage::createMethodCall("org.kde.klipper", "/klipper", "org.kde.klipper.klipper",
                                                  "setClipboardContents");
        set.setArguments({text});
        if (bus.call(set, QDBus::Block, 1000).type() == QDBusMessage::ErrorMessage)
            return false;
        const auto get = QDBusMessage::createMethodCall("org.kde.klipper", "/klipper",
                                                        "org.kde.klipper.klipper", "getClipboardContents");
        const auto reply = bus.call(get, QDBus::Block, 1000);
        return reply.type() == QDBusMessage::ReplyMessage && reply.arguments().size() == 1 &&
               reply.arguments().first().toString() == text;
    }
};
class Overlay final : public IOverlay {
  public:
    Overlay() {
        QObject::connect(&overlay_, &QProcess::errorOccurred, &overlay_,
                         [this](QProcess::ProcessError) { overlayFailed_ = true; });
        QObject::connect(&overlay_, &QProcess::finished, &overlay_,
                         [this](int, QProcess::ExitStatus) { overlayFailed_ = true; });
    }
    void record(float peak, const QString &time) override {
        send("record " + QByteArray::number(peak) + " " + time.toLatin1() + "\n");
    }
    void processing() override {
        send("processing\n");
    }
    void test() override {
        overlayFailed_ = false;
        send("test\n");
    }
    void hide() override {
        send("hide\n");
    }
    void shutdown() override {
        overlay_.closeWriteChannel();
        if (!overlay_.waitForFinished(1000) && overlay_.state() != QProcess::NotRunning) {
            overlay_.kill();
            overlay_.waitForFinished(1000);
        }
    }

  private:
    bool overlayFailed_ = false;
    QProcess overlay_;
    void send(const QByteArray &message) {
#ifdef PTD_LAYER_SHELL
        if (overlayFailed_ || !overlayCandidate())
            return;
        if (overlay_.state() == QProcess::NotRunning) {
            if (message == "hide\n")
                return;
            overlay_.setProgram(QCoreApplication::applicationFilePath());
            overlay_.setArguments({"--overlay", QLocale().language() == QLocale::German ? "--de" : "--en"});
            overlay_.setStandardOutputFile(QProcess::nullDevice());
            overlay_.setStandardErrorFile(QProcess::nullDevice());
            overlay_.start();
        }
        if (overlay_.bytesToWrite() < 4096)
            overlay_.write(message);
#else
        Q_UNUSED(message);
#endif
    }
};
class LinuxDesktop final : public IPlatformServices {
  public:
    LinuxDesktop() {
        QObject::connect(&trigger_, &Portal::locked, &session_, &ISessionMonitor::locked);
    }
    ITrigger &trigger() override {
        return trigger_;
    }
    ISessionMonitor &session() override {
        return session_;
    }
    IFocusGuard &focus() override {
        return focus_;
    }
    IPasteOutput &pasteOutput() override {
        return output_;
    }
    IDirectOutput &directOutput() override {
        return direct_;
    }
    IClipboard &clipboard() override {
        return clipboard_;
    }
    IOverlay &overlay() override {
        return overlay_;
    }
    IAutostart &autostart() override {
        return autostart_;
    }
    QString sessionName() const override {
        return qEnvironmentVariable("XDG_SESSION_TYPE");
    }
    const PlatformLabels &labels() const override {
        return labels_;
    }
    PlatformCapabilities support() const override {
        PlatformCapabilities caps;
        caps.shortcuts = {true, false, trigger_.bound()};
#ifdef PTD_ATSPI
        caps.paste = {true, false, output_.authorized()};
#endif
        caps.direct = {true, false, direct_.authorized()};
        const bool overlay = overlayCandidate();
        caps.overlay = {overlay, overlay, overlay};
        caps.autostart = {true, true, false};
        return caps;
    }
    QFuture<PlatformCapabilities> inspect() const override {
        auto caps = support();
        caps.autostart.authorized = autostart_.enabled();
        return QtConcurrent::run(inspectLinux, caps);
    }

  private:
    Portal trigger_;
    ISessionMonitor session_;
    FocusGuard focus_;
    OutputPortal output_;
    FcitxOutput direct_;
    Clipboard clipboard_;
    Overlay overlay_;
    Autostart autostart_;
    const PlatformLabels labels_ = desktopLabels();
};
} // namespace
std::unique_ptr<IPlatformServices> PlatformFactory::create() {
    return std::make_unique<LinuxDesktop>();
}
int PlatformFactory::runOverlay(int argc, char **argv) {
    return ptd::runOverlay(argc, argv);
}
} // namespace ptd
