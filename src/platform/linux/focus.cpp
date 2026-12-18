#include "focus.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#ifdef PTD_ATSPI
#include <atspi/atspi.h>
#endif
namespace ptd {
namespace {
QDBusMessage accessibilityProperty(const QString &method, const QString &property) {
    auto message = QDBusMessage::createMethodCall("org.a11y.Bus", "/org/a11y/bus",
                                                  "org.freedesktop.DBus.Properties", method);
    message.setAutoStartService(false);
    message.setArguments({"org.a11y.Status", property});
    return message;
}
} // namespace
struct FocusGuard::Impl {
    std::uint64_t generation = 0;
#ifdef PTD_ATSPI
    AtspiEventListener *listener = nullptr;
    AtspiAccessible *focused = nullptr;
    bool registered = false;
    static void event(AtspiEvent *event, void *context) {
        auto *self = static_cast<Impl *>(context);
        ++self->generation;
        if (event->detail1 && event->source) {
            if (self->focused)
                g_object_unref(self->focused);
            self->focused = static_cast<AtspiAccessible *>(g_object_ref(event->source));
        } else if (self->focused == event->source) {
            g_object_unref(self->focused);
            self->focused = nullptr;
        }
        g_boxed_free(ATSPI_TYPE_EVENT, event);
    }
    ~Impl() {
        if (listener) {
            if (registered)
                atspi_event_listener_deregister(listener, "object:state-changed:focused", nullptr);
            g_object_unref(listener);
        }
        if (focused)
            g_object_unref(focused);
    }
#endif
};
FocusGuard::FocusGuard() : impl_(std::make_unique<Impl>()) {}
FocusGuard::~FocusGuard() = default;
AccessibilityStatus FocusGuard::desktopAccessibility() {
    auto bus = QDBusConnection::sessionBus();
    const QDBusReply<QDBusVariant> enabled =
        bus.call(accessibilityProperty("Get", "IsEnabled"), QDBus::Block, 1000);
    const QDBusReply<QDBusVariant> screenReader =
        bus.call(accessibilityProperty("Get", "ScreenReaderEnabled"), QDBus::Block, 1000);
    if ((enabled.isValid() && enabled.value().variant().toBool()) ||
        (screenReader.isValid() && screenReader.value().variant().toBool()))
        return AccessibilityStatus::Enabled;
    if (enabled.isValid() && screenReader.isValid())
        return AccessibilityStatus::Disabled;
    return AccessibilityStatus::Unavailable;
}
bool FocusGuard::enableDesktopAccessibility() {
    const auto status = desktopAccessibility();
    if (status != AccessibilityStatus::Disabled)
        return status == AccessibilityStatus::Enabled;
    auto message = accessibilityProperty("Set", "IsEnabled");
    message.setArguments({"org.a11y.Status", "IsEnabled", QVariant::fromValue(QDBusVariant(true))});
    const auto reply = QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
    return reply.type() == QDBusMessage::ReplyMessage &&
           desktopAccessibility() == AccessibilityStatus::Enabled;
}
bool FocusGuard::start() {
#ifdef PTD_ATSPI
    if (impl_->registered)
        return true;
    if (atspi_init() != 0 && !atspi_is_initialized())
        return false;
    atspi_set_timeout(1000, 1000);
    if (!impl_->listener)
        impl_->listener = atspi_event_listener_new(&Impl::event, impl_.get(), nullptr);
    GError *error = nullptr;
    impl_->registered =
        atspi_event_listener_register(impl_->listener, "object:state-changed:focused", &error);
    if (error)
        g_error_free(error);
    return impl_->registered;
#else
    return false;
#endif
}
FocusSnapshot FocusGuard::snapshot() const {
    FocusSnapshot result{FocusKind::Unknown, impl_->generation};
#ifdef PTD_ATSPI
    if (!impl_->registered || !impl_->focused)
        return result;
    auto *object = impl_->focused;
    g_object_ref(object);
    atspi_accessible_clear_cache_single(object);
    GError *error = nullptr;
    const auto role = atspi_accessible_get_role(object, &error);
    if (error) {
        g_error_free(error);
        g_object_unref(object);
        return result;
    }
    auto *states = atspi_accessible_get_state_set(object);
    const bool focused = states && atspi_state_set_contains(states, ATSPI_STATE_FOCUSED) &&
                         !atspi_state_set_contains(states, ATSPI_STATE_DEFUNCT);
    const bool editable = states && atspi_state_set_contains(states, ATSPI_STATE_EDITABLE);
    if (states)
        g_object_unref(states);
    if (focused && role == ATSPI_ROLE_PASSWORD_TEXT)
        result.kind = FocusKind::Protected;
    else if (focused && editable && (role == ATSPI_ROLE_ENTRY || role == ATSPI_ROLE_TEXT))
        result.kind = FocusKind::Editable;
    if (result.kind == FocusKind::Editable) {
        // Inspect only role metadata along the ancestor chain; no text or names.
        auto *node = static_cast<AtspiAccessible *>(g_object_ref(object));
        int depth = 0;
        while (node && depth++ < 32) {
            GError *failure = nullptr;
            const auto ancestorRole = atspi_accessible_get_role(node, &failure);
            if (failure) {
                g_error_free(failure);
                result.kind = FocusKind::Unknown;
                g_object_unref(node);
                node = nullptr;
                break;
            }
            if (ancestorRole == ATSPI_ROLE_PASSWORD_TEXT) {
                result.kind = FocusKind::Protected;
                g_object_unref(node);
                node = nullptr;
                break;
            }
            if (ancestorRole == ATSPI_ROLE_TERMINAL) {
                result.kind = FocusKind::Unknown;
                g_object_unref(node);
                node = nullptr;
                break;
            }
            auto *parent = atspi_accessible_get_parent(node, &failure);
            g_object_unref(node);
            node = parent;
            if (failure) {
                g_error_free(failure);
                result.kind = FocusKind::Unknown;
                break;
            }
        }
        if (node) {
            g_object_unref(node);
            result.kind = FocusKind::Unknown;
        }
    }
    g_object_unref(object);
    if (result.generation != impl_->generation)
        result.kind = FocusKind::Unknown;
#endif
    return result;
}
bool FocusGuard::unchanged(const FocusSnapshot &initial) const {
    const auto current = snapshot();
    return initial.kind == FocusKind::Editable && current.kind == FocusKind::Editable &&
           initial.generation == current.generation;
}
void FocusGuard::invalidate() {
    ++impl_->generation;
#ifdef PTD_ATSPI
    if (impl_->focused) {
        g_object_unref(impl_->focused);
        impl_->focused = nullptr;
    }
#endif
}
} // namespace ptd
