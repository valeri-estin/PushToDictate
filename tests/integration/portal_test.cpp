#include "platform/common/factory.h"
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <functional>
#include <iostream>

namespace {
const QString service = "org.freedesktop.portal.Desktop";
const QString root = "/org/freedesktop/portal/desktop";
const QString iface = "org.freedesktop.portal.GlobalShortcuts";
const QString control = "org.example.PortalTest";
const QString accessibilityService = "org.a11y.Bus";
const QString accessibilityPath = "/org/a11y/bus";
} // namespace
struct TestShortcut {
    QString id;
    QVariantMap properties;
};
Q_DECLARE_METATYPE(TestShortcut)
QDBusArgument &operator<<(QDBusArgument &argument, const TestShortcut &shortcut) {
    argument.beginStructure();
    argument << shortcut.id << shortcut.properties;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, TestShortcut &shortcut) {
    argument.beginStructure();
    argument >> shortcut.id >> shortcut.properties;
    argument.endStructure();
    return argument;
}

class FakeAccessibility : public QDBusVirtualObject {
  public:
    QString introspect(const QString &) const override {
        return {};
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override {
        const auto args = message.arguments();
        if (message.interface() != "org.freedesktop.DBus.Properties" || args.size() < 2 ||
            args[0].toString() != "org.a11y.Status")
            return false;
        const auto property = args[1].toString();
        if (message.member() == "Get" && (property == "IsEnabled" || property == "ScreenReaderEnabled")) {
            bus.send(
                message.createReply(QVariant::fromValue(QDBusVariant(property == "IsEnabled" && enabled_))));
            return true;
        }
        if (message.member() == "Set" && property == "IsEnabled" && args.size() == 3 &&
            args[2].value<QDBusVariant>().variant().toBool()) {
            enabled_ = true;
            bus.send(message.createReply());
            return true;
        }
        return false;
    }

  private:
    bool enabled_ = false;
};
class FakePortal : public QDBusVirtualObject {
  public:
    QString introspect(const QString &path) const override {
        if (path != root)
            return {};
        return R"xml(<interface name="org.freedesktop.portal.GlobalShortcuts">
          <property name="version" type="u" access="read"/>
          <method name="CreateSession"><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
          <method name="ListShortcuts"><arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
          <method name="BindShortcuts"><arg type="o" direction="in"/><arg type="a(sa{sv})" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
        </interface><interface name="org.freedesktop.portal.RemoteDesktop">
          <method name="CreateSession"><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
          <method name="SelectDevices"><arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
          <method name="Start"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
          <method name="NotifyKeyboardKeysym"><arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="in"/></method>
        </interface>)xml";
    }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override {
        const auto method = message.member();
        if (message.interface() == "org.freedesktop.DBus.Properties" && method == "Get") {
            const bool devices = message.arguments().value(1).toString() == "AvailableDeviceTypes";
            bus.send(
                message.createReply(QVariant::fromValue(QDBusVariant(devices ? deviceTypes_ : uint(1)))));
            return true;
        }
        if (message.interface() == "org.freedesktop.portal.Session" && method == "Close") {
            if (message.path() == session_)
                session_.clear();
            if (message.path() == outputSession_)
                outputSession_.clear();
            bus.send(message.createReply());
            return true;
        }
        if (message.interface() == control) {
            if (method == "PointerOnly") {
                deviceTypes_ = 2;
            } else if (method == "Keyboard") {
                deviceTypes_ = 1;
            } else if (method == "Assign") {
                dictation_ = "Ins";
                confirmation_ = "F14";
                signal(bus, "ShortcutsChanged",
                       {QVariant::fromValue(QDBusObjectPath(session_)), shortcuts()});
            } else if (method == "Press" || method == "Release") {
                const auto action = message.arguments().value(0).toString();
                signal(bus, method == "Press" ? "Activated" : "Deactivated",
                       {QVariant::fromValue(QDBusObjectPath(session_)), action,
                        QVariant::fromValue(qulonglong(1)), QVariantMap{}});
            } else if (method == "Keys") {
                bus.send(message.createReply(QVariant(keys_)));
                return true;
            } else if (method == "Counts") {
                bus.send(message.createReply({created_, bound_, validToken_}));
                return true;
            }
            bus.send(message.createReply());
            return true;
        }
        const bool remote = message.interface() == "org.freedesktop.portal.RemoteDesktop";
        if (!remote && message.interface() != iface)
            return false;
        if (remote && method == "NotifyKeyboardKeysym") {
            if (message.arguments().value(0).value<QDBusObjectPath>().path() != outputSession_)
                return false;
            keys_ << QString("%1:%2")
                         .arg(message.arguments().at(2).toInt())
                         .arg(message.arguments().at(3).toUInt());
            bus.send(message.createReply());
            return true;
        }
        const auto options = qdbus_cast<QVariantMap>(message.arguments().last());
        auto sender = message.service();
        sender.remove(0, 1);
        sender.replace('.', '_');
        const auto requestPath = root + "/request/" + sender + "/" + options.value("handle_token").toString();
        QVariantMap result;
        if (remote) {
            if (method == "CreateSession") {
                outputSession_ =
                    root + "/session/" + sender + "/" + options.value("session_handle_token").toString();
                result["session_handle"] = outputSession_;
            } else if (method == "Start")
                result["devices"] = uint(1);
            else if (method != "SelectDevices")
                return false;
        } else if (method == "CreateSession") {
            const auto stable = options.value("session_handle_token").toString();
            validToken_ = validToken_ && stable == "pushtodictate_global_shortcuts" && session_.isEmpty();
            session_ = root + "/session/" + sender + "/" + stable;
            ++created_;
            result["session_handle"] = session_;
        } else if (method == "BindShortcuts") {
            ++bound_;
            hasActions_ = true;
            result["shortcuts"] = shortcuts();
        } else if (method == "ListShortcuts") {
            result["shortcuts"] = shortcuts();
        } else
            return false;
        bus.send(message.createReply(QVariant::fromValue(QDBusObjectPath(requestPath))));
        QTimer::singleShot(0, this, [bus, requestPath, result] {
            auto response =
                QDBusMessage::createSignal(requestPath, "org.freedesktop.portal.Request", "Response");
            response.setArguments({uint(0), result});
            bus.send(response);
        });
        return true;
    }

  private:
    uint deviceTypes_ = 1;
    QVariant shortcuts() const {
        QList<TestShortcut> actions;
        if (hasActions_)
            actions = {{"dictate", {{"trigger_description", dictation_}}},
                       {"confirm", {{"trigger_description", confirmation_}}}};
        return QVariant::fromValue(actions);
    }
    void signal(const QDBusConnection &bus, const QString &name, const QVariantList &args) {
        auto event = QDBusMessage::createSignal(root, iface, name);
        event.setArguments(args);
        bus.send(event);
    }
    QString session_, dictation_, confirmation_, outputSession_;
    QStringList keys_;
    bool hasActions_ = false, validToken_ = true;
    int created_ = 0, bound_ = 0;
};
namespace {
bool until(const std::function<bool()> &condition) {
    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed() < 5000) {
        QCoreApplication::processEvents();
        if (condition())
            return true;
        QThread::msleep(5);
    }
    return false;
}
QDBusMessage call(const QString &method, const QVariantList &args = {}) {
    auto message = QDBusMessage::createMethodCall(service, root, control, method);
    message.setArguments(args);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
}
bool counts(int created, int bound) {
    const auto args = call("Counts").arguments();
    return args.size() == 3 && args[0].toInt() == created && args[1].toInt() == bound && args[2].toBool();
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
    QTemporaryDir config;
    CHECK(config.isValid());
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    QCoreApplication app(argc, argv);
    qDBusRegisterMetaType<TestShortcut>();
    qDBusRegisterMetaType<QList<TestShortcut>>();
    if (app.arguments().contains("--fake-portal")) {
        auto bus = QDBusConnection::sessionBus();
        FakePortal backend;
        FakeAccessibility accessibility;
        if (!bus.registerService(service) ||
            !bus.registerVirtualObject(root, &backend, QDBusConnection::SubPath) ||
            !bus.registerService(accessibilityService) ||
            !bus.registerVirtualObject(accessibilityPath, &accessibility))
            return 1;
        std::cout << "ready" << std::endl;
        return app.exec();
    }
    const bool kde = !app.arguments().contains("--gnome");
    qputenv("XDG_CURRENT_DESKTOP", kde ? "KDE" : "ubuntu:GNOME");
    const int initial = kde ? 2 : 1;
    QProcess backend;
    backend.start(app.applicationFilePath(), {"--fake-portal"});
    CHECK(backend.waitForReadyRead(5000));
    CHECK(backend.readAllStandardOutput().contains("ready"));
    auto platform = ptd::PlatformFactory::create();
    CHECK(platform->labels().shortcutLocation.contains("KDE") == kde);
    CHECK(platform->labels().privacy.contains("KDE") == kde);
    auto &focus = platform->focus();
    auto &login = platform->autostart();
    QString error;
    QFile entry(config.filePath("autostart/dev.estin.PushToDictate.desktop"));
    CHECK(login.update(true, error) && login.enabled());
    CHECK(entry.open(QIODevice::ReadOnly));
    CHECK(entry.readAll().contains("\" --autostart\n"));
    entry.close();
    CHECK(login.update(false, error) && !entry.exists());
    CHECK(entry.open(QIODevice::WriteOnly));
    CHECK(entry.write("unmanaged") == 9);
    entry.close();
    CHECK(!login.update(true, error) && !login.update(false, error));
    CHECK(entry.open(QIODevice::ReadOnly) && entry.readAll() == "unmanaged");
    CHECK(platform->pasteOutput().id() == "portal" && platform->directOutput().id() == "fcitx");
    CHECK(focus.accessibility() == ptd::AccessibilityStatus::Disabled);
    const auto report = platform->inspect().result();
    CHECK(report.shortcuts.available && !report.shortcuts.authorized);
    CHECK(!report.direct.available && !report.paste.available && !report.overlay.available);
    CHECK(report.notes.join(" ").contains(kde ? "KDE" : "ubuntu:GNOME"));
    CHECK(focus.accessibility() == ptd::AccessibilityStatus::Disabled);
    CHECK(focus.enableAccessibility());
    CHECK(focus.accessibility() == ptd::AccessibilityStatus::Enabled);
    const auto enabled = platform->inspect().result();
    CHECK(enabled.paste.available == enabled.paste.supported);
    CHECK(!enabled.paste.authorized);
    call("PointerOnly");
    CHECK(!platform->inspect().result().paste.available);
    call("Keyboard");
    auto &portal = platform->trigger();
    int pressed = 0, released = 0, confirmed = 0, lost = 0;
    QObject::connect(&portal, &ptd::ITrigger::pressed, [&] { ++pressed; });
    QObject::connect(&portal, &ptd::ITrigger::released, [&] { ++released; });
    QObject::connect(&portal, &ptd::ITrigger::confirmReleased, [&] { ++confirmed; });
    QObject::connect(&portal, &ptd::ITrigger::lost, [&] { ++lost; });
    portal.bind({}, {});
    CHECK(until([&] { return !portal.pending(); }));
    CHECK(counts(initial, 1)); // First KDE registration reattaches once to its newly created component.
    CHECK(!portal.bound());    // KDE initially returns action names, but no assigned key.
    call("Assign");
    CHECK(until([&] { return portal.bound() && portal.dictationShortcut() == "Ins"; }));
    call("Press", {"dictate"});
    call("Press", {"dictate"});
    call("Release", {"dictate"});
    call("Release", {"dictate"});
    CHECK(until([&] { return pressed == 1 && released == 1; }));
    call("Release", {"confirm"});
    call("Press", {"confirm"});
    call("Release", {"confirm"});
    CHECK(until([&] { return confirmed == 1; }));
    // Pause/resume uses one persistent identity and does not display configuration again.
    portal.close();
    portal.restore("Ins");
    CHECK(until([&] { return portal.bound() && !portal.pending(); }));
    CHECK(counts(initial + 1, 1));
    portal.bind({}, {});
    CHECK(until([&] { return portal.bound() && !portal.pending(); }));
    CHECK(counts(initial + 2, 2));
    auto &output = platform->pasteOutput();
    CHECK(!output.requestPaste());
    output.authorize();
    CHECK(until([&] { return output.authorized(); }));
    CHECK(output.requestPaste());
    CHECK(call("Keys").arguments().value(0).toStringList() ==
          QStringList({"65507:1", "118:1", "118:0", "65507:0"}));
    output.close();
    CHECK(!output.requestPaste());
    call("Press", {"dictate"});
    CHECK(until([&] { return pressed == 2; }));
    backend.terminate();
    backend.waitForFinished(2000);
    CHECK(until([&] { return lost == 1 && !portal.bound(); }));
    CHECK(released == 1); // The disappearing service cannot fabricate a release or output.
    CHECK(focus.accessibility() == ptd::AccessibilityStatus::Unavailable);
    CHECK(!focus.enableAccessibility());
    const auto missing = platform->inspect().result();
    CHECK(!missing.shortcuts.available && !missing.paste.available);
    CHECK(missing.notes.join(" ").contains("GlobalShortcuts"));
    auto bus = QDBusConnection::sessionBus();
    const QString screen = kde ? "org.freedesktop.ScreenSaver" : "org.gnome.ScreenSaver";
    CHECK(bus.registerService(screen));
    bool locked = false;
    QObject::connect(&platform->session(), &ptd::ISessionMonitor::locked, [&] { locked = true; });
    auto lock =
        QDBusMessage::createSignal(kde ? "/ScreenSaver" : "/org/gnome/ScreenSaver", screen, "ActiveChanged");
    lock << true;
    CHECK(bus.send(lock));
    CHECK(until([&] { return locked; }));
    return 0;
}
