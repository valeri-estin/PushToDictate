#include "fcitx_output.h"
#include "fcitx/protocol.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
namespace ptd {
namespace {
using namespace fcitx_protocol;
QDBusMessage request(const QString &owner, const QString &method, const QVariantList &args) {
    auto message = QDBusMessage::createMethodCall(owner, path, interface, method);
    message.setAutoStartService(false);
    message.setArguments(args);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
}
} // namespace
FcitxOutput::FcitxOutput() {
    QObject::connect(&watcher_, &QDBusServiceWatcher::serviceOwnerChanged, &watcher_,
                     [this](const QString &, const QString &oldOwner, const QString &newOwner) {
                         if (oldOwner == owner_ && newOwner != owner_)
                             close();
                     });
}
FcitxOutput::~FcitxOutput() {
    close();
}
bool FcitxOutput::authorize() {
    close();
    auto bus = QDBusConnection::sessionBus();
    auto *registry = bus.interface();
    if (!registry)
        return false;
    const auto addon = registry->serviceOwner(fcitx_protocol::service);
    const auto daemon = registry->serviceOwner("org.fcitx.Fcitx5");
    if (!addon.isValid() || !daemon.isValid() || !addon.value().startsWith(':') ||
        !daemon.value().startsWith(':'))
        return false;
    const auto addonPid = registry->servicePid(addon.value());
    const auto daemonPid = registry->servicePid(daemon.value());
    if (!addonPid.isValid() || !daemonPid.isValid() || !addonPid.value() ||
        addonPid.value() != daemonPid.value())
        return false;
    if (!bus.registerService(fcitx_protocol::client))
        return false;
    registered_ = true;
    owner_ = addon.value();
    const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty()) {
        close();
        return false;
    }
    QByteArray bytes;
    for (int i = 0; i < 8; ++i) {
        const auto random = QRandomGenerator::system()->generate();
        bytes.append(reinterpret_cast<const char *>(&random), sizeof(random));
    }
    token_ = QString::fromLatin1(bytes.toHex());
    tokenPath_ = runtime + "/" + fcitx_protocol::tokenFile;
    QSaveFile file(tokenPath_);
    if (!file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        file.write(token_.toLatin1()) != token_.size() || !file.commit()) {
        close();
        return false;
    }
    const QDBusReply<bool> reply = request(owner_, "Ping", {token_});
    if (!reply.isValid() || !reply.value()) {
        close();
        return false;
    }
    watcher_.setConnection(bus);
    watcher_.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    watcher_.setWatchedServices({fcitx_protocol::service});
    return true;
}
void FcitxOutput::close() {
    watcher_.setWatchedServices({});
    if (!tokenPath_.isEmpty())
        QFile::remove(tokenPath_);
    tokenPath_.clear();
    token_.clear();
    owner_.clear();
    if (registered_)
        QDBusConnection::sessionBus().unregisterService(fcitx_protocol::client);
    registered_ = false;
}
bool FcitxOutput::authorized() const {
    return registered_ && !token_.isEmpty() && !owner_.isEmpty();
}
DirectTarget FcitxOutput::acquire() const {
    if (!authorized())
        return {};
    const QDBusReply<QString> reply = request(owner_, "Acquire", {token_});
    if (!reply.isValid() || reply.value().isEmpty())
        return {};
    if (reply.value() == fcitx_protocol::protectedTarget)
        return {FocusKind::Protected, {}};
    return {FocusKind::Editable, reply.value()};
}
fcitx_protocol::CommitResult FcitxOutput::commit(const DirectTarget &target, const QString &text) const {
    if (!authorized() || target.kind != FocusKind::Editable || target.ticket.isEmpty() || text.isEmpty() ||
        text.toUtf8().size() > fcitx_protocol::maxTextBytes)
        return CommitResult::Rejected;
    const QDBusReply<uint> reply = request(owner_, "Commit", {token_, target.ticket, text});
    if (reply.isValid() && reply.value() <= static_cast<uint>(CommitResult::Protected))
        return static_cast<CommitResult>(reply.value());
    return CommitResult::Rejected;
}
void FcitxOutput::cancel(const DirectTarget &target) const {
    if (authorized() && !target.ticket.isEmpty())
        request(owner_, "Cancel", {token_, target.ticket});
}
} // namespace ptd
