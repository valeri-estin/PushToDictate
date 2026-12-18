#include "controller.h"
namespace ptd {
void Controller::configure(bool ready) {
    ready_ = ready;
    if (state_ == State::Ready || state_ == State::Setup)
        state_ = ready ? State::Ready : State::Setup;
}
std::optional<Controller::Job> Controller::press() {
    if (held_)
        return {};
    held_ = true;
    if (state_ != State::Ready)
        return {};
    active_ = ++serial_;
    state_ = State::Starting;
    return active_;
}
bool Controller::started(Job id) {
    if (!matches(id) || state_ != State::Starting || !held_)
        return false;
    state_ = State::Recording;
    return true;
}
bool Controller::release() {
    held_ = false;
    if (state_ == State::Starting) {
        cancel();
        return false;
    }
    return limit();
}
bool Controller::limit() {
    if (state_ != State::Recording)
        return false;
    state_ = State::Processing;
    return true;
}
bool Controller::result(Job id) {
    if (!matches(id) || state_ != State::Processing)
        return false;
    state_ = State::Output;
    return true;
}
bool Controller::finish(Job id) {
    if (!matches(id) || state_ != State::Output)
        return false;
    cancel();
    return true;
}
void Controller::cancel() {
    active_.reset();
    if (state_ != State::Paused)
        state_ = ready_ ? State::Ready : State::Setup;
}
void Controller::pause() {
    cancel();
    state_ = State::Paused;
}
void Controller::resume(bool ready) {
    held_ = false;
    ready_ = ready;
    state_ = ready ? State::Ready : State::Setup;
}
void Controller::deviceLost() {
    ready_ = false;
    cancel();
    held_ = false;
}
} // namespace ptd
