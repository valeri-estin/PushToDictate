#include "diagnostics.h"
#include "accessibility/focus.h"
#include "fcitx/protocol.h"
#include "session.h"
#include <QDBusConnection>
#include <QDBusReply>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QSysInfo>

namespace ptd {
namespace {
uint portalProperty(const QString &interface, const QString &property) {
    auto message =
        QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                       "org.freedesktop.DBus.Properties", "Get");
    message.setAutoStartService(false);
    message.setArguments({"org.freedesktop.portal." + interface, property});
    const QDBusReply<QDBusVariant> reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1500);
    return reply.isValid() ? reply.value().variant().toUInt() : 0;
}
bool supportsKeyboardPaste() {
    // RemoteDesktop device bit 0 is keyboard. A running portal alone proves neither support nor consent.
    return (portalProperty("RemoteDesktop", "AvailableDeviceTypes") & 1u) != 0;
}
} // namespace
bool overlayCandidate() {
#ifdef PTD_LAYER_SHELL
    return qobject_cast<QGuiApplication *>(QCoreApplication::instance()) &&
           QGuiApplication::platformName().startsWith("wayland") && !isDesktop("GNOME");
#else
    return false;
#endif
}
PlatformCapabilities inspectLinux(PlatformCapabilities caps) {
    const auto desktop = desktopName();
    auto &lines = caps.notes;
    lines << QObject::tr("System: %1 · Desktop: %2")
                 .arg(QSysInfo::prettyProductName(),
                      desktop.isEmpty() ? QObject::tr("Desktop nicht erkannt") : desktop);
    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        lines << QObject::tr("Sitzungsbus nicht erreichbar. Prüfe die Desktop-Sitzung.");
    caps.shortcuts.available = portalProperty("GlobalShortcuts", "version") > 0;
    if (!caps.shortcuts.available)
        lines << QObject::tr("Kein GlobalShortcuts-Portal erreichbar. Nutze die Aufnahmetaste im Fenster.");
    const bool keyboard = supportsKeyboardPaste();
    lines << (keyboard ? QObject::tr("RemoteDesktop: Tastatureingabe verfügbar.")
                       : QObject::tr("RemoteDesktop bietet keine erkennbare Tastatureingabe. Nutze die "
                                     "Vorschau oder Fcitx5."));
    if (!caps.paste.supported)
        lines << QObject::tr("AT-SPI fehlt in diesem Build. Nutze die Vorschau oder Fcitx5.");
    else {
        const auto status = FocusGuard::desktopAccessibility();
        caps.paste.available = keyboard && status == AccessibilityStatus::Enabled;
        lines << (status == AccessibilityStatus::Enabled ? QObject::tr("AT-SPI ist aktiviert.")
                  : status == AccessibilityStatus::Disabled
                      ? QObject::tr(
                            "AT-SPI ist deaktiviert. Aktiviere die Barrierefreiheit für die Portal-Ausgabe.")
                      : QObject::tr("AT-SPI ist nicht erreichbar. Nutze die Vorschau oder Fcitx5."));
    }
    auto running = [&bus](const QString &name) -> QDBusReply<bool> {
        auto query = QDBusMessage::createMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                    "org.freedesktop.DBus", "NameHasOwner");
        query.setArguments({name});
        return bus.call(query, QDBus::Block, 1000);
    };
    const auto daemon = running("org.fcitx.Fcitx5");
    const auto addon = running(fcitx_protocol::service);
    caps.direct.available = daemon.isValid() && addon.isValid() && daemon.value() && addon.value();
    if (!daemon.isValid() || !addon.isValid())
        lines << QObject::tr("Fcitx5-Adapter nicht erreichbar. Text bleibt in Vorschau.");
    else if (caps.direct.available)
        lines << QObject::tr("Fcitx5 und Add-on erkannt.");
    else if (daemon.value())
        lines << QObject::tr("Fcitx5 läuft. Das PushToDictate-Add-on ist nicht erreichbar.");
    else if (!QStandardPaths::findExecutable("fcitx5").isEmpty())
        lines << QObject::tr("Fcitx5 gefunden, aber nicht aktiv.");
    else
        lines << QObject::tr("Fcitx5 nicht gefunden. Direkte Ausgabe ist optional.");
    lines << (caps.overlay.available
                  ? QObject::tr("Wayland mit LayerShellQt. Prüfe die Anzeige mit dem Overlay-Test.")
                  : QObject::tr("Overlay nicht verfügbar. Verwende die Statusanzeige im Fenster."));
    return caps;
}
} // namespace ptd
