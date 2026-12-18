#pragma once
#include <cstdint>
#include <optional>

namespace ptd {
enum class State { Setup, Ready, Starting, Recording, Processing, Output, Paused };
// The GUI thread owns this state machine. All asynchronous events carry a job ID.
class Controller {
  public:
    using Job = std::uint64_t;
    State state() const {
        return state_;
    }
    std::optional<Job> active() const {
        return active_;
    }
    bool matches(Job id) const {
        return active_ == id;
    }
    void configure(bool ready);
    std::optional<Job> press();
    bool started(Job id);
    bool release();
    bool limit();
    bool held() const {
        return held_;
    }
    bool result(Job id);
    bool finish(Job id);
    void cancel();
    void pause();
    void resume(bool ready);
    void deviceLost();

  private:
    State state_ = State::Setup;
    std::optional<Job> active_;
    Job serial_ = 0;
    bool held_ = false;
    bool ready_ = false;
};
} // namespace ptd
