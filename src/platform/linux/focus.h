#pragma once
#include <cstdint>
#include <memory>
namespace ptd {
enum class FocusKind { Unknown, Editable, Protected };
struct FocusSnapshot {
    FocusKind kind = FocusKind::Unknown;
    std::uint64_t generation = 0;
};
class FocusGuard {
  public:
    FocusGuard();
    ~FocusGuard();
    bool start();
    FocusSnapshot snapshot() const;
    bool unchanged(const FocusSnapshot &initial) const;
    void invalidate();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace ptd
