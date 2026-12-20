#pragma once
#include "platform/interfaces/desktop.h"
#include <cstdint>
#include <memory>
namespace ptd {
class FocusGuard final : public IFocusGuard {
  public:
    FocusGuard();
    ~FocusGuard();
    static AccessibilityStatus desktopAccessibility();
    static bool enableDesktopAccessibility();
    AccessibilityStatus accessibility() const override {
        return desktopAccessibility();
    }
    bool enableAccessibility() override {
        return enableDesktopAccessibility();
    }
    bool start() override;
    FocusSnapshot snapshot() const override;
    bool unchanged(const FocusSnapshot &initial) const override;
    void invalidate() override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace ptd
