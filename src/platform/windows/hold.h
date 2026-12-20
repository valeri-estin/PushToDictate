#pragma once
#include <utility>

namespace ptd::windows {
// WM_HOTKEY can arrive after release. Never start a stale or repeated hold.
class Hold {
    bool active_ = false;

  public:
    bool press(bool down) {
        return down && !std::exchange(active_, true);
    }
    bool releaseIfUp(bool down) {
        return !down && std::exchange(active_, false);
    }
    void cancel() {
        active_ = false;
    }
};
} // namespace ptd::windows
