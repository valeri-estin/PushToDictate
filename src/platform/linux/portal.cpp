#include "portal.h"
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
QString token() {
    return "ptd_" + QUuid::createUuid().toString(QUuid::Id128);
}
} // namespace
Portal::Portal(QObject *parent) : QObject(parent) {
    qDBusRegisterMetaType<Shortcut>();
    qDBusRegisterMetaType<QList<Shortcut>>();
    auto bus = QDBusConnection::sessionBus();
    bus.connect(service, QString(), "org.freedesktop.portal.Request", "Response", this,
                SLOT(response(uint, QVariantMap, QDBusMessage)));
    bus.connect(service, object, iface, "Activated", this,
                SLOT(activated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
    bus.connect(service, object, iface, "Deactivated", this,
                SLOT(deactivated(QDBusObjectPath, QString, qulonglong, QVariantMap)));
    bus.connect(service, QString(), "org.freedesktop.portal.Session", "Closed", this,
                SLOT(sessionClosed(QDBusMessage)));
    bus.connect("org.freedesktop.ScreenSaver", QString(), "org.freedesktop.ScreenSaver", "ActiveChanged",
                this, SLOT(screenLocked(bool)));
}
Portal::~Portal() {
    close();
}
bool Portal::available() const {
    QDBusInterface api(service, object, iface);
    return api.isValid() && api.property("version").toUInt() > 0;
}
void Portal::bind(const QString &preferred) {
    close();
    if (!available()) {
        emit status(tr("GlobalShortcuts-Portal nicht verfügbar"));
        return;
    }
    preferred_ = preferred;
    creating_ = true;
    const auto requestToken = token();
    QVariantMap options{{"handle_token", requestToken}, {"session_handle_token", token()}};
    request("CreateSession", {options}, requestToken);
}
void Portal::request(const QString &method, const QVariantList &args, const QString &requestToken) {
    auto bus = QDBusConnection::sessionBus();
    auto sender = bus.baseService();
    sender.remove(0, 1);
    sender.replace('.', '_');
    expectedRequest_ = object + "/request/" + sender + "/" + requestToken;
    QDBusInterface api(service, object, iface);
    auto *watcher = new QDBusPendingCallWatcher(api.asyncCallWithArgumentList(method, args), this);
    const auto expected = expectedRequest_;
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, expected](QDBusPendingCallWatcher *done) {
                QDBusPendingReply<QDBusObjectPath> reply = *done;
                done->deleteLater();
                if (expected != expectedRequest_)
                    return;
                if (reply.isError()) {
                    close();
                    emit status(tr("Globale Taste konnte nicht registriert werden."));
                } else
                    expectedRequest_ = reply.value().path();
            });
}
void Portal::response(uint code, const QVariantMap &results, const QDBusMessage &message) {
    if (message.path() != expectedRequest_)
        return;
    expectedRequest_.clear();
    if (code != 0) {
        close();
        emit status(tr("Globale Taste wurde nicht freigegeben."));
        return;
    }
    if (creating_) {
        creating_ = false;
        session_ = results.value("session_handle").value<QDBusObjectPath>().path();
        if (session_.isEmpty())
            session_ = results.value("session_handle").toString();
        if (session_.isEmpty()) {
            emit status(tr("Portal meldete keine Sitzung."));
            return;
        }
        QVariantMap properties{{"description", tr("Zum Diktieren halten")}};
        if (!preferred_.isEmpty())
            properties["preferred_trigger"] = preferred_;
        QList<Shortcut> shortcuts{
            {"dictate", properties},
            {"confirm",
             {{"description", tr("Erkannten Text bewusst übernehmen")}, {"preferred_trigger", "F14"}}}};
        const auto requestToken = token();
        QVariantMap options{{"handle_token", requestToken}};
        request("BindShortcuts",
                {QVariant::fromValue(QDBusObjectPath(session_)), QVariant::fromValue(shortcuts), QString(),
                 options},
                requestToken);
    } else {
        const auto assigned = qdbus_cast<QList<Shortcut>>(results.value("shortcuts"));
        QString dictation, confirmation;
        for (const auto &shortcut : assigned) {
            if (shortcut.id == "dictate") {
                bound_ = true;
                dictation = shortcut.properties.value("trigger_description").toString();
            }
            if (shortcut.id == "confirm")
                confirmation = shortcut.properties.value("trigger_description").toString();
        }
        if (!bound_) {
            close();
            emit status(tr("Keine globale Diktattaste zugewiesen."));
            return;
        }
        emit status(tr("Diktat: %1 · Übernahme: %2. Drücken und Loslassen praktisch prüfen.")
                        .arg(dictation.isEmpty() ? tr("registriert") : dictation,
                             confirmation.isEmpty() ? tr("unbestätigt") : confirmation));
    }
}
void Portal::close() {
    const auto requestPath = std::exchange(expectedRequest_, {});
    if (!requestPath.isEmpty()) {
        QDBusInterface req(service, requestPath, "org.freedesktop.portal.Request");
        req.asyncCall("Close");
    }
    const auto session = std::exchange(session_, {});
    bound_ = false;
    creating_ = false;
    if (!session.isEmpty()) {
        QDBusInterface api(service, session, "org.freedesktop.portal.Session");
        api.asyncCall("Close");
    }
}
void Portal::activated(const QDBusObjectPath &session, const QString &shortcut, qulonglong,
                       const QVariantMap &) {
    if (bound_ && session.path() == session_ && shortcut == "dictate")
        emit pressed();
}
void Portal::deactivated(const QDBusObjectPath &session, const QString &shortcut, qulonglong,
                         const QVariantMap &) {
    if (bound_ && session.path() == session_) {
        if (shortcut == "dictate")
            emit released();
        else if (shortcut == "confirm")
            emit confirmReleased();
    }
}
void Portal::sessionClosed(const QDBusMessage &message) {
    if (message.path() == session_) {
        close();
        emit lost();
        emit status(tr("Globale Eingabefreigabe verloren."));
    }
}
void Portal::screenLocked(bool active) {
    if (active) {
        close();
        emit locked();
    }
}
} // namespace ptd
