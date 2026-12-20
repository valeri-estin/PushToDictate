#include "portal.h"
#include "platform/linux/session.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>
#include <utility>
namespace ptd {
struct Shortcut {
    QString id;
    QVariantMap properties;
};
QDBusArgument &operator<<(QDBusArgument &arg, const Shortcut &value) {
    arg.beginStructure();
    arg << value.id << value.properties;
    arg.endStructure();
    return arg;
}
const QDBusArgument &operator>>(const QDBusArgument &arg, Shortcut &value) {
    arg.beginStructure();
    arg >> value.id >> value.properties;
    arg.endStructure();
    return arg;
}
} // namespace ptd
Q_DECLARE_METATYPE(ptd::Shortcut)
namespace ptd {
namespace {
const QString service = "org.freedesktop.portal.Desktop", object = "/org/freedesktop/portal/desktop",
              iface = "org.freedesktop.portal.GlobalShortcuts";
// KDE uses this token as a persistent component name for an unregistered host application.
const QString sessionToken = "pushtodictate_global_shortcuts";
QString token() {
    return "ptd_" + QUuid::createUuid().toString(QUuid::Id128);
}
} // namespace
Portal::Portal(QObject *parent) : ITrigger(parent) {
    qDBusRegisterMetaType<Shortcut>();
    qDBusRegisterMetaType<QList<Shortcut>>();
    auto bus = QDBusConnection::sessionBus();
    bus.connect(service, QString(), "org.freedesktop.portal.Request", "Response", this,
                SLOT(response(uint, QVariantMap, QDBusMessage)));
    bus.connect(service, object, iface, "ShortcutsChanged", this, SLOT(shortcutsChanged(QDBusMessage)));
    bus.connect(service, object, iface, "Activated", this,
                SLOT(activated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
    bus.connect(service, object, iface, "Deactivated", this,
                SLOT(deactivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
    bus.connect(service, QString(), "org.freedesktop.portal.Session", "Closed", this,
                SLOT(sessionClosed(QDBusMessage)));
    bus.connect("org.freedesktop.ScreenSaver", QString(), "org.freedesktop.ScreenSaver", "ActiveChanged",
                this, SLOT(screenLocked(bool)));
    if (isDesktop("GNOME"))
        bus.connect("org.gnome.ScreenSaver", "/org/gnome/ScreenSaver", "org.gnome.ScreenSaver",
                    "ActiveChanged", this, SLOT(screenLocked(bool)));
    bus.connect("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameOwnerChanged",
                QStringList{service}, "sss", this, SLOT(serviceOwnerChanged(QString, QString, QString)));
}
Portal::~Portal() {
    destroying_ = true;
    close();
}
bool Portal::available() const {
    QDBusInterface api(service, object, iface);
    return api.isValid() && api.property("version").toUInt() > 0;
}
void Portal::bind(const QString &, const SaveShortcut &) {
    open(true);
}
void Portal::restore(const QString &) {
    open(false);
}
void Portal::open(bool configure) {
    if (closing_) {
        reopenAfterClose_ = configure;
        return;
    }
    if (pending()) {
        emit status(tr("Die globale Tastenverbindung wird bereits eingerichtet."));
        return;
    }
    if (!session_.isEmpty()) {
        if (configure)
            closeAndReopen(true);
        return;
    }
    startSession(configure);
}
void Portal::startSession(bool configure) {
    if (!available()) {
        emit status(tr("GlobalShortcuts-Portal nicht verfügbar."));
        return;
    }
    configure_ = configure;
    firstRegistration_ = false;
    live_ = false;
    pendingAssignments_ = {};
    const auto requestToken = token();
    request(RequestKind::Create, "CreateSession",
            {QVariantMap{{"handle_token", requestToken}, {"session_handle_token", sessionToken}}},
            requestToken);
    emit status(tr("Globale Tastenverbindung wird eingerichtet …"));
}
void Portal::request(RequestKind kind, const QString &method, const QVariantList &args,
                     const QString &requestToken) {
    auto bus = QDBusConnection::sessionBus();
    auto sender = bus.baseService();
    sender.remove(0, 1);
    sender.replace('.', '_');
    expectedRequest_ = object + "/request/" + sender + "/" + requestToken;
    requestKind_ = kind;
    auto message = QDBusMessage::createMethodCall(service, object, iface, method);
    message.setArguments(args);
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, 10000), this);
    const auto expected = expectedRequest_;
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, expected](QDBusPendingCallWatcher *done) {
                QDBusPendingReply<QDBusObjectPath> reply = *done;
                done->deleteLater();
                if (expected != expectedRequest_)
                    return;
                if (reply.isError()) {
                    close();
                    emit status(
                        tr("Globale Taste konnte nicht registriert werden: %1").arg(reply.error().name()));
                } else
                    expectedRequest_ = reply.value().path();
            });
}
void Portal::response(uint code, const QVariantMap &results, const QDBusMessage &message) {
    if (message.path() != expectedRequest_)
        return;
    expectedRequest_.clear();
    const auto kind = std::exchange(requestKind_, RequestKind::None);
    if (code != 0) {
        close();
        emit status(tr("Globale Taste wurde nicht freigegeben."));
        return;
    }
    if (kind == RequestKind::Create) {
        // The public portal defines session_handle as a string, despite it containing an object path.
        session_ = results.value("session_handle").toString();
        if (session_.isEmpty())
            session_ = results.value("session_handle").value<QDBusObjectPath>().path();
        if (session_.isEmpty()) {
            emit status(tr("Portal meldete keine Sitzung."));
            return;
        }
        const auto requestToken = token();
        request(RequestKind::List, "ListShortcuts",
                {QVariant::fromValue(QDBusObjectPath(session_)), QVariantMap{{"handle_token", requestToken}}},
                requestToken);
        return;
    }
    if (kind == RequestKind::List && configure_) {
        const auto existing = qdbus_cast<QList<Shortcut>>(results.value("shortcuts"));
        firstRegistration_ = existing.isEmpty();
        const QList<Shortcut> actions{
            {"dictate", {{"description", tr("Zum Diktieren halten")}}},
            {"confirm", {{"description", tr("Erkannten Text bewusst übernehmen")}}}};
        const auto requestToken = token();
        request(RequestKind::Bind, "BindShortcuts",
                {QVariant::fromValue(QDBusObjectPath(session_)), QVariant::fromValue(actions), QString(),
                 QVariantMap{{"handle_token", requestToken}}},
                requestToken);
        return;
    }
    if (kind == RequestKind::Bind && firstRegistration_ && kdeSession()) {
        // Plasma 6.3 resolves its KGlobalAccel component at CreateSession, before registration.
        // Reattach once after action creation so its component-specific press/release signals work.
        closeAndReopen(false);
        emit status(tr("KDE wartet auf deine Tastenwahl. Bitte in den Systemeinstellungen anwenden."));
        return;
    }
    live_ = true;
    configure_ = false;
    const auto assignments = pendingAssignments_.isValid() ? std::exchange(pendingAssignments_, QVariant{})
                                                           : results.value("shortcuts");
    updateAssignments(assignments);
    emit connectionChanged();
    describeAssignments();
}
void Portal::updateAssignments(const QVariant &shortcuts) {
    const auto assigned = qdbus_cast<QList<Shortcut>>(shortcuts);
    QString dictation, confirmation;
    for (const auto &shortcut : assigned) {
        if (shortcut.id == "dictate")
            dictation = shortcut.properties.value("trigger_description").toString().trimmed();
        if (shortcut.id == "confirm")
            confirmation = shortcut.properties.value("trigger_description").toString().trimmed();
    }
    if (dictationHeld_ && dictation != dictation_) {
        dictationHeld_ = false;
        emit lost();
    }
    if (confirmation != confirmation_)
        confirmationHeld_ = false;
    dictation_ = dictation;
    confirmation_ = confirmation;
    emit assignmentsChanged(dictation_, confirmation_);
}
void Portal::describeAssignments() {
    if (bound()) {
        emit status(tr("Diktat: %1 · Übernahme: %2. Zum Diktieren die Taste halten und loslassen.")
                        .arg(dictation_, confirmation_.isEmpty() ? tr("unbelegt") : confirmation_));
    } else if (kdeSession()) {
        emit status(tr("Noch keine Diktattaste zugewiesen. Wähle sie in den KDE-Systemeinstellungen und "
                       "klicke dort auf Anwenden."));
    } else {
        emit status(tr("Noch keine Diktattaste zugewiesen. Prüfe die Tastenkürzel deines Desktops."));
    }
}
void Portal::shortcutsChanged(const QDBusMessage &message) {
    if (message.arguments().size() != 2 ||
        message.arguments().at(0).value<QDBusObjectPath>().path() != session_)
        return;
    if (!live_) {
        pendingAssignments_ = message.arguments().at(1);
        return;
    }
    updateAssignments(message.arguments().at(1));
    describeAssignments();
}
void Portal::closeAndReopen(bool configure) {
    close();
    if (closing_)
        reopenAfterClose_ = configure;
    else
        startSession(configure);
}
void Portal::close() {
    reopenAfterClose_.reset();
    const auto bus = QDBusConnection::sessionBus();
    const auto requestPath = std::exchange(expectedRequest_, {});
    if (!requestPath.isEmpty())
        bus.asyncCall(
            QDBusMessage::createMethodCall(service, requestPath, "org.freedesktop.portal.Request", "Close"),
            3000);
    requestKind_ = RequestKind::None;
    const auto session = std::exchange(session_, {});
    live_ = false;
    configure_ = false;
    dictation_.clear();
    confirmation_.clear();
    pendingAssignments_ = {};
    dictationHeld_ = false;
    confirmationHeld_ = false;
    if (session.isEmpty()) {
        if (!destroying_)
            emit connectionChanged();
        return;
    }
    closing_ = true;
    if (!destroying_)
        emit connectionChanged();
    auto *watcher = new QDBusPendingCallWatcher(
        bus.asyncCall(
            QDBusMessage::createMethodCall(service, session, "org.freedesktop.portal.Session", "Close"),
            3000),
        this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *done) {
        QDBusPendingReply<> reply = *done;
        done->deleteLater();
        closing_ = false;
        emit connectionChanged();
        const auto next = std::exchange(reopenAfterClose_, std::nullopt);
        if (next) {
            if (reply.isError())
                emit status(tr("Alte Tastenverbindung konnte nicht beendet werden. Bitte erneut versuchen."));
            else
                startSession(*next);
        }
    });
}
void Portal::activated(const QDBusObjectPath &session, const QString &shortcut, qulonglong,
                       const QVariantMap &) {
    if (!live_ || session.path() != session_)
        return;
    if (shortcut == "dictate" && bound() && !dictationHeld_) {
        dictationHeld_ = true;
        emit pressed();
    } else if (shortcut == "confirm" && !confirmation_.isEmpty())
        confirmationHeld_ = true;
}
void Portal::deactivated(const QDBusObjectPath &session, const QString &shortcut, qulonglong,
                         const QVariantMap &) {
    if (!live_ || session.path() != session_)
        return;
    if (shortcut == "dictate" && std::exchange(dictationHeld_, false))
        emit released();
    else if (shortcut == "confirm" && std::exchange(confirmationHeld_, false))
        emit confirmReleased();
}
void Portal::sessionClosed(const QDBusMessage &message) {
    if (message.path() == session_) {
        session_.clear();
        close();
        emit lost();
        emit status(tr("Globale Eingabefreigabe verloren."));
    }
}
void Portal::serviceOwnerChanged(const QString &name, const QString &oldOwner, const QString &newOwner) {
    if (name != service || oldOwner.isEmpty() || oldOwner == newOwner || (session_.isEmpty() && !pending()))
        return;
    // The vanished service no longer owns these request or session paths.
    expectedRequest_.clear();
    session_.clear();
    close();
    emit lost();
    emit status(tr("Desktop-Portal beendet. Globale Taste erneut verbinden."));
}
void Portal::screenLocked(bool active) {
    if (active) {
        close();
        emit locked();
    }
}
} // namespace ptd
