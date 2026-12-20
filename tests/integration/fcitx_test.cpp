#include "platform/linux/fcitx/fcitx_output.h"
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QElapsedTimer>
#include <QFile>
#include <QStandardPaths>
#include <QThread>
#include <iostream>

struct Option {
    QString key, value;
};
Q_DECLARE_METATYPE(Option)
QDBusArgument &operator<<(QDBusArgument &argument, const Option &option) {
    argument.beginStructure();
    argument << option.key << option.value;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, Option &option) {
    argument.beginStructure();
    argument >> option.key >> option.value;
    argument.endStructure();
    return argument;
}

namespace {
constexpr char inputService[] = "org.fcitx.Fcitx5";
constexpr char inputInterface[] = "org.fcitx.Fcitx.InputContext1";
constexpr qulonglong surrounding = 1ULL << 6, password = 1ULL << 3, sensitive = 1ULL << 36,
                     terminal = 1ULL << 32, disabled = 1ULL << 40;
constexpr qulonglong preedit = 1ULL << 1, formattedPreedit = 1ULL << 4, unfocusCommit = 1ULL << 5,
                     composition = preedit | formattedPreedit | unfocusCommit;
QDBusMessage call(const QString &path, const QString &interface, const QString &method,
                  const QVariantList &args = {}) {
    auto message = QDBusMessage::createMethodCall(inputService, path, interface, method);
    message.setArguments(args);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
}
QString createContext(const QString &program = "ptd-test") {
    const auto reply = call("/org/freedesktop/portal/inputmethod", "org.fcitx.Fcitx.InputMethod1",
                            "CreateInputContext", {QVariant::fromValue(QList<Option>{{"program", program}})});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    return reply.arguments().first().value<QDBusObjectPath>().path();
}
bool context(const QString &path, const QString &method, const QVariantList &args = {}) {
    return call(path, inputInterface, method, args).type() == QDBusMessage::ReplyMessage;
}
class Receiver : public QObject {
    Q_OBJECT
  public:
    QStringList commits;
  public slots:
    void committed(const QString &text) {
        commits.append(text);
    }
};
bool waitForCount(Receiver &receiver, int count) {
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1500) {
        QCoreApplication::processEvents();
        if (receiver.commits.size() == count)
            return true;
        QThread::msleep(5);
    }
    return false;
}
} // namespace
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            std::cerr << "Line " << __LINE__ << ": " << #x << '\n';                                          \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    qDBusRegisterMetaType<Option>();
    qDBusRegisterMetaType<QList<Option>>();
    ptd::FcitxOutput output;
    CHECK(!output.authorized());
    CHECK(output.authorize());
    CHECK(output.acquire().kind == ptd::FocusKind::Unknown);
    const auto first = createContext(), second = createContext();
    CHECK(!first.isEmpty() && !second.isEmpty());
    Receiver receiver;
    auto bus = QDBusConnection::sessionBus();
    CHECK(bus.connect(inputService, first, inputInterface, "CommitString", &receiver,
                      SLOT(committed(QString))));
    CHECK(bus.connect(inputService, second, inputInterface, "CommitString", &receiver,
                      SLOT(committed(QString))));
    // Modern frontends advertise which capability bits they understand before
    // setting them. Otherwise Fcitx5 masks the legacy-incompatible high bits.
    const auto supported = surrounding | composition | password | sensitive | terminal | disabled;
    CHECK(context(first, "SetSupportedCapability", {supported}));
    CHECK(context(second, "SetSupportedCapability", {supported}));
    CHECK(context(first, "SetCapability", {surrounding}));
    CHECK(context(second, "SetCapability", {surrounding}));
    CHECK(context(first, "FocusIn"));
    auto target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    const QString text = QStringLiteral("Grüße aus Köln");
    // A separate session-bus connection must not reuse a genuine client's lease,
    // even if it is given the test token.
    QFile token(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/" +
                ptd::fcitx_protocol::tokenFile);
    CHECK(token.open(QIODevice::ReadOnly));
    const auto secret = QString::fromLatin1(token.readAll());
    token.close();
    auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "ptd-unregistered-client");
    auto stolen = QDBusMessage::createMethodCall(ptd::fcitx_protocol::service, ptd::fcitx_protocol::path,
                                                 ptd::fcitx_protocol::interface, "Commit");
    stolen.setArguments({secret, target.ticket, text});
    const QDBusReply<uint> refused = other.call(stolen, QDBus::Block, 1000);
    CHECK(refused.isValid() && refused.value() == uint(ptd::fcitx_protocol::CommitResult::Rejected));
    QDBusConnection::disconnectFromBus("ptd-unregistered-client");
    CHECK(context(second, "SetSurroundingText", {QStringLiteral("Test"), uint(4), uint(4)}));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Requested);
    CHECK(waitForCount(receiver, 1));
    CHECK(receiver.commits == QStringList{text});
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(first, "FocusOut"));
    CHECK(context(second, "FocusIn"));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "Reset"));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "SetCursorRect", {10, 20, 1, 15}));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "SetSurroundingText", {QStringLiteral("New"), uint(3), uint(3)}));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    for (auto flag : {password, sensitive, terminal, disabled}) {
        CHECK(context(second, "SetCapability", {surrounding | flag}));
        CHECK(output.acquire().kind == ptd::FocusKind::Protected);
    }
    CHECK(context(second, "SetCapability", {qulonglong(0)}));
    CHECK(output.acquire().kind == ptd::FocusKind::Unknown);
    CHECK(context(second, "SetCapability", {preedit}));
    CHECK(output.acquire().kind == ptd::FocusKind::Unknown);
    CHECK(context(second, "SetCapability", {composition}));
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    const QString secondText = QStringLiteral("Zweites Diktat");
    CHECK(output.commit(target, secondText) == ptd::fcitx_protocol::CommitResult::Requested);
    CHECK(waitForCount(receiver, 2));
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "SetCapability", {composition | password}));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Protected);
    CHECK(context(second, "SetCapability", {surrounding}));
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    output.cancel(target);
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "SetCapability", {surrounding | password}));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Protected);
    CHECK(context(second, "SetCapability", {surrounding}));
    target = output.acquire();
    CHECK(target.kind == ptd::FocusKind::Editable);
    CHECK(context(second, "DestroyIC"));
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    const auto kitty = createContext("kitty");
    CHECK(!kitty.isEmpty());
    CHECK(context(kitty, "SetSupportedCapability", {supported}));
    CHECK(context(kitty, "SetCapability", {surrounding | composition}));
    CHECK(context(kitty, "FocusIn"));
    CHECK(output.acquire().kind == ptd::FocusKind::Protected);
    CHECK(context(kitty, "DestroyIC"));
    output.close();
    CHECK(!output.authorized());
    CHECK(output.commit(target, text) == ptd::fcitx_protocol::CommitResult::Rejected);
    QCoreApplication::processEvents();
    CHECK(receiver.commits == QStringList({text, secondText}));
    CHECK(output.authorize());
    // This daemon belongs only to the private D-Bus test session.
    call("/controller", "org.fcitx.Fcitx.Controller1", "Exit");
    QElapsedTimer shutdown;
    shutdown.start();
    while (output.authorized() && shutdown.elapsed() < 1500) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    CHECK(!output.authorized());
    return 0;
}
#include "fcitx_test.moc"
