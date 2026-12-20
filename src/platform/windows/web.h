#pragma once
#include "output.h"
#include <QCryptographicHash>
#include <QTextBoundaryFinder>
#include <functional>
#include <optional>

namespace ptd::windows {
inline bool webHost(const QString &window, const QString &control) {
    return (window == "Chrome_WidgetWin_1" &&
            (control == window || control == "Chrome_RenderWidgetHostHWND")) ||
           (window == "MozillaWindowClass" && control == window);
}

inline constexpr qsizetype maxWebUnits = 65536;

// Keep only a change detector and a UTF-16 position in the one-use ticket.
inline WebCaret webCaret(QStringView value, qsizetype offset) {
    if (value.size() > maxWebUnits || offset < 0 || offset > value.size() || value.contains(QChar(0)) ||
        !value.isValidUtf16())
        return {};
    if (offset > 0 && offset < value.size()) {
        QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, value);
        boundary.setPosition(offset);
        if (!boundary.isAtBoundary())
            return {};
    }
    const QByteArrayView bytes(reinterpret_cast<const char *>(value.utf16()), value.size() * 2);
    return {offset, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256)};
}

inline QString webInsertion(const WebCaret &expected, QStringView current, QStringView text) {
    if (!expected.valid() || text.isEmpty() || text.size() > maxWebUnits - current.size() ||
        text.contains(QChar(0)) || !text.isValidUtf16() || webCaret(current, expected.offset) != expected)
        return {};
    QString result;
    result.reserve(current.size() + text.size());
    result.append(current.left(expected.offset)).append(text).append(current.mid(expected.offset));
    return result;
}

struct WebField {
    std::optional<bool> password;
    bool edit = false, focused = false, enabled = false, inDocument = false, sameProcess = false,
         writable = false;
    WebCaret caret;
    QList<int> runtimeId;
    FocusKind kind() const {
        if (password.value_or(false))
            return FocusKind::Protected;
        if (!password || !edit || !focused || !enabled || !inDocument || !sameProcess || !writable ||
            !caret.valid() || runtimeId.isEmpty())
            return FocusKind::Unknown;
        return FocusKind::Editable;
    }
};

WebField inspectWeb(const EditTarget &host);
bool writeWeb(const EditTarget &target, const QString &text, const std::function<bool()> &stillCurrent);
} // namespace ptd::windows
