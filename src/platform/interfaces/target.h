#pragma once
#include "commit_result.h"
#include <QString>
#include <cstdint>

namespace ptd {
enum class FocusKind { Unknown, Editable, Protected };
enum class AccessibilityStatus { Unavailable, Disabled, Enabled };
struct FocusSnapshot {
    FocusKind kind = FocusKind::Unknown;
    std::uint64_t generation = 0;
};
// An opaque, single-use reference owned by its issuing adapter.
struct DirectTarget {
    FocusKind kind = FocusKind::Unknown;
    QString ticket;
    QString reason; // Localized rejection only, never field contents or titles.
};
} // namespace ptd
