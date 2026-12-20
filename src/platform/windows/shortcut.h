#pragma once
#include "platform/interfaces/desktop.h"
#include <QDialog>
#include <optional>
#include <qt_windows.h>

namespace ptd::windows {
struct Chord {
    UINT mods = 0, vk = 0;
    bool matches(LPARAM data) const {
        return HIWORD(data) == vk && (LOWORD(data) & ~MOD_NOREPEAT) == mods;
    }
};
std::optional<Chord> parseShortcut(const QString &name);

class Registration {
    QString name_;
    Chord chord_;
    int id_ = 0;

  public:
    const QString &name() const {
        return name_;
    }
    const Chord &chord() const {
        return chord_;
    }
    bool matches(const MSG &event) const {
        return !name_.isEmpty() && event.message == WM_HOTKEY && event.wParam == static_cast<WPARAM>(id_) &&
               chord_.matches(event.lParam);
    }
    QString apply(HWND receiver, const QString &name, const ITrigger::SaveShortcut &save);
    void clear(HWND receiver);
};

class ShortcutDialog final : public QDialog {
  public:
    using Apply = std::function<QString(const QString &)>;
    ShortcutDialog(QWidget *parent, const QString &stored, Apply apply);
};
} // namespace ptd::windows
