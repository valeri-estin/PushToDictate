#pragma once
#include <QStringList>

namespace ptd {
inline QString desktopName() {
    auto name = qEnvironmentVariable("XDG_CURRENT_DESKTOP").trimmed();
    if (name.isEmpty())
        name = qEnvironmentVariable("XDG_SESSION_DESKTOP").trimmed();
    if (name.isEmpty() && qEnvironmentVariableIsSet("KDE_FULL_SESSION"))
        return "KDE";
    return name.left(100).simplified();
}
inline bool isDesktop(const QString &name) {
    return desktopName().split(':').contains(name, Qt::CaseInsensitive);
}
inline bool kdeSession() {
    return isDesktop("KDE") || isDesktop("plasma");
}
} // namespace ptd
