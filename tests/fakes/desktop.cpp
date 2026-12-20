#include "desktop.h"

namespace ptd::test {
Desktop::Desktop() {
    strings.diagnostics = "%1 %2 %3 %4 %5 %6";
    strings.directDenied = "denied";
    strings.directNoTarget = "missing";
    strings.directProtected = "protected";
    strings.directUnconfirmed = "unknown";
}
PlatformCapabilities Desktop::support() const {
    return {{true, keys.available(), keys.bound()},
            {true, true, paste.granted},
            {true, true, direct.granted},
            {true, true, false},
            {true, true, login}};
}
bool Desktop::copyForOutput(const QString &text) {
    copy(text);
    if (changeDuringCopy)
        guard.invalidate();
    return true;
}
} // namespace ptd::test
