#include "platform/windows/shortcut.h"
#include <QApplication>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <cstdio>

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #test);                                \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

using namespace ptd::windows;
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    for (const auto *name : {"Ctrl+Alt+F9", "Ctrl+Shift+D", "Alt+7", "Ctrl+Space", "F13", "F24", "Shift+F8",
                             "Ctrl+Alt+Shift+Left"})
        CHECK(parseShortcut(name));
    for (const auto *name : {"", "X", "Shift+X", "4", "Space", "Ctrl", "Ctrl+Alt+Del", "Meta+K", "Alt+F4",
                             "F12", "Ctrl+F12", "Ctrl+K, Ctrl+D", "unknown"})
        CHECK(!parseShortcut(name));
    const auto key = *parseShortcut("Ctrl+Shift+D");
    CHECK(key.vk == 'D' && key.mods == (MOD_CONTROL | MOD_SHIFT));
    CHECK(key.matches(MAKELPARAM(MOD_CONTROL | MOD_SHIFT, 'D')));
    CHECK(!key.matches(MAKELPARAM(MOD_CONTROL | MOD_SHIFT, 'E')));
    CHECK(!key.matches(MAKELPARAM(MOD_CONTROL, 'D')));

    QString saved;
    ShortcutDialog dialog(nullptr, "Alt+7", [&](const QString &sequence) {
        if (sequence == "Ctrl+Shift+D")
            return QString("conflict");
        saved = sequence;
        return QString();
    });
    auto *edit = dialog.findChild<QKeySequenceEdit *>();
    auto *save = dialog.findChild<QPushButton *>("saveShortcut");
    auto *reset = dialog.findChild<QPushButton *>("resetShortcut");
    auto *remove = dialog.findChild<QPushButton *>("removeShortcut");
    CHECK(edit && save && reset && remove && edit->maximumSequenceLength() == 1);
    CHECK(edit->keySequence() == QKeySequence("Alt+7"));
    edit->setKeySequence(QKeySequence("X"));
    CHECK(!save->isEnabled());
    const auto flags = Qt::ControlModifier | Qt::ShiftModifier;
    QKeyEvent press(QEvent::KeyPress, Qt::Key_D, flags, "D");
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_D, flags, "D");
    QApplication::sendEvent(edit, &press);
    QApplication::sendEvent(edit, &release);
    CHECK(edit->keySequence() == QKeySequence("Ctrl+Shift+D") && save->isEnabled());
    save->click();
    CHECK(saved.isEmpty() && dialog.result() != QDialog::Accepted);
    CHECK(dialog.findChild<QLabel *>("shortcutError")->text() == "conflict");
    reset->click();
    CHECK(edit->keySequence() == QKeySequence("Ctrl+Alt+F9"));
    save->click();
    CHECK(saved == "Ctrl+Alt+F9" && dialog.result() == QDialog::Accepted);
    const auto altCaps =
        QKeySequence(QKeyCombination(Qt::AltModifier, Qt::Key_CapsLock)).toString(QKeySequence::PortableText);
    CHECK(!parseShortcut(QKeySequence(Qt::Key_CapsLock).toString(QKeySequence::PortableText)));
    ShortcutDialog capsEditor(nullptr, "Ctrl+Alt+F9", [&](const QString &sequence) {
        saved = sequence;
        return QString();
    });
    auto *capsEdit = capsEditor.findChild<QKeySequenceEdit *>();
    auto *capsSave = capsEditor.findChild<QPushButton *>("saveShortcut");
    QKeyEvent capsPress(QEvent::KeyPress, Qt::Key_CapsLock, Qt::AltModifier);
    QKeyEvent capsRelease(QEvent::KeyRelease, Qt::Key_CapsLock, Qt::AltModifier);
    QApplication::sendEvent(capsEdit, &capsPress);
    QApplication::sendEvent(capsEdit, &capsRelease);
    CHECK(capsEdit->keySequence().toString(QKeySequence::PortableText) == altCaps && capsSave->isEnabled());
    capsSave->click();
    CHECK(saved == altCaps && capsEditor.result() == QDialog::Accepted);
    const auto caps = parseShortcut(saved);
    CHECK(caps && caps->vk == VK_CAPITAL && caps->mods == MOD_ALT);
    CHECK(caps->matches(MAKELPARAM(MOD_ALT, VK_CAPITAL)));
    saved = "Ctrl+Alt+F9";
    ShortcutDialog cancelled(nullptr, saved, [&](const QString &sequence) {
        saved = sequence;
        return QString();
    });
    cancelled.findChild<QKeySequenceEdit *>()->setKeySequence(QKeySequence("F13"));
    cancelled.reject();
    CHECK(saved == "Ctrl+Alt+F9");
    ShortcutDialog removal(nullptr, saved, [&](const QString &sequence) {
        saved = sequence;
        return QString();
    });
    removal.findChild<QPushButton *>("removeShortcut")->click();
    CHECK(saved.isEmpty() && removal.result() == QDialog::Accepted);

    // Keep global registrations out of regular local headless runs.
    if (!qEnvironmentVariableIsSet("PTD_CI_HOTKEY_TEST"))
        return 0;
    HWND a = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    HWND b = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    CHECK(a && b);
    Registration first, second;
    CHECK(first.apply(a, altCaps, {}).isEmpty());
    CHECK(first.name() == altCaps);
    first.clear(a);
    const QString one = "Ctrl+Shift+F22", two = "Ctrl+Shift+F23";
    CHECK(first.apply(a, one, {}).isEmpty());
    CHECK(second.apply(b, two, {}).isEmpty());
    CHECK(!first.apply(a, two, {}).isEmpty() && first.name() == one);
    second.clear(b);
    CHECK(!first.apply(a, two, [](const QString &) { return false; }).isEmpty());
    CHECK(first.name() == one && second.apply(b, two, {}).isEmpty());
    second.clear(b);
    CHECK(first.apply(a, two, {}).isEmpty() && first.name() == two);
    CHECK(second.apply(b, one, {}).isEmpty());
    CHECK(first.apply(a, {}, {}).isEmpty() && first.name().isEmpty());
    CHECK(second.apply(b, two, {}).isEmpty());
    second.clear(b);
    DestroyWindow(a);
    DestroyWindow(b);
}
