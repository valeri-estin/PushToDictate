#pragma once
#include "output.h"
#include <functional>
#include <qt_windows.h>

namespace ptd::windows {
QString eligibleCanvas(const EditTarget &target, const QStringList &exclusions);
bool typeUnicode(const QString &text, const std::function<bool()> &stillCurrent);
} // namespace ptd::windows
