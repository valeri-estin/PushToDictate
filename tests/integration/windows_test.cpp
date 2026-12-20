#include "platform/common/factory.h"
#include "ui/window.h"
#include <QApplication>
#include <QPushButton>
#include <QTextEdit>
#include <QUuid>

#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition)) {                                                                                  \
            qCritical("Failed at line %d: %s", __LINE__, #condition);                                        \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("PTD-Windows-Test-" + QUuid::createUuid().toString(QUuid::Id128));
    auto desktop = ptd::PlatformFactory::create();
    const auto report = desktop->inspect().result();
    CHECK(!report.paste.supported && !report.direct.supported && !report.notes.isEmpty());
    CHECK(!desktop->trigger().bound());
    desktop->trigger().bind();
    CHECK(!desktop->trigger().bound()); // Offscreen sessions cannot register a global shortcut.
    CHECK(!desktop->focus().unchanged({ptd::FocusKind::Editable, 1}));
    desktop->pasteOutput().authorize();
    CHECK(!desktop->pasteOutput().authorized() && !desktop->pasteOutput().requestPaste());
    CHECK(!desktop->directOutput().authorize());
    CHECK(desktop->directOutput().commit({}, "test") == ptd::CommitResult::Rejected);
    CHECK(!desktop->clipboard().copyForOutput("test"));
    ptd::Window window(*desktop, true);
    auto *preview = window.findChild<QTextEdit *>("pendingText");
    auto *prepare = window.findChild<QPushButton *>("prepareOutputTest");
    CHECK(preview && prepare && !prepare->isEnabled());
    CHECK(QMetaObject::invokeMethod(&window, "queuePreview", Q_ARG(QString, QString("Grüße"))));
    CHECK(preview->toPlainText() == "Grüße");
    emit desktop->session().locked();
    CHECK(preview->toPlainText().isEmpty());
}
