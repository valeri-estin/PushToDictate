#include "fakes/desktop.h"
#include "ui/window.h"
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTemporaryDir>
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
    QTemporaryDir root;
    CHECK(root.isValid());
    qputenv("XDG_CONFIG_HOME", root.path().toUtf8());
    qputenv("XDG_DATA_HOME", root.path().toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    app.setApplicationName("PushToDictatePlatformTest");

#ifdef Q_OS_WIN
    // Windows ignores XDG_CONFIG_HOME. Never reuse settings across test runs.
    app.setApplicationName(app.applicationName() + QUuid::createUuid().toString(QUuid::Id128));
#endif
    ptd::Settings settings;
    auto output = settings.group("output");
    output["adapter"] = "unavailable-adapter";
    output["mode"] = "automatic";
    CHECK(settings.replace("output", output));
    {
        ptd::test::Desktop missing;
        ptd::Window fallback(missing, true);
        auto *test = fallback.findChild<QPushButton *>("prepareOutputTest");
        CHECK(test && !test->isEnabled());
        CHECK(QMetaObject::invokeMethod(&fallback, "queuePreview", Q_ARG(QString, QString("fixture"))));
        emit missing.trigger().confirmReleased();
        CHECK(!missing.copies && !missing.paste.requests && !missing.direct.requests);
        CHECK(ptd::Settings().group("output") == output);
    }
    output["adapter"] = "portal";
    output["mode"] = "preview";
    CHECK(settings.replace("output", output));
    ptd::test::Desktop desktop;
    ptd::Window window(desktop, true);
    auto *login = window.findChild<QCheckBox *>("autostart");
    auto *hidden = window.findChild<QCheckBox *>("startHidden");
    CHECK(login && hidden && !login->isChecked() && !desktop.login);
    login->click();
    CHECK(desktop.login && ptd::Settings().group("app").value("autostart").toBool());
    hidden->setChecked(true);
    CHECK(!window.startHiddenAtLogin());
    login->click();
    CHECK(!desktop.login && !ptd::Settings().group("app").value("autostart").toBool());
    hidden->setChecked(false);
    auto *overlayTest = window.findChild<QPushButton *>("overlayTest");
    auto *overlayToggle = window.findChild<QCheckBox *>("overlayToggle");
    CHECK(overlayTest && overlayToggle && overlayToggle->isChecked());
    overlayTest->click();
    CHECK(desktop.previewVisible);
    overlayToggle->click();
    CHECK(!desktop.previewVisible && !ptd::Settings().group("feedback").value("overlay").toBool());
    overlayToggle->click();
    CHECK(ptd::Settings().group("feedback").value("overlay").toBool());
    auto *bind = window.findChild<QPushButton *>("bindShortcut");
    CHECK(bind && bind->isEnabled());
    QString prior;
    QString next = "Ctrl+Shift+D";
    bool persisted = false;
    desktop.keys.onBind = [&](const QString &stored, const ptd::ITrigger::SaveShortcut &save) {
        prior = stored;
        persisted = save(next);
    };
    bind->click();
    CHECK(persisted && prior.isEmpty());
    CHECK(ptd::Settings().group("trigger").value("shortcut").toString() == next);
    CHECK(ptd::Settings().group("trigger").value("kind") == "keyboard");
    next.clear();
    bind->click();
    CHECK(persisted && prior == "Ctrl+Shift+D");
    CHECK(ptd::Settings().group("trigger").value("kind") == "unbound");
    desktop.keys.onBind = {};
    auto *prepare = window.findChild<QPushButton *>("prepareOutputTest");
    auto *enable = window.findChild<QPushButton *>("enableAutomatic");
    auto *direct = window.findChild<QPushButton *>("grantDirect");
    auto *preview = window.findChild<QTextEdit *>("pendingText");
    CHECK(prepare && enable && direct && preview);
    auto *check = window.findChild<QPushButton *>("checkComponents");
    auto *report = window.findChild<QLabel *>("componentReport");
    CHECK(check && report && report->text().isEmpty());
    check->click();
    CHECK(!check->isEnabled());
    app.processEvents();
    CHECK(check->isEnabled() && report->text().contains("fixture report"));
    auto &key = desktop.trigger();
    CHECK(prepare->isEnabled() && !enable->isEnabled());
    prepare->click();
    emit key.pressed();
    ++desktop.guard.generation;
    emit key.pressed(); // Auto-repeat must not replace the target captured on the first press.
    emit key.released();
    CHECK(!enable->isEnabled() && !desktop.paste.requests && !desktop.copies);
    prepare->click();
    emit key.pressed();
    desktop.changeDuringCopy = true;
    emit key.released();
    CHECK(!enable->isEnabled() && !desktop.paste.requests && desktop.copies == 1);
    desktop.changeDuringCopy = false;
    desktop.guard.kind = ptd::FocusKind::Protected;
    prepare->click();
    emit key.pressed();
    emit key.released();
    CHECK(!desktop.paste.requests && desktop.copies == 1 && !enable->isEnabled());
    desktop.guard.kind = ptd::FocusKind::Editable;
    prepare->click();
    emit key.pressed();
    emit key.lost();
    emit key.released();
    CHECK(!desktop.paste.requests && !enable->isEnabled());
    prepare->click();
    emit key.pressed();
    emit key.released();
    emit key.released();
    CHECK(desktop.paste.requests == 1 && enable->isEnabled());
    CHECK(ptd::Settings().group("output").value("mode") == "preview");
    enable->click();
    CHECK(ptd::Settings().group("output").value("mode") == "automatic");
    desktop.keys.connected = false;
    emit key.connectionChanged();
    direct->click();
    CHECK(!prepare->isEnabled());
    desktop.keys.connected = true;
    emit key.connectionChanged();
    CHECK(!enable->isEnabled() && prepare->isEnabled());
    CHECK(ptd::Settings().group("output").value("mode") == "preview");
    CHECK(ptd::Settings().group("output").value("adapter") == desktop.direct.id());
    auto *status = window.findChild<QLabel *>("statusMessage");
    CHECK(status);
    for (const auto kind : {ptd::FocusKind::Unknown, ptd::FocusKind::Protected}) {
        desktop.direct.targetKind = kind;
        prepare->click();
        emit key.pressed();
        emit key.released();
        CHECK(!enable->isEnabled() && desktop.direct.requests == 0);
        CHECK(status->text() == (kind == ptd::FocusKind::Protected ? "protected" : "field unavailable"));
    }
    desktop.direct.targetKind = ptd::FocusKind::Editable;
    prepare->click();
    emit key.pressed();
    desktop.direct.result = ptd::CommitResult::Rejected;
    emit key.released();
    CHECK(desktop.direct.requests == 1 && desktop.paste.requests == 1 && !enable->isEnabled());
    prepare->click();
    emit key.pressed();
    desktop.direct.close();
    emit key.released();
    CHECK(!enable->isEnabled() && desktop.direct.requests == 1);
    direct->click();
    CHECK(QMetaObject::invokeMethod(&window, "queuePreview", Q_ARG(QString, QString("fixture"))));
    desktop.direct.result = ptd::CommitResult::Protected;
    emit key.confirmReleased();
    CHECK(preview->toPlainText().isEmpty() && desktop.direct.requests == 2);
    CHECK(QMetaObject::invokeMethod(&window, "queuePreview", Q_ARG(QString, QString("fixture"))));
    prepare->click();
    emit key.pressed();
    overlayTest->click();
    CHECK(desktop.previewVisible);
    emit desktop.session().locked();
    CHECK(!desktop.previewVisible);
    emit key.released();
    CHECK(preview->toPlainText().isEmpty() && !prepare->isEnabled() && !enable->isEnabled());
    CHECK(desktop.direct.requests == 2 && desktop.paste.requests == 1 && !desktop.direct.authorized());
    // A confirmed direct adapter stays automatic even when its grant is clicked again.
    direct->click();
    desktop.direct.result = ptd::CommitResult::Requested;
    prepare->click();
    emit key.pressed();
    emit key.released();
    CHECK(enable->isEnabled());
    enable->click();
    CHECK(ptd::Settings().group("output").value("mode") == "automatic");
    direct->click();
    CHECK(ptd::Settings().group("output").value("mode") == "automatic");
    CHECK(ptd::Settings().group("output").value("adapter") == desktop.direct.id());
    auto *manage = window.findChild<QPushButton *>("manageTypingApps");
    auto *revoke = window.findChild<QPushButton *>("revokeOutput");
    CHECK(manage && revoke && desktop.exclusions.isEmpty());
    desktop.candidates = QStringList{"C:/WordCraft.exe"};
    auto choose = [&](bool checked, bool save) {
        bool initial = false;
        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(app.activeModalWidget());
            auto *list = dialog->findChild<QListWidget *>("typingApps");
            initial = list->item(0)->checkState() == Qt::Checked;
            list->item(0)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
            save ? dialog->accept() : dialog->reject();
        });
        manage->click();
        return initial;
    };
    CHECK(!choose(true, false) && desktop.exclusions.isEmpty());
    CHECK(!choose(true, true) && desktop.exclusions == desktop.candidates);
    CHECK(ptd::Settings().group("output").value("typingExclusions").toArray() ==
          QJsonArray::fromStringList(desktop.exclusions));
    CHECK(choose(false, true) && desktop.exclusions.isEmpty());
    CHECK(!choose(true, true));
    desktop.candidates.clear();
    CHECK(choose(false, true) && desktop.exclusions.isEmpty());
    desktop.candidates = QStringList{"C:/WordCraft.exe"};
    CHECK(!choose(true, true));
    revoke->click();
    CHECK(desktop.exclusions == desktop.candidates);
    CHECK(ptd::Settings().group("output").contains("typingExclusions"));
    ptd::test::Desktop offline;
    offline.keys.close();
    offline.paste.close();
    ptd::Window unavailable(offline, true);
    auto *blocked = unavailable.findChild<QPushButton *>("prepareOutputTest");
    CHECK(blocked && !blocked->isEnabled());
    CHECK(QMetaObject::invokeMethod(&unavailable, "queuePreview", Q_ARG(QString, QString("fixture"))));
    auto *pending = unavailable.findChild<QTextEdit *>("pendingText");
    CHECK(pending && pending->toPlainText() == "fixture");
    CHECK(!offline.copies && !offline.direct.requests && !offline.paste.requests);
    return 0;
}
