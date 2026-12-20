#pragma once
#include "platform/interfaces/desktop.h"
#include <QTimer>
#include <array>
#include <qt_windows.h>

namespace ptd::windows {
class Overlay final : public IOverlay {
  public:
    explicit Overlay(bool enabled);
    ~Overlay() override {
        shutdown();
    }
    void record(float peak, const QString &time) override;
    void processing() override;
    void test() override;
    void hide() override;
    void shutdown() override;
    bool available() const {
        return enabled_;
    }
    HWND handle() const {
        return hwnd_;
    }
    bool visible() const {
        return hwnd_ && IsWindowVisible(hwnd_);
    }

  private:
    enum class State { Hidden, Test, Recording, Processing };
    State state_ = State::Hidden;
    bool enabled_;
    HWND hwnd_ = nullptr;
    QString time_;
    std::array<float, 17> levels_{};
    QTimer reposition_;
    void present();
    bool draw();
};
} // namespace ptd::windows
