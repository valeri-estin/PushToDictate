#include "protocol.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/dbus/bus.h>
#include <fcitx-utils/dbus/objectvtable.h>
#include <fcitx-utils/utf8.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/instance.h>
#include <fcntl.h>
#include <random>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {
using namespace ptd::fcitx_protocol;
using fcitx::CapabilityFlag;
using Clock = std::chrono::steady_clock;

std::string sessionToken() {
    const char *runtime = std::getenv("XDG_RUNTIME_DIR");
    if (!runtime || !*runtime)
        return {};
    const auto name = std::string(runtime) + "/" + tokenFile;
    const int fd = open(name.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return {};
    struct stat status{};
    std::array<char, 65> buffer{};
    const auto size = fstat(fd, &status) == 0 && S_ISREG(status.st_mode) && status.st_uid == getuid() &&
                              (status.st_mode & 077) == 0
                          ? read(fd, buffer.data(), buffer.size())
                          : -1;
    close(fd);
    return size == 64 ? std::string(buffer.data(), 64) : std::string{};
}

std::string ticket() {
    std::random_device random;
    constexpr char digits[] = "0123456789abcdef";
    std::string value;
    value.reserve(32);
    for (int i = 0; i < 16; ++i) {
        const auto byte = random() & 255U;
        value += digits[byte >> 4];
        value += digits[byte & 15];
    }
    return value;
}

class DictationAddon final : public fcitx::AddonInstance, public fcitx::dbus::ObjectVTable<DictationAddon> {
  public:
    explicit DictationAddon(fcitx::Instance *instance)
        : instance_(instance), bus_(fcitx::dbus::BusType::Session) {
        if (!bus_.isOpen() || !bus_.requestName(service, fcitx::dbus::RequestNameFlag::None) ||
            !bus_.addObjectVTable(ptd::fcitx_protocol::path, ptd::fcitx_protocol::interface, *this))
            return;
        bus_.attachEventLoop(&instance_->eventLoop());
        for (auto event : {fcitx::EventType::InputContextFocusIn, fcitx::EventType::InputContextFocusOut,
                           fcitx::EventType::InputContextDestroyed, fcitx::EventType::InputContextReset,
                           fcitx::EventType::InputContextCapabilityChanged,
                           fcitx::EventType::InputContextSurroundingTextUpdated,
                           fcitx::EventType::InputContextCursorRectChanged}) {
            watchers_.push_back(instance_->watchEvent(
                event, fcitx::EventWatcherPhase::Default, [this, event](fcitx::Event &change) {
                    if (event == fcitx::EventType::InputContextFocusIn ||
                        event == fcitx::EventType::InputContextFocusOut ||
                        static_cast<fcitx::InputContextEvent &>(change).inputContext() == context_)
                        invalidate();
                }));
        }
    }
    ~DictationAddon() override {
        releaseSlot();
    }

  private:
    bool authorized(const std::string &token) {
        const auto *message = currentMessage();
        return message && token.size() == 64 && token == sessionToken() &&
               bus_.serviceOwner(client, 250000) == message->sender();
    }
    static bool protectedContext(fcitx::InputContext *context) {
        if (!context)
            return false;
        const auto flags = context->capabilityFlags();
        const auto &program = context->program();
        return flags.test(CapabilityFlag::Password) || flags.test(CapabilityFlag::Sensitive) ||
               flags.test(CapabilityFlag::Terminal) || flags.test(CapabilityFlag::Disable) ||
               program == "kitty" || program == "net.kovidgoyal.kitty";
    }
    static bool eligible(fcitx::InputContext *context) {
        if (!context || !context->hasFocus() || protectedContext(context))
            return false;
        const auto flags = context->capabilityFlags();
        // Chromium's GTK input context supports composition but may deliberately
        // omit surrounding text. Require the complete D-Bus composition contract.
        return flags.test(CapabilityFlag::SurroundingText) ||
               (context->frontendName() == "dbus" && !context->program().empty() &&
                flags.test(CapabilityFlag::Preedit) && flags.test(CapabilityFlag::FormattedPreedit) &&
                flags.test(CapabilityFlag::ClientUnfocusCommit));
    }
    void invalidate() {
        ticket_.clear();
        context_ = nullptr;
        sender_.clear();
    }
    bool ping(const std::string &token) {
        return authorized(token);
    }
    std::string acquire(const std::string &token) {
        if (!authorized(token))
            return {};
        invalidate();
        auto *context = instance_->lastFocusedInputContext();
        if (context && context->hasFocus() && protectedContext(context))
            return protectedTarget;
        if (!eligible(context))
            return {};
        context_ = context;
        sender_ = currentMessage()->sender();
        ticket_ = ticket();
        expires_ = Clock::now() + std::chrono::minutes(15);
        return ticket_;
    }
    uint32_t commit(const std::string &token, const std::string &lease, const std::string &text) {
        if (!authorized(token))
            return static_cast<uint32_t>(CommitResult::Rejected);
        auto *current = instance_->lastFocusedInputContext();
        if (current && current->hasFocus() && protectedContext(current)) {
            invalidate();
            return static_cast<uint32_t>(CommitResult::Protected);
        }
        if (lease.empty() || lease != ticket_ || sender_ != currentMessage()->sender())
            return static_cast<uint32_t>(CommitResult::Rejected);
        auto *context = context_;
        const bool valid = Clock::now() < expires_ && context == instance_->lastFocusedInputContext() &&
                           eligible(context) && !text.empty() && text.size() <= maxTextBytes &&
                           fcitx::utf8::validate(text);
        invalidate(); // A commit request consumes the lease, including failed requests.
        if (!valid)
            return static_cast<uint32_t>(CommitResult::Rejected);
        context->commitString(text);
        return static_cast<uint32_t>(CommitResult::Requested);
    }
    void cancel(const std::string &token, const std::string &lease) {
        if (authorized(token) && lease == ticket_ && sender_ == currentMessage()->sender())
            invalidate();
    }
    FCITX_OBJECT_VTABLE_METHOD(ping, "Ping", "s", "b");
    FCITX_OBJECT_VTABLE_METHOD(acquire, "Acquire", "s", "s");
    FCITX_OBJECT_VTABLE_METHOD(commit, "Commit", "sss", "u");
    FCITX_OBJECT_VTABLE_METHOD(cancel, "Cancel", "ss", "");

    fcitx::Instance *instance_;
    fcitx::dbus::Bus bus_;
    std::vector<std::unique_ptr<fcitx::HandlerTableEntry<fcitx::EventHandler>>> watchers_;
    fcitx::InputContext *context_ = nullptr;
    std::string sender_, ticket_;
    Clock::time_point expires_{};
};

class Factory : public fcitx::AddonFactory {
  public:
    fcitx::AddonInstance *create(fcitx::AddonManager *manager) override {
        return new DictationAddon(manager->instance());
    }
};
} // namespace
FCITX_ADDON_FACTORY(Factory)
