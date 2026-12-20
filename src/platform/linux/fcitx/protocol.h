#pragma once
#include "platform/interfaces/commit_result.h"

namespace ptd::fcitx_protocol {
inline constexpr char service[] = "dev.estin.PushToDictate.Fcitx5";
inline constexpr char client[] = "dev.estin.PushToDictate.InputClient";
inline constexpr char path[] = "/dev/estin/PushToDictate/Fcitx5";
inline constexpr char interface[] = "dev.estin.PushToDictate.Fcitx5";
inline constexpr char tokenFile[] = "pushtodictate-fcitx.token";
inline constexpr char protectedTarget[] = "protected";
inline constexpr unsigned maxTextBytes = 256 * 1024;
using ::ptd::CommitResult;
} // namespace ptd::fcitx_protocol
