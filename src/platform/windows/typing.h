#pragma once
#include "output.h"
#include <functional>
#include <qt_windows.h>

namespace ptd::windows {
QString approvedCanvas(const EditTarget &target, const QJsonObject &grants);
bool typeUnicode(const QString &text, const std::function<bool()> &stillCurrent);
} // namespace ptd::windows
