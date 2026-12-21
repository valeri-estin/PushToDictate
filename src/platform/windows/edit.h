#pragma once
#include "output.h"
#include <atomic>
#include <functional>
#include <qt_windows.h>
#include <thread>

namespace ptd::windows {
FocusKind nativeKind(HWND control);
bool insertNative(HWND control, const QString &text, const std::function<bool()> &stillCurrent);

class NativeEdit final : public EditBackend, public ITypingApps {
    std::atomic_uint64_t generation_{1};
    std::atomic_bool watching_{false};
    std::jthread watcher_;
    bool allowed_;
    QStringList exclusions_;

  public:
    explicit NativeEdit(bool allowed) : allowed_(allowed) {}
    ~NativeEdit() override {
        stop();
    }
    QStringList runningApps() const override;
    void setExclusions(const QStringList &apps) override {
        exclusions_ = apps;
        ++generation_;
    }
    bool watch() override;
    void stop() override;
    EditTarget focused() const;
    EditTarget inspect() const override;
    bool replace(const EditTarget &target, const QString &text) override;
};
} // namespace ptd::windows
