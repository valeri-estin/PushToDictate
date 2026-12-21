#include "shortcut.h"
#include <QDialogButtonBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace ptd::windows {
namespace {
QString invalidShortcut() {
    return QObject::tr("Verwende Strg oder Alt mit einem Buchstaben, einer Ziffer, der Feststelltaste, der "
                       "Leertaste oder einer "
                       "Navigationstaste. F1 bis F24 sind auch einzeln möglich, außer F12.");
}
UINT virtualKey(Qt::Key key) {
    if ((key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9))
        return static_cast<UINT>(key);
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24 && key != Qt::Key_F12)
        return VK_F1 + (key - Qt::Key_F1);
    switch (key) {
    case Qt::Key_CapsLock:
        return VK_CAPITAL;
    case Qt::Key_Space:
        return VK_SPACE;
    case Qt::Key_Home:
        return VK_HOME;
    case Qt::Key_End:
        return VK_END;
    case Qt::Key_PageUp:
        return VK_PRIOR;
    case Qt::Key_PageDown:
        return VK_NEXT;
    case Qt::Key_Left:
        return VK_LEFT;
    case Qt::Key_Up:
        return VK_UP;
    case Qt::Key_Right:
        return VK_RIGHT;
    case Qt::Key_Down:
        return VK_DOWN;
    case Qt::Key_Insert:
        return VK_INSERT;
    case Qt::Key_Delete:
        return VK_DELETE;
    case Qt::Key_Backspace:
        return VK_BACK;
    case Qt::Key_Return:
        return VK_RETURN;
    default:
        return 0;
    }
}
} // namespace

std::optional<Chord> parseShortcut(const QString &name) {
    const auto sequence = QKeySequence::fromString(name, QKeySequence::PortableText);
    if (sequence.count() != 1 || sequence.toString(QKeySequence::PortableText) != name)
        return {};
    const auto key = sequence[0].key();
    const auto flags = sequence[0].keyboardModifiers();
    if (flags & ~(Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier))
        return {};
    Chord chord{0, virtualKey(key)};
    if (!chord.vk)
        return {};
    if (flags & Qt::ControlModifier)
        chord.mods |= MOD_CONTROL;
    if (flags & Qt::AltModifier)
        chord.mods |= MOD_ALT;
    if (flags & Qt::ShiftModifier)
        chord.mods |= MOD_SHIFT;
    // Do not swallow ordinary typing, Windows shortcuts or secure attention.
    if (!(chord.mods & (MOD_CONTROL | MOD_ALT)) && !(key >= Qt::Key_F1 && key <= Qt::Key_F24))
        return {};
    if ((chord.mods == MOD_ALT && chord.vk == VK_F4) ||
        (chord.vk == VK_DELETE && (chord.mods & MOD_ALT) && (chord.mods & MOD_CONTROL)))
        return {};
    return chord;
}

QString Registration::apply(HWND receiver, const QString &name, const ITrigger::SaveShortcut &save) {
    if (name.isEmpty()) {
        if (save && !save({}))
            return QObject::tr("Die Tastenkombination konnte nicht gespeichert werden.");
        clear(receiver);
        return {};
    }
    const auto candidate = parseShortcut(name);
    if (!candidate)
        return invalidShortcut();
    if (name == name_)
        return {};
    // Hold the previous registration until both OS registration and storage succeed.
    const int next = id_ == 0xbfff ? 1 : id_ + 1;
    if (!RegisterHotKey(receiver, next, candidate->mods | MOD_NOREPEAT, candidate->vk))
        return QObject::tr("%1 ist bereits belegt oder nicht verfügbar. Wähle eine andere Tastenkombination.")
            .arg(name);
    if (save && !save(name)) {
        UnregisterHotKey(receiver, next);
        return QObject::tr("Die Tastenkombination konnte nicht gespeichert werden.");
    }
    clear(receiver);
    name_ = name;
    chord_ = *candidate;
    id_ = next;
    return {};
}

void Registration::clear(HWND receiver) {
    if (!name_.isEmpty())
        UnregisterHotKey(receiver, id_);
    name_.clear();
    chord_ = {};
}

ShortcutDialog::ShortcutDialog(QWidget *parent, const QString &stored, Apply apply) : QDialog(parent) {
    setWindowTitle(tr("Globale Diktiertaste"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(12);
    auto *prompt = new QLabel(tr("Klicke in das Feld und drücke die gewünschte Tastenkombination."));
    prompt->setWordWrap(true);
    layout->addWidget(prompt);
    const auto fallback = QKeySequence(QStringLiteral("Ctrl+Alt+F9"));
    auto *edit = new QKeySequenceEdit(parseShortcut(stored) ? QKeySequence(stored) : fallback);
    edit->setMaximumSequenceLength(1);
    edit->setClearButtonEnabled(true);
    edit->setAccessibleName(windowTitle());
    edit->setMinimumHeight(36);
    layout->addWidget(edit);
    auto *hint = new QLabel(invalidShortcut());
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto *error = new QLabel;
    error->setObjectName("shortcutError");
    error->setWordWrap(true);
    error->setTextFormat(Qt::PlainText);
    error->hide();
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox;
    auto *reset = buttons->addButton(tr("Standard"), QDialogButtonBox::ResetRole);
    reset->setObjectName("resetShortcut");
    auto *remove = buttons->addButton(tr("Entfernen"), QDialogButtonBox::DestructiveRole);
    remove->setObjectName("removeShortcut");
    remove->setEnabled(!stored.isEmpty());
    auto *cancel = buttons->addButton(tr("Abbrechen"), QDialogButtonBox::RejectRole);
    auto *save = buttons->addButton(tr("Speichern"), QDialogButtonBox::AcceptRole);
    save->setObjectName("saveShortcut");
    save->setDefault(true);
    layout->addWidget(buttons);
    const auto submit = [this, apply, error](const QString &sequence) {
        const auto message = apply(sequence);
        if (message.isEmpty())
            accept();
        else {
            error->setText(message);
            error->show();
        }
    };
    connect(reset, &QPushButton::clicked, this, [edit, fallback] { edit->setKeySequence(fallback); });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(remove, &QPushButton::clicked, this, [submit] { submit({}); });
    connect(save, &QPushButton::clicked, this,
            [edit, submit] { submit(edit->keySequence().toString(QKeySequence::PortableText)); });
    connect(edit, &QKeySequenceEdit::keySequenceChanged, this, [save, error](const QKeySequence &sequence) {
        const bool valid = parseShortcut(sequence.toString(QKeySequence::PortableText)).has_value();
        save->setEnabled(valid);
        error->setText(valid || sequence.isEmpty()
                           ? QString()
                           : tr("Diese Kombination wird nicht unterstützt. Wähle eine andere Diktiertaste."));
        error->setVisible(!error->text().isEmpty());
    });
    setMinimumWidth(460);
    edit->setFocus();
}
} // namespace ptd::windows
