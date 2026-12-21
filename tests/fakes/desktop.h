#pragma once
#include "platform/interfaces/desktop.h"

namespace ptd::test {
struct Trigger final : ITrigger {
    bool connected = true;
    bool available() const override {
        return connected;
    }
    bool bound() const override {
        return connected;
    }
    bool pending() const override {
        return false;
    }
    QString dictationShortcut() const override {
        return "F13";
    }
    QString confirmationShortcut() const override {
        return "F14";
    }
    std::function<void(const QString &, const SaveShortcut &)> onBind;
    void bind(const QString &stored, const SaveShortcut &save) override {
        if (onBind)
            onBind(stored, save);
        connected = true;
    }
    void restore(const QString &) override {
        connected = true;
    }
    void close() override {
        connected = false;
    }
};
struct Guard final : IFocusGuard {
    std::uint64_t generation = 1;
    FocusKind kind = FocusKind::Editable;
    AccessibilityStatus accessibility() const override {
        return AccessibilityStatus::Enabled;
    }
    bool enableAccessibility() override {
        return true;
    }
    bool start() override {
        return true;
    }
    FocusSnapshot snapshot() const override {
        return {kind, generation};
    }
    bool unchanged(const FocusSnapshot &initial) const override {
        return kind == FocusKind::Editable && initial.generation == generation;
    }
    void invalidate() override {
        ++generation;
    }
};
struct Paste final : IPasteOutput {
    int requests = 0;
    bool granted = true;
    QString id() const override {
        return "portal";
    }
    bool authorized() const override {
        return granted;
    }
    void authorize() override {
        granted = true;
    }
    void close() override {
        granted = false;
    }
    bool requestPaste() override {
        ++requests;
        return granted;
    }
};
struct Direct final : IDirectOutput {
    mutable int requests = 0;
    mutable int generation = 0;
    bool granted = false;
    FocusKind targetKind = FocusKind::Editable;
    CommitResult result = CommitResult::Requested;
    QString id() const override {
        return "fixture-direct";
    }
    bool authorized() const override {
        return granted;
    }
    bool authorize() override {
        return granted = true;
    }
    void close() override {
        granted = false;
        ++generation;
    }
    DirectTarget acquire() const override {
        if (targetKind != FocusKind::Editable)
            return {targetKind, {}, "field unavailable"};
        return {FocusKind::Editable, QString::number(++generation)};
    }
    CommitResult commit(const DirectTarget &target, const QString &) const override {
        ++requests;
        if (!granted || target.ticket != QString::number(generation))
            return CommitResult::Rejected;
        ++generation;
        return result;
    }
    void cancel(const DirectTarget &target) const override {
        if (target.ticket == QString::number(generation))
            ++generation;
    }
};
class Desktop final : public IPlatformServices,
                      public IClipboard,
                      public IOverlay,
                      public IAutostart,
                      public ITypingApps {
  public:
    Desktop();
    QStringList candidates, exclusions;
    ITypingApps *typingApps() override {
        return this;
    }
    QStringList runningApps() const override {
        return candidates;
    }
    void setExclusions(const QStringList &apps) override {
        exclusions = apps;
    }
    Trigger keys;
    Guard guard;
    Paste paste;
    Direct direct;
    ISessionMonitor monitor;
    PlatformLabels strings;
    int copies = 0;
    bool changeDuringCopy = false;
    bool login = false;
    bool previewVisible = false;
    ITrigger &trigger() override {
        return keys;
    }
    ISessionMonitor &session() override {
        return monitor;
    }
    IFocusGuard &focus() override {
        return guard;
    }
    IPasteOutput &pasteOutput() override {
        return paste;
    }
    IDirectOutput &directOutput() override {
        return direct;
    }
    IClipboard &clipboard() override {
        return *this;
    }
    IOverlay &overlay() override {
        return *this;
    }
    IAutostart &autostart() override {
        return *this;
    }
    PlatformCapabilities support() const override;
    QFuture<PlatformCapabilities> inspect() const override {
        auto report = support();
        report.notes << "fixture report";
        return QtFuture::makeReadyValueFuture(report);
    }
    QString sessionName() const override {
        return "test";
    }
    const PlatformLabels &labels() const override {
        return strings;
    }
    void copy(const QString &) override {
        ++copies;
    }
    bool copyForOutput(const QString &text) override;
    void record(float, const QString &) override {}
    void processing() override {}
    void test() override {
        previewVisible = true;
    }
    void hide() override {
        previewVisible = false;
    }
    void shutdown() override {}
    bool update(bool enabled, QString &) override {
        login = enabled;
        return true;
    }
    bool enabled() const override {
        return login;
    }
};
} // namespace ptd::test
