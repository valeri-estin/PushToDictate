#include "output.h"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>
#include <utility>
namespace ptd {
namespace {
const QString service = "org.freedesktop.portal.Desktop", object = "/org/freedesktop/portal/desktop",
              iface = "org.freedesktop.portal.RemoteDesktop";
QString token() {
    return "ptd_" + QUuid::createUuid().toString(QUuid::Id128);
}
} // namespace
OutputPortal::OutputPortal(QObject *parent) : QObject(parent) {
    auto bus = QDBusConnection::sessionBus();
    bus.connect(service, QString(), "org.freedesktop.portal.Request", "Response", this,
                SLOT(response(uint, QVariantMap, QDBusMessage)));
    bus.connect(service, QString(), "org.freedesktop.portal.Session", "Closed", this,
                SLOT(sessionClosed(QDBusMessage)));
}
OutputPortal::~OutputPortal() {
    close();
}
void OutputPortal::authorize() {
    close();
    step_ = Step::Create;
    request("CreateSession", {}, {{"session_handle_token", token()}});
}
void OutputPortal::request(const QString &method, QVariantList args, QVariantMap options) {
    const auto requestToken = token();
    options["handle_token"] = requestToken;
    args.append(options);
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
                    emit status(tr("Textausgabe-Portal nicht verfügbar oder verweigert."));
                } else
                    expectedRequest_ = reply.value().path();
            });
}
void OutputPortal::response(uint code, const QVariantMap &results, const QDBusMessage &message) {
    if (message.path() != expectedRequest_)
        return;
    expectedRequest_.clear();
    if (code != 0) {
        close();
        emit status(tr("Textausgabe-Freigabe nicht erteilt."));
        return;
    }
    if (step_ == Step::Create) {
        session_ = results.value("session_handle").value<QDBusObjectPath>().path();
        if (session_.isEmpty())
            session_ = results.value("session_handle").toString();
        if (session_.isEmpty()) {
            close();
            return;
        }
        step_ = Step::Select;
        request("SelectDevices", {QVariant::fromValue(QDBusObjectPath(session_))}, {{"types", uint(1)}});
    } else if (step_ == Step::Select) {
        step_ = Step::Start;
        request("Start", {QVariant::fromValue(QDBusObjectPath(session_)), QString()}, {});
    } else if (step_ == Step::Start) {
        if (!(results.value("devices").toUInt() & 1)) {
            close();
            emit status(tr("Tastatursimulation nicht freigegeben."));
            return;
        }
        authorized_ = true;
        step_ = Step::Ready;
        emit status(
            tr("Tastatursimulation freigegeben. Teste die zweite globale Taste in einem leeren Editor."));
    }
}
void OutputPortal::close() {
    authorized_ = false;
    step_ = Step::Idle;
    auto requestPath = std::exchange(expectedRequest_, {});
    if (!requestPath.isEmpty()) {
        QDBusInterface api(service, requestPath, "org.freedesktop.portal.Request");
        api.asyncCall("Close");
    }
    auto session = std::exchange(session_, {});
    if (!session.isEmpty()) {
        QDBusInterface api(service, session, "org.freedesktop.portal.Session");
        api.asyncCall("Close");
    }
}
void OutputPortal::sessionClosed(const QDBusMessage &message) {
    if (message.path() == session_) {
        close();
        emit status(tr("Textausgabe-Freigabe verloren."));
    }
}
bool OutputPortal::requestPaste() {
    if (!authorized_ || session_.isEmpty())
        return false;
    const auto bus = QDBusConnection::sessionBus();
    const auto session = QVariant::fromValue(QDBusObjectPath(session_));
    bool sent = true;
    // One fixed shortcut, no Enter, no user-controlled keycodes or text commands.
    for (const auto [key, state] : {std::pair<int, uint>{0xffe3, 1}, {0x76, 1}, {0x76, 0}, {0xffe3, 0}}) {
        auto message = QDBusMessage::createMethodCall(service, object, iface, "NotifyKeyboardKeysym");
        message.setArguments({session, QVariantMap{}, key, state});
        sent = bus.send(message) && sent;
    }
    return sent;
}
} // namespace ptd
