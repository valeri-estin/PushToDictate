#pragma once
#include "output.h"
#include <functional>
#include <optional>

namespace ptd::windows {
inline bool webHost(const QString &window, const QString &control) {
    return (window == "Chrome_WidgetWin_1" &&
            (control == window || control == "Chrome_RenderWidgetHostHWND")) ||
           (window == "MozillaWindowClass" && control == window);
}

struct WebField {
    std::optional<bool> password;
    bool edit = false, focused = false, enabled = false, inDocument = false, sameProcess = false,
         writable = false, empty = false;
    QList<int> runtimeId;
    FocusKind kind() const {
        if (password.value_or(false))
            return FocusKind::Protected;
        if (!password || !edit || !focused || !enabled || !inDocument || !sameProcess || !writable ||
            !empty || runtimeId.isEmpty())
            return FocusKind::Unknown;
        return FocusKind::Editable;
    }
};

WebField inspectWeb(const EditTarget &host);
bool writeWeb(const EditTarget &target, const QString &text, const std::function<bool()> &stillCurrent);
} // namespace ptd::windows
