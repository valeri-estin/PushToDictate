#include "window.h"
#include "text/rules.h"
#include <QApplication>
#include <QAudioDevice>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QFutureWatcher>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaDevices>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
namespace ptd {
class Wave : public QWidget {
  public:
    explicit Wave(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(98);
        setAccessibleName(tr("Aufnahmepegel"));
    }
    void level(float value) {
        level_ = value;
        update();
    }
    void recording(bool active) {
        active_ = active;
        level_ = 0;
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const int count = std::max(16, width() / 8);
        const qreal gap = width() / qreal(count);
        for (int i = 0; i < count; ++i) {
            const auto phase = i * 0.24;
            const auto envelope = std::sin(M_PI * (i + 0.5) / count);
            const auto shape = std::abs(std::sin(phase) * std::cos(i * 0.13));
            const auto height = active_ ? 4 + level_ * 90 * shape * envelope : 5 + shape * 34 * envelope;
            QColor color = active_ ? QColor("#ffb5ce") : QColor("#b8a0ff");
            color.setAlphaF(0.35 + 0.65 * envelope);
            painter.setBrush(color);
            painter.drawRoundedRect(
                QRectF(i * gap + gap / 4, this->height() / 2.0 - height / 2, gap / 2, height), 3, 3);
        }
    }

  private:
    float level_ = 0;
    bool active_ = false;
};
namespace {
QLabel *label(const QString &text, const char *name = nullptr) {
    auto *item = new QLabel(text);
    if (name)
        item->setObjectName(name);
    item->setWordWrap(true);
    item->setTextFormat(Qt::PlainText);
    return item;
}
QPushButton *button(const QString &text, const char *name = nullptr) {
    auto *item = new QPushButton(text);
    if (name)
        item->setObjectName(name);
    return item;
}
QVBoxLayout *card(QVBoxLayout *page, const QString &title = {}) {
    auto *frame = new QFrame;
    frame->setObjectName("card");
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);
    if (!title.isEmpty())
        layout->addWidget(label(title, "heading"));
    page->addWidget(frame);
    return layout;
}
QHBoxLayout *row(QVBoxLayout *parent, const QString &text, const QString &description = {}) {
    auto *layout = new QHBoxLayout;
    auto *labels = new QVBoxLayout;
    labels->addWidget(label(text));
    if (!description.isEmpty())
        labels->addWidget(label(description, "muted"));
    layout->addLayout(labels, 1);
    parent->addLayout(layout);
    return layout;
}
QString localeName(const QString &code) {
    QLocale locale(code);
    auto result = locale.nativeLanguageName();
    return result.isEmpty() ? code : result + " · " + code.toUpper();
}
QString displayLanguage(const QJsonObject &config) {
    if (config.value("languageMode").toString() == "auto")
        return QObject::tr("Alle · Auto");
    QStringList codes;
    for (const auto &item : config.value("languages").toArray())
        codes << item.toString().toUpper();
    auto result = codes.mid(0, 3).join(" · ");
    if (codes.size() > 3)
        result += QString(" +%1").arg(codes.size() - 3);
    return result;
}
} // namespace
Window::Window(IPlatformServices &platform, bool headless, QWidget *parent)
    : QMainWindow(parent), capture_(this), platform_(platform), support_(platform.support()),
      trigger_(platform.trigger()), focus_(platform.focus()), output_(platform.pasteOutput()),
      direct_(platform.directOutput()), overlay_(platform.overlay()), tray_(this), headless_(headless) {
    setWindowTitle("PushToDictate");
    resize(1100, 820);
    setMinimumSize(720, 550);
    auto icon = support_.preferThemeIcon ? QIcon::fromTheme("audio-input-microphone") : QIcon();
    if (icon.isNull()) {
        // A theme microphone may be black on a dark Windows taskbar.
        for (int size : {16, 20, 24, 28, 32, 40, 48, 64}) {
            QPixmap image(size, size);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.scale(size / 64.0, size / 64.0);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#6546da"));
            painter.drawRoundedRect(2, 2, 60, 60, 16, 16);
            painter.setBrush(Qt::white);
            painter.drawRoundedRect(24, 11, 16, 26, 8, 8);
            painter.setPen(QPen(Qt::white, 4, Qt::SolidLine, Qt::RoundCap));
            painter.drawArc(17, 14, 30, 30, 180 * 16, 180 * 16);
            painter.drawLine(32, 44, 32, 52);
            painter.drawLine(25, 52, 39, 52);
            painter.end();
            icon.addPixmap(image);
        }
    }
    setWindowIcon(icon);
    engine_ = new Engine;
    engine_->moveToThread(&worker_);
    connect(&worker_, &QThread::finished, engine_, &QObject::deleteLater);
    worker_.start();
    setupUi();
    if (!headless_)
        setupTray();
    connect(&capture_, &Capture::peak, this, [this](float value) {
        recentPeak_ = value;
        wave_->level(value);
        meterBar_->setValue(qRound(value * 100));
    });
    connect(&capture_, &Capture::limitReached, this, [this] {
        if (meter_) {
            meter_ = false;
            capture_.discard();
            refresh();
        } else
            release(true);
    });
    connect(&capture_, &Capture::failed, this, [this] {
        if (meter_) {
            meter_ = false;
            capture_.discard();
        } else
            cancel();
        notify(tr("Audioeingang unterbrochen oder Pufferlimit erreicht."));
    });
    connect(&trigger_, &ITrigger::pressed, this, [this] {
        if (outputTestActive_) {
            if (outputTestPressed_)
                return;
            outputTestPressed_ = true;
            if (testUsesDirect_)
                outputTestDirectTarget_ = direct_.acquire();
            else
                outputTestTarget_ = focus_.snapshot();
            notify(tr("Einfügetest: Taste loslassen."));
            return;
        }
        if (shortcutTestActive_) {
            shortcutTestPressed_ = true;
            shortcutTestState_->setText(tr("Taste gedrückt. Jetzt loslassen."));
            return;
        }
        begin(false);
    });
    connect(&trigger_, &ITrigger::released, this, [this] {
        if (outputTestPressed_ || outputTestActive_) {
            const bool execute = outputTestActive_ && outputTestPressed_;
            outputTestPressed_ = outputTestActive_ = false;
            outputTestDeadline_.stop();
            if (execute) {
                const auto text = tr("Diktattest – Grüße aus Köln");
                const auto delivery = testUsesDirect_ ? attemptDirect(text, outputTestDirectTarget_)
                                                      : attemptPaste(text, outputTestTarget_);
                outputTestRequested_ = delivery.result == CommitResult::Requested;
                notify(outputTestRequested_ ? tr("Einfügetest angefordert. Prüfe den Editor und bestätige "
                                                 "anschließend in Textausgabe.")
                                            : delivery.message);
            }
            direct_.cancel(outputTestDirectTarget_);
            outputTestDirectTarget_ = {};
            refresh();
            return;
        }
        if (shortcutTestActive_ || shortcutTestPressed_) {
            const bool complete = shortcutTestPressed_ && shortcutTestActive_;
            shortcutTestPressed_ = false;
            shortcutTestActive_ = false;
            shortcutTestDeadline_.stop();
            if (complete)
                shortcutTestState_->setText(tr("Geprüft: Drücken und Loslassen empfangen."));
            refresh();
            return;
        }
        if (!internal_)
            release();
    });
    connect(&trigger_, &ITrigger::confirmReleased, this, &Window::confirmOutput);
    connect(&output_, &ITextOutput::status, this, [this](const QString &message) {
        if (!usesDirect() && !output_.authorized())
            outputTestRequested_ = false;
        notify(message);
        refreshOutput();
    });
    outputTestDeadline_.setSingleShot(true);
    connect(&outputTestDeadline_, &QTimer::timeout, this, [this] {
        outputTestActive_ = false;
        direct_.cancel(outputTestDirectTarget_);
        notify(tr("Einfügetest abgelaufen. Bitte erneut vorbereiten."));
        refreshOutput();
    });
    connect(&trigger_, &ITrigger::connectionChanged, this, &Window::refreshTrigger);
    connect(&trigger_, &ITrigger::assignmentsChanged, this,
            [this](const QString &dictation, const QString &) {
                if (!saveShortcut(dictation))
                    notify(settings_.error());
                refreshTrigger();
            });
    shortcutTestDeadline_.setSingleShot(true);
    connect(&shortcutTestDeadline_, &QTimer::timeout, this, [this] {
        shortcutTestActive_ = false;
        shortcutTestState_->setText(
            tr("Zeitüberschreitung: kein vollständiges Druck-/Freigabepaar empfangen."));
        if (shortcutTestPressed_) {
            // A missing physical release must not leave the diagnostic or next recording armed.
            shortcutTestPressed_ = false;
            trigger_.close();
            notify(tr("Freigabe der Taste fehlt. Bitte Taste loslassen und erneut verbinden."));
        }
        refreshTrigger();
    });
    connect(&trigger_, &ITrigger::status, this, [this](const QString &text) {
        notify(text);
        refresh();
    });
    connect(&trigger_, &ITrigger::lost, this, [this] {
        cancel();
        shortcutTestActive_ = shortcutTestPressed_ = false;
        shortcutTestDeadline_.stop();
        outputTestActive_ = outputTestPressed_ = outputTestRequested_ = false;
        outputTestDeadline_.stop();
        controller_.deviceLost();
        controller_.configure(ready_);
        refresh();
    });
    connect(&platform_.session(), &ISessionMonitor::locked, this, [this] {
        output_.close();
        direct_.close();
        focus_.invalidate();
        cancel();
        shortcutTestActive_ = shortcutTestPressed_ = false;
        shortcutTestDeadline_.stop();
        outputTestActive_ = outputTestPressed_ = outputTestRequested_ = false;
        outputTestDeadline_.stop();
        controller_.deviceLost();
        controller_.configure(ready_);
        refresh();
        pending_.clear();
        updatePending();
        notify(tr("Sitzung gesperrt. Globale Taste erneut freigeben."));
    });
    connect(&ticker_, &QTimer::timeout, this, [this] {
        const auto seconds = elapsed_.elapsed() / 1000;
        clock_->setText(
            QString("%1:%2").arg(seconds / 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0')));
        if (settings_.group("feedback").value("overlay").toBool())
            overlay_.record(recentPeak_, clock_->text());
    });
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] { release(true); });
    expiry_.setSingleShot(true);
    connect(&expiry_, &QTimer::timeout, this, [this] {
        pending_.clear();
        updatePending();
        notify(tr("Vorschau abgelaufen."));
    });
    meterDeadline_.setSingleShot(true);
    connect(&meterDeadline_, &QTimer::timeout, this, [this] {
        meter_ = false;
        capture_.discard();
        meterBar_->setValue(0);
        refresh();
    });
    const auto data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(data);
    QFile::setPermissions(data, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    // Open persistent history only when existing or explicitly enabled.
    if (QFile::exists(data + "/history.sqlite") || settings_.group("history").value("enabled").toBool())
        refreshHistory();
    refreshModels();
    refresh();
    if (!settings_.error().isEmpty())
        notify(settings_.error());
    auto id = settings_.group("speech").value("activeModelId").toString();
    if (!id.isEmpty())
        activateModel(id);
    if (!headless_ && settings_.group("trigger").value("kind").toString() == "keyboard")
        trigger_.restore(settings_.group("trigger").value("shortcut").toString());
    if (!headless_) {
        const auto mode = settings_.group("output").value("mode").toString();
        if (mode == "automatic") {
            if (usesDirect()) {
                restoreDirectAtStartup(15);
            } else if (usesPaste() && focus_.start())
                output_.authorize();
        } else if (mode == "clipboard")
            focus_.start();
    }
}
bool Window::startHiddenAtLogin() const {
    const auto model = settings_.group("speech").value("activeModelId").toString();
    // Portal bindings can complete asynchronously. Synchronous adapters already know about conflicts.
    if (support_.synchronousShortcut &&
        (!trigger_.bound() || !platform_.autostart().enabled() || (!busy_ && !ready_)))
        return false;
    return settings_.group("app").value("startHidden").toBool() && tray_.isVisible() &&
           QSystemTrayIcon::isSystemTrayAvailable() && !model.isEmpty() &&
           QFileInfo(Settings::modelDirectory() + "/" + model).isFile() &&
           settings_.group("trigger").value("kind").toString() == "keyboard";
}
void Window::restoreDirectAtStartup(int retries) {
    if (headless_ || !usesDirect() || controller_.state() == State::Paused ||
        settings_.group("output").value("mode").toString() != "automatic" || direct_.authorized())
        return;
    if (direct_.authorize()) {
        refresh();
        return;
    }
    if (retries > 0) {
        QTimer::singleShot(1000, this, [this, retries] { restoreDirectAtStartup(retries - 1); });
        return;
    }
    notify(platform_.labels().directUnavailable);
    refresh();
}
Window::~Window() {
    cancel();
    overlay_.shutdown();
    trigger_.close();
    worker_.quit();
    worker_.wait();
    if (history_.isOpen())
        history_.close();
}
void Window::setupUi() {
    // The light mockup is an application theme, independent of the desktop's color scheme.
    QApplication::setStyle("Fusion");
    QPalette theme;
    theme.setColor(QPalette::Window, QColor("#fafafd"));
    theme.setColor(QPalette::WindowText, QColor("#242337"));
    theme.setColor(QPalette::Base, QColor("#ffffff"));
    theme.setColor(QPalette::AlternateBase, QColor("#f9f9fc"));
    theme.setColor(QPalette::Text, QColor("#242337"));
    theme.setColor(QPalette::Button, QColor("#ffffff"));
    theme.setColor(QPalette::ButtonText, QColor("#242337"));
    theme.setColor(QPalette::PlaceholderText, QColor("#717184"));
    theme.setColor(QPalette::ToolTipBase, QColor("#ffffff"));
    theme.setColor(QPalette::ToolTipText, QColor("#242337"));
    theme.setColor(QPalette::Highlight, QColor("#6546da"));
    theme.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    theme.setColor(QPalette::Accent, QColor("#6546da"));
    theme.setColor(QPalette::Link, QColor("#5838c6"));
    theme.setColor(QPalette::LinkVisited, QColor("#7146a1"));
    theme.setColor(QPalette::Light, QColor("#ffffff"));
    theme.setColor(QPalette::Midlight, QColor("#f1eefc"));
    theme.setColor(QPalette::Mid, QColor("#d0cdda"));
    theme.setColor(QPalette::Dark, QColor("#9b98a8"));
    theme.setColor(QPalette::Shadow, QColor("#626071"));
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        theme.setColor(QPalette::Disabled, role, QColor("#717184"));
    QApplication::setPalette(theme);
    qApp->setStyleSheet(R"(
        QWidget {font-size:14px;color:#242337;} QDialog, QMessageBox, QMenu {background:#fafafd;color:#242337;} QToolTip {background:white;color:#242337;border:1px solid #e6e5ed;} QAbstractItemView {background:white;color:#242337;selection-background-color:#6546da;selection-color:white;} QHeaderView::section {background:#f1eefc;color:#242337;border:1px solid #e6e5ed;padding:6px;} QWidget#page {background:#fafafd;} QMainWindow, QStackedWidget {background:#fafafd;}
        QFrame#sidebar {background:white;border-right:1px solid #e6e5ed;} QLabel#brand {font-size:22px;font-weight:700;color:#6546da;} QLabel#title {font-size:28px;font-weight:700;} QLabel#heading {font-size:17px;font-weight:650;} QLabel#muted {color:#717184;font-size:13px;} QLabel#status {background:#e2f6ec;color:#147956;border-radius:12px;padding:6px 12px;} QLabel#notice {background:#efebfd;color:#58459a;padding:10px;border-radius:8px;}
        QFrame#card {background:white;border:1px solid #e6e5ed;border-radius:15px;} QFrame#hero {background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #211b44,stop:0.65 #39265e,stop:1 #643bc2);border-radius:18px;} QLabel#clock {color:white;font-size:30px;font-weight:600;} QLabel#heroHint {color:#d8d1f6;}
        QPushButton,QComboBox,QSpinBox,QLineEdit {background:white;border:1px solid #e6e5ed;border-radius:9px;padding:9px 13px;} QPushButton:hover {background:#f1eefc;color:#6546da;} QPushButton:checked {background:#eeeafd;color:#5939cc;font-weight:600;} QPushButton:focus,QComboBox:focus,QTextEdit:focus,QLineEdit:focus {border:2px solid #9777ff;} QPushButton:disabled {color:#9996a4;background:#f4f3f8;} QPushButton#primary,QPushButton#bindShortcut,QPushButton#saveShortcut {background:#6546da;color:white;font-weight:600;} QPushButton#hold {background:white;color:#392577;border-radius:22px;padding:12px 30px;font-weight:700;} QPushButton#hold:disabled {background:#eeeaf5;color:#8e83a8;}
        QPushButton#nav {text-align:left;border:0;padding:11px 14px;} QTextEdit,QListWidget {background:#f9f9fc;border:1px solid #e6e5ed;border-radius:9px;padding:8px;} QProgressBar {background:#f1eefc;color:#242337;border:1px solid #e6e5ed;border-radius:6px;text-align:center;} QProgressBar::chunk {background:#6546da;} QScrollArea {border:0;background:#fafafd;}
    )");
    auto *root = new QWidget;
    auto *outer = new QHBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    setCentralWidget(root);
    auto *side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(218);
    auto *navigation = new QVBoxLayout(side);
    navigation->setContentsMargins(14, 24, 14, 20);
    navigation->setSpacing(5);
    navigation->addWidget(label("◉  PushToDictate", "brand"));
    navigation->addSpacing(20);
    outer->addWidget(side);
    auto *body = new QWidget;
    auto *content = new QVBoxLayout(body);
    content->setContentsMargins(30, 26, 30, 18);
    content->setSpacing(15);
    outer->addWidget(body, 1);
    auto *header = new QHBoxLayout;
    auto *title = label(tr("Diktat"), "title");
    header->addWidget(title, 1);
    status_ = label(tr("Einrichtung"), "status");
    header->addWidget(status_);
    pause_ = button(tr("Pause"));
    header->addWidget(pause_);
    content->addLayout(header);
    connect(pause_, &QPushButton::clicked, this, &Window::togglePause);
    pages_ = new QStackedWidget;
    content->addWidget(pages_, 1);
    message_ = label(tr("Wähle ein Mikrofon und importiere ein Modell."), "notice");
    message_->setObjectName("statusMessage");
    content->addWidget(message_);
    const QStringList names = {tr("Diktat"),         tr("Verlauf"), tr("Modelle"),     tr("Wörterbuch"),
                               tr("Tastenbelegung"), tr("Audio"),   tr("Textausgabe"), tr("Allgemein"),
                               tr("Datenschutz"),    tr("Diagnose")};
    QList<QPushButton *> nav;
    QList<QVBoxLayout *> layouts;
    for (int i = 0; i < names.size(); ++i) {
        if (i == 4) {
            navigation->addSpacing(14);
            navigation->addWidget(label(tr("EINSTELLUNGEN"), "muted"));
        }
        auto *link = button(names[i], "nav");
        link->setIcon(QIcon(QString(":/icons/%1.svg").arg(i)));
        link->setIconSize(QSize(20, 20));
        link->setCheckable(true);
        link->setChecked(i == 0);
        nav.append(link);
        navigation->addWidget(link);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        auto *page = new QWidget;
        page->setObjectName("page");
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 8, 0);
        layout->setSpacing(15);
        scroll->setWidget(page);
        pages_->addWidget(scroll);
        layouts.append(layout);
    }
    for (int i = 0; i < nav.size(); ++i)
        connect(nav[i], &QPushButton::clicked, this, [this, i, title, names, nav] {
            pages_->setCurrentIndex(i);
            title->setText(names[i]);
            for (int j = 0; j < nav.size(); ++j)
                nav[j]->setChecked(i == j);
        });
    navigation->addStretch();
    navigation->addWidget(label("whisper.cpp\n" + tr("Lokales Diktat"), "muted"));
    // Main dictation page.
    auto *main = layouts[0];
    auto *hero = new QFrame;
    hero->setObjectName("hero");
    auto *heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(24, 22, 24, 22);
    clock_ = label("00:00", "clock");
    clock_->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(clock_);
    wave_ = new Wave;
    heroLayout->addWidget(wave_);
    hold_ = button(tr("Zum Diktieren halten"), "hold");
    heroLayout->addWidget(hold_, 0, Qt::AlignHCenter);
    auto *hint = label(tr("Testfeld · Loslassen zum Beenden"), "heroHint");
    hint->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(hint);
    main->addWidget(hero);
    connect(hold_, &QPushButton::pressed, this, [this] { begin(true); });
    connect(hold_, &QPushButton::released, this, [this] {
        if (internal_)
            release();
    });
    auto *quick = card(main);
    auto *quickRow = new QHBoxLayout;
    auto *modelBox = new QVBoxLayout;
    modelBox->addWidget(label(tr("Modell"), "muted"));
    quickModels_ = new QComboBox;
    modelBox->addWidget(quickModels_);
    quickRow->addLayout(modelBox, 1);
    auto *languageBox = new QVBoxLayout;
    languageBox->addWidget(label(tr("Sprachen"), "muted"));
    languages_ = button("");
    languageBox->addWidget(languages_);
    quickRow->addLayout(languageBox, 1);
    auto *triggerBox = new QVBoxLayout;
    triggerBox->addWidget(label(tr("Auslöser"), "muted"));
    triggerLink_ = button(tr("Taste festlegen"));
    triggerBox->addWidget(triggerLink_);
    quickRow->addLayout(triggerBox, 1);
    quick->addLayout(quickRow);
    connect(triggerLink_, &QPushButton::clicked, nav[4], &QPushButton::click);
    connect(languages_, &QPushButton::clicked, this, &Window::chooseLanguages);
    connect(quickModels_, &QComboBox::activated, this,
            [this](int i) { activateModel(quickModels_->itemData(i).toString()); });
    auto *testCard = card(main, tr("Testfeld"));
    test_ = new QTextEdit;
    test_->setPlaceholderText(tr("Dein Diktat erscheint hier …"));
    test_->setFixedHeight(118);
    test_->setAcceptRichText(false);
    testCard->addWidget(test_);
    auto *testActions = new QHBoxLayout;
    languageLabel_ = label("", "muted");
    testActions->addWidget(languageLabel_, 1);
    auto *clear = button(tr("Leeren"));
    auto *copy = button(tr("Kopieren"));
    testActions->addWidget(clear);
    testActions->addWidget(copy);
    testCard->addLayout(testActions);
    connect(clear, &QPushButton::clicked, test_, &QTextEdit::clear);
    connect(copy, &QPushButton::clicked, this, [this] {
        platform_.clipboard().copy(test_->toPlainText());
        notify(tr("Text kopiert."));
    });
    auto *pendingCard = card(content, tr("Erkannter Text · Vorschau"));
    pendingFrame_ = qobject_cast<QFrame *>(pendingCard->parentWidget());
    content->insertWidget(content->indexOf(message_), pendingFrame_);
    pendingText_ = new QTextEdit;
    pendingText_->setObjectName("pendingText");
    pendingText_->setReadOnly(true);
    pendingText_->setAcceptRichText(false);
    pendingText_->setFixedHeight(86);
    pendingCard->addWidget(pendingText_);
    pendingCard->addWidget(
        label(tr("Weitere zurückgehaltene Diktate werden ergänzt. Die Vorschau läuft nach fünf Minuten ab."),
              "muted"));
    auto *pendingActions = new QHBoxLayout;
    copyPending_ = button(tr("Kopieren"), "primary");
    discardPending_ = button(tr("Verwerfen"));
    discardPending_->setObjectName("discardPending");
    pendingActions->addStretch();
    pendingActions->addWidget(copyPending_);
    pendingActions->addWidget(discardPending_);
    pendingCard->addLayout(pendingActions);
    connect(copyPending_, &QPushButton::clicked, this, [this] {
        if (!pending_.isEmpty()) {
            if (!platform_.clipboard().copyForOutput(pending_)) {
                notify(tr("Zwischenablage nicht verfügbar. Text bleibt in der Vorschau."));
                return;
            }
            pending_.clear();
            updatePending();
            notify(tr("Text kopiert. Im gewünschten Feld manuell einfügen."));
        }
    });
    connect(discardPending_, &QPushButton::clicked, this, [this] {
        pending_.clear();
        updatePending();
    });
    // History and privacy use the same local store.
    auto *history = card(layouts[1], tr("Verlauf"));
    historyList_ = new QListWidget;
    history->addWidget(historyList_);
    auto *hActions = new QHBoxLayout;
    auto *hCopy = button(tr("Kopieren"));
    auto *hDelete = button(tr("Löschen"));
    hActions->addWidget(hCopy);
    hActions->addWidget(hDelete);
    history->addLayout(hActions);
    connect(hCopy, &QPushButton::clicked, this, [this] {
        if (auto *item = historyList_->currentItem())
            platform_.clipboard().copy(item->data(Qt::UserRole + 1).toString());
    });
    connect(hDelete, &QPushButton::clicked, this, [this] {
        if (auto *item = historyList_->currentItem()) {
            QSqlQuery q(history_);
            q.prepare("DELETE FROM diktat WHERE id = ?");
            q.addBindValue(item->data(Qt::UserRole));
            q.exec();
            refreshHistory();
        }
    });
    auto *recognition = card(layouts[2], tr("Erkennung"));
    models_ = new QComboBox;
    models_->setObjectName("installedModels");
    models_->setMinimumWidth(240);
    row(recognition, tr("Installierte Modelle"))->addWidget(models_);
    modelHint_ = label("", "muted");
    recognition->addWidget(modelHint_);
    recommendedDownload_ = button(tr("Empfehlung: Small herunterladen"), "primary");
    recommendedDownload_->setObjectName("recommendedDownload");
    recognition->addWidget(recommendedDownload_, 0, Qt::AlignLeft);
    connect(recommendedDownload_, &QPushButton::clicked, this, [this] {
        for (const auto &model : catalog())
            if (model.filename == "ggml-small.bin") {
                downloadModel(model);
                break;
            }
    });
    activate_ = button(tr("Aktivieren"), "primary");
    activate_->setObjectName("activateModel");
    recognition->addWidget(activate_, 0, Qt::AlignRight);
    connect(activate_, &QPushButton::clicked, this,
            [this] { activateModel(models_->currentData().toString()); });
    connect(models_, &QComboBox::currentIndexChanged, this, [this] { refreshModelControls(); });
    modelLanguages_ = button("");
    row(recognition, tr("Sprachen"), tr("Eine oder mehrere auswählen"))->addWidget(modelLanguages_);
    connect(modelLanguages_, &QPushButton::clicked, this, &Window::chooseLanguages);
    row(recognition, tr("Beschleunigung"))->addWidget(label(tr("CPU")));
    auto *warm = new QCheckBox(tr("Modell im Speicher halten"));
    warm->setChecked(settings_.group("speech").value("keepLoaded").toBool());
    recognition->addWidget(warm);
    connect(warm, &QCheckBox::toggled, this, [this](bool on) { setOption("speech", "keepLoaded", on); });
    auto *library = card(layouts[2], tr("Modellbibliothek"));
    import_ = button(tr("Lokale Datei importieren"), "primary");
    library->addWidget(import_);
    connect(import_, &QPushButton::clicked, this, &Window::importModel);
    library->addWidget(label(
        tr("Modelle aus vertrauenswürdiger Quelle importieren. Ein lokaler Hash bestätigt keine Herkunft."),
        "muted"));
    removeModel_ = button(tr("Inaktives Modell entfernen"));
    library->addWidget(removeModel_);
    connect(removeModel_, &QPushButton::clicked, this, [this] {
        const auto id = models_->currentData().toString();
        if (busy_ || id.isEmpty() || id == activeModel_)
            return;
        if (QMessageBox::question(this, tr("Modell entfernen"),
                                  tr("Verwaltete Modelldatei wirklich löschen?")) == QMessageBox::Yes) {
            QFile::remove(Settings::modelDirectory() + "/" + id);
            refreshModels();
            refresh();
        }
    });
    auto *catalogCard = card(layouts[2], tr("Weitere Modelle"));
    auto *progress = new QProgressBar;
    progress->setRange(0, 100);
    progress->setValue(0);
    progress->setObjectName("modelDownloadProgress");
    progress->setTextVisible(false);
    auto *downloadStatus = label("", "muted");
    downloadStatus->hide();
    catalogCard->addWidget(downloadStatus);
    progress->hide();
    catalogCard->addWidget(progress);
    auto *stopDownload = button(tr("Download abbrechen"));
    stopDownload->setEnabled(false);
    stopDownload->hide();
    catalogCard->addWidget(stopDownload);
    connect(stopDownload, &QPushButton::clicked, &downloader_, &Downloader::cancel);
    for (const auto &model : catalog()) {
        auto *line = row(catalogCard, model.name, tr("Mehrsprachig · %1 MB").arg(model.bytes / 1000000));
        auto *download = button(tr("Herunterladen"));
        line->addWidget(download);
        connect(download, &QPushButton::clicked, this, [this, model] { downloadModel(model); });
    }
    connect(
        &downloader_, &Downloader::progress, this,
        [progress, stopDownload, downloadStatus](qint64 bytes, qint64 total) {
            const auto percent = int(bytes * 100 / total);
            progress->setValue(percent);
            downloadStatus->setText(
                tr("Download: %1 von %2 MB · %3 %").arg(bytes / 1000000).arg(total / 1000000).arg(percent));
            downloadStatus->show();
            stopDownload->setEnabled(true);
            progress->show();
            stopDownload->show();
        });
    connect(&downloader_, &Downloader::finished, this,
            [this, progress, stopDownload, downloadStatus](const QString &id, const QString &error) {
                progress->setValue(error.isEmpty() ? 100 : 0);
                stopDownload->setEnabled(false);
                stopDownload->hide();
                progress->hide();
                downloadStatus->hide();
                refreshModels();
                const auto index = models_->findData(id);
                if (!id.isEmpty() && index >= 0)
                    models_->setCurrentIndex(index);
                notify(error.isEmpty() ? tr("Integritätsprüfung bestanden. Modell kann aktiviert werden.")
                                       : error);
                refresh();
            });
    auto *dict = card(layouts[3], tr("Textregeln"));
    auto *dictOn = new QCheckBox(tr("Ersetzungen anwenden"));
    dictOn->setChecked(settings_.group("dictionary").value("enabled").toBool());
    dict->addWidget(dictOn);
    connect(dictOn, &QCheckBox::toggled, this, [this](bool on) { setOption("dictionary", "enabled", on); });
    auto *rules = new QTableWidget(0, 3);
    rules->setHorizontalHeaderLabels(
        {tr("Erkannter Begriff"), tr("Ersetzen durch"), tr("Groß-/Kleinschreibung")});
    rules->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rules->setSelectionBehavior(QAbstractItemView::SelectRows);
    rules->setMinimumHeight(190);
    dict->addWidget(rules);
    auto appendRule = [rules](const QString &from, const QString &to, bool sensitive) {
        QSignalBlocker blocker(rules);
        const int index = rules->rowCount();
        rules->insertRow(index);
        rules->setItem(index, 0, new QTableWidgetItem(from));
        rules->setItem(index, 1, new QTableWidgetItem(to));
        auto *item = new QTableWidgetItem;
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        item->setCheckState(sensitive ? Qt::Checked : Qt::Unchecked);
        rules->setItem(index, 2, item);
    };
    for (const auto rule : settings_.group("dictionary").value("replacements").toArray()) {
        const auto data = rule.toObject();
        appendRule(data.value("from").toString(), data.value("to").toString(),
                   data.value("caseSensitive").toBool());
    }
    auto *ruleActions = new QHBoxLayout;
    auto *addRule = button(tr("Hinzufügen"));
    auto *removeRule = button(tr("Entfernen"));
    ruleActions->addWidget(addRule);
    ruleActions->addWidget(removeRule);
    dict->addLayout(ruleActions);
    connect(addRule, &QPushButton::clicked, this, [rules, appendRule] {
        if (rules->rowCount() < 100)
            appendRule({}, {}, false);
    });
    connect(removeRule, &QPushButton::clicked, this, [rules] {
        if (rules->currentRow() >= 0)
            rules->removeRow(rules->currentRow());
    });
    auto collect = [rules] {
        QJsonArray result;
        for (int i = 0; i < rules->rowCount(); ++i)
            result.append(QJsonObject{{"from", rules->item(i, 0)->text().trimmed()},
                                      {"to", rules->item(i, 1)->text().trimmed()},
                                      {"caseSensitive", rules->item(i, 2)->checkState() == Qt::Checked}});
        return result;
    };
    auto *previewInput = new QLineEdit;
    previewInput->setPlaceholderText(tr("Test: Secure Go"));
    auto *previewResult = label(tr("Vorschau der Ersetzungen"), "muted");
    dict->addWidget(previewInput);
    dict->addWidget(previewResult);
    auto showPreview = [collect, previewInput, previewResult] {
        const auto config = collect();
        previewResult->setText(validRules(config) ? replaceWords(previewInput->text(), config)
                                                  : QObject::tr("Ungültige oder doppelte Begriffe."));
    };
    connect(previewInput, &QLineEdit::textChanged, this, showPreview);
    connect(rules, &QTableWidget::itemChanged, this, showPreview);
    auto *terms = card(layouts[3], tr("Fachbegriffe"));
    auto *prompt = new QTextEdit(settings_.group("dictionary").value("terms").toString());
    prompt->setPlaceholderText(tr("Ein Begriff pro Zeile"));
    terms->addWidget(prompt);
    auto *saveRules = button(tr("Anwenden"), "primary");
    terms->addWidget(saveRules);
    connect(saveRules, &QPushButton::clicked, this, [this, collect, prompt] {
        const auto result = collect();
        if (!validRules(result)) {
            notify(tr("Leere, doppelte oder ungültige Textregel."));
            return;
        }
        auto group = settings_.group("dictionary");
        group["replacements"] = result;
        group["terms"] = prompt->toPlainText().left(1024);
        if (settings_.replace("dictionary", group))
            notify(tr("Wörterbuch gespeichert."));
        else
            notify(settings_.error());
    });
    auto *keys = card(layouts[4], tr("Push-to-Talk"));
    triggerState_ = label(tr("Noch nicht festgelegt"));
    row(keys, tr("Aktuelle Diktattaste"), platform_.labels().shortcutLocation)->addWidget(triggerState_);
    bindShortcut_ = button(tr("Globale Taste festlegen"), "primary");
    bindShortcut_->setObjectName("bindShortcut");
    keys->addWidget(bindShortcut_);
    connect(bindShortcut_, &QPushButton::clicked, this, [this] {
        if (busy_ || controller_.active() || controller_.state() == State::Paused) {
            notify(tr("Diktat zuerst beenden oder fortsetzen."));
            return;
        }
        trigger_.bind(settings_.group("trigger").value("shortcut").toString(),
                      [this](const QString &sequence) { return saveShortcut(sequence); });
        refreshTrigger();
    });
    testShortcut_ = button(tr("Taste testen (ohne Mikrofon)"));
    keys->addWidget(testShortcut_);
    shortcutTestState_ = label(tr("Drücken und Loslassen getrennt prüfen."), "muted");
    keys->addWidget(shortcutTestState_);
    connect(testShortcut_, &QPushButton::clicked, this, [this] {
        if (!trigger_.bound() || controller_.active() || busy_)
            return;
        shortcutTestActive_ = true;
        shortcutTestPressed_ = false;
        shortcutTestState_->setText(
            tr("Drücke innerhalb von 10 Sekunden die zugewiesene Taste und lasse sie los."));
        shortcutTestDeadline_.start(10000);
        refreshTrigger();
    });
    keys->addWidget(label(platform_.labels().shortcutInstructions, "notice"));
    // Audio and feedback.
    auto *audio = card(layouts[5], tr("Mikrofon"));
    microphones_ = new QComboBox;
    microphones_->addItem(tr("Systemstandard"), "default");
    if (!headless_)
        for (const auto &mic : QMediaDevices::audioInputs())
            microphones_->addItem(mic.description(), QString::fromLatin1(mic.id().toBase64()));
    const auto selected = microphones_->findData(settings_.group("audio").value("deviceId").toString());
    if (selected >= 0)
        microphones_->setCurrentIndex(selected);
    else
        microphones_->addItem(tr("Gerät nicht verfügbar"),
                              settings_.group("audio").value("deviceId").toString()),
            microphones_->setCurrentIndex(microphones_->count() - 1);
    row(audio, tr("Audioeingang"))->addWidget(microphones_);
    connect(microphones_, &QComboBox::activated, this,
            [this](int i) { setOption("audio", "deviceId", microphones_->itemData(i).toString()); });
    meterBar_ = new QProgressBar;
    meterBar_->setRange(0, 100);
    audio->addWidget(meterBar_);
    auto *meter = button(tr("Pegel testen"));
    audio->addWidget(meter);
    connect(meter, &QPushButton::clicked, this, [this] {
        if (busy_ || controller_.active() || meter_)
            return;
        meter_ = capture_.start(device(), 10);
        if (meter_)
            meterDeadline_.start(10000);
        else
            notify(tr("Audioeingang nicht verfügbar."));
        refresh();
    });
    auto *duration = new QSpinBox;
    duration->setRange(10, 600);
    duration->setSuffix(" s");
    duration->setValue(settings_.group("audio").value("maxSeconds").toInt());
    row(audio, tr("Aufnahmelimit"))->addWidget(duration);
    connect(duration, &QSpinBox::valueChanged, this,
            [this](int value) { setOption("audio", "maxSeconds", value); });
    auto *feedback = card(layouts[5], tr("Rückmeldung"));
    for (const auto &[key, caption] :
         QList<QPair<QString, QString>>{{"startSound", tr("Startton")}, {"stopSound", tr("Stoppton")}}) {
        auto *toggle = new QCheckBox(caption);
        toggle->setChecked(settings_.group("feedback").value(key).toBool());
        feedback->addWidget(toggle);
        connect(toggle, &QCheckBox::toggled, this, [this, key](bool on) { setOption("feedback", key, on); });
    }
    auto *overlayToggle = new QCheckBox(tr("Aufnahme-Overlay"));
    overlayToggle->setObjectName("overlayToggle");
    overlayToggle->setEnabled(support_.overlay.supported);
    overlayToggle->setChecked(settings_.group("feedback").value("overlay").toBool());
    feedback->addWidget(overlayToggle);
    connect(overlayToggle, &QCheckBox::toggled, this, [this, overlayToggle](bool on) {
        if (!setOption("feedback", "overlay", on)) {
            const QSignalBlocker blocker(overlayToggle);
            overlayToggle->setChecked(settings_.group("feedback").value("overlay").toBool());
        } else if (!on) {
            overlayPreview_.stop();
            overlay_.hide();
        }
    });
    auto *overlayTest = button(tr("Overlay fünf Sekunden testen"));
    overlayTest->setObjectName("overlayTest");
    overlayTest->setEnabled(support_.overlay.supported);
    feedback->addWidget(overlayTest);
    overlayPreview_.setSingleShot(true);
    connect(&overlayPreview_, &QTimer::timeout, this, [this] {
        if (!controller_.active())
            overlay_.hide();
    });
    connect(overlayTest, &QPushButton::clicked, this, [this] {
        if (!controller_.active() && !busy_) {
            overlay_.test();
            overlayPreview_.start(5000);
        }
    });
    feedback->addWidget(label(platform_.labels().overlayHint, "muted"));
    auto *output = card(layouts[6], tr("Einfügen"));
    outputMode_ = new QComboBox;
    outputMode_->addItem(tr("Vorschau"), "preview");
    if (support_.paste.supported || support_.direct.supported) {
        if (support_.paste.supported)
            outputMode_->addItem(tr("Nur kopieren"), "clipboard");
        outputMode_->addItem(tr("Automatisch einfügen"), "automatic");
    }
    row(output, tr("Ausgabemodus"))->addWidget(outputMode_);
    connect(outputMode_, &QComboBox::activated, this, [this](int index) {
        const auto mode = outputMode_->itemData(index).toString();
        if (mode == "automatic" && settings_.group("output").value("mode").toString() != "automatic") {
            notify(tr("Bestätige zuerst einen erfolgreichen Einfügetest."));
        } else if (mode == "clipboard") {
            if (prepareFocus())
                setOption("output", "mode", mode);
        } else
            setOption("output", "mode", mode);
        refreshOutput();
    });
    output->addWidget(label(platform_.labels().outputHint, "notice"));
    auto *grantOutput = button(tr("Tastatursimulation freigeben"));
    grantOutput->setEnabled(support_.paste.supported);
    output->addWidget(grantOutput);
    connect(grantOutput, &QPushButton::clicked, this, [this] {
        if (controller_.active() || busy_ || meter_ || outputTestActive_ ||
            controller_.state() == State::Paused)
            return;
        if (!prepareFocus()) {
            return;
        }
        if (!usesPaste()) {
            auto options = settings_.group("output");
            options["mode"] = "preview";
            options["adapter"] = output_.id();
            if (!settings_.replace("output", options)) {
                notify(settings_.error());
                return;
            }
            direct_.close();
        }
        outputTestRequested_ = false;
        output_.authorize();
        refreshOutput();
    });
    auto *grantDirect = button(platform_.labels().grantDirect);
    grantDirect->setObjectName("grantDirect");
    grantDirect->setEnabled(support_.direct.supported);
    output->addWidget(grantDirect);
    connect(grantDirect, &QPushButton::clicked, this, [this] {
        if (controller_.active() || busy_ || meter_ || outputTestActive_ ||
            controller_.state() == State::Paused)
            return;
        const bool confirmed = usesDirect() && settings_.group("output").value("mode") == "automatic";
        if (!direct_.authorize()) {
            refreshOutput();
            notify(platform_.labels().directSetup);
            return;
        }
        auto options = settings_.group("output");
        if (!confirmed)
            options["mode"] = "preview";
        options["adapter"] = direct_.id();
        if (!settings_.replace("output", options)) {
            direct_.close();
            notify(settings_.error());
            return;
        }
        output_.close();
        outputTestRequested_ = false;
        notify(confirmed ? tr("Automatisches Einfügen ist aktiviert.") : platform_.labels().directReady);
        refresh();
    });
    if (auto *apps = platform_.typingApps()) {
        apps->setGrants(settings_.group("output").value("typingApps").toObject());
        auto *manage = button(tr("Unicode-Eingabe für Apps verwalten"));
        manage->setObjectName("manageTypingApps");
        output->addWidget(manage);
        connect(manage, &QPushButton::clicked, this, &Window::manageTypingApps);
    }
    outputAdapterLabel_ = label(QString(), "muted");
    output->addWidget(outputAdapterLabel_);
    auto *revokeOutput = button(tr("Freigabe zurückziehen"));
    revokeOutput->setObjectName("revokeOutput");
    output->addWidget(revokeOutput);
    connect(revokeOutput, &QPushButton::clicked, this, [this] {
        outputTestActive_ = outputTestPressed_ = outputTestRequested_ = false;
        outputTestDeadline_.stop();
        direct_.cancel(jobDirectTarget_);
        direct_.cancel(outputTestDirectTarget_);
        jobDirectTarget_ = outputTestDirectTarget_ = {};
        output_.close();
        direct_.close();
        auto options = settings_.group("output");
        options["mode"] = "preview";
        if (auto *apps = platform_.typingApps()) {
            apps->setGrants({});
            options.remove("typingApps");
        }
        if (settings_.replace("output", options))
            notify(tr("Textausgabe-Freigabe zurückgezogen."));
        else
            notify(settings_.error());
        refreshOutput();
    });
    prepareOutputTest_ = button(tr("Einfügetest vorbereiten"), "primary");
    prepareOutputTest_->setObjectName("prepareOutputTest");
    output->addWidget(prepareOutputTest_);
    connect(prepareOutputTest_, &QPushButton::clicked, this, [this] {
        if (!outputAuthorized() || !trigger_.bound() || controller_.active() || busy_)
            return;
        if (!usesDirect() && !prepareFocus())
            return;
        testUsesDirect_ = usesDirect();
        outputTestActive_ = true;
        outputTestPressed_ = outputTestRequested_ = false;
        outputTestDeadline_.start(30000);
        notify(tr("Wechsle innerhalb von 30 Sekunden in ein leeres externes Textfeld. Halte die Diktattaste "
                  "kurz und lasse sie los. Es wird kein Mikrofon geöffnet."));
        refreshOutput();
    });
    enableAutomatic_ = button(tr("Test erfolgreich · automatisch einfügen aktivieren"), "primary");
    enableAutomatic_->setObjectName("enableAutomatic");
    output->addWidget(enableAutomatic_);
    connect(enableAutomatic_, &QPushButton::clicked, this, [this] {
        if (outputTestRequested_ && outputAuthorized()) {
            if (setOption("output", "mode", "automatic")) {
                outputTestRequested_ = false;
                notify(tr("Automatisches Einfügen aktiviert. Bitte das gewünschte Eingabefeld fokussieren "
                          "und diktieren."));
            }
            refreshOutput();
        }
    });
    auto *testOutput = button(tr("Unicode-Testtext kopieren"));
    testOutput->setVisible(support_.paste.supported);
    output->addWidget(testOutput);
    connect(testOutput, &QPushButton::clicked, this, [this] {
        if (platform_.clipboard().copyForOutput(tr("Diktattest – Grüße aus Köln")))
            notify(tr("Füge den Testtext manuell in einem leeren externen Editor ein."));
        else
            notify(tr("Zwischenablage nicht verfügbar."));
    });
    auto *general = card(layouts[7], tr("Desktop"));
    auto *language = new QComboBox;
    language->setObjectName("interfaceLanguage");
    language->addItem("English", "en");
    language->addItem("Deutsch", "de");
    language->setCurrentIndex(settings_.group("app").value("interfaceLanguage") == "de" ? 1 : 0);
    row(general, tr("Oberflächensprache"),
        tr("Wird nach dem Beenden und erneuten Starten der App übernommen."))
        ->addWidget(language);
    connect(language, &QComboBox::currentIndexChanged, this, [this, language](int index) {
        if (!setOption("app", "interfaceLanguage", language->itemData(index).toString())) {
            QSignalBlocker blocker(language);
            language->setCurrentIndex(settings_.group("app").value("interfaceLanguage") == "de" ? 1 : 0);
        }
    });
    auto trayOption = [this, general](const QString &key, const QString &text) {
        auto *toggle = new QCheckBox(text);
        toggle->setObjectName(key);
        toggle->setEnabled(QSystemTrayIcon::isSystemTrayAvailable());
        toggle->setChecked(settings_.group("app").value(key).toBool());
        general->addWidget(toggle);
        connect(toggle, &QCheckBox::toggled, this, [this, toggle, key](bool on) {
            if (!setOption("app", key, on)) {
                const QSignalBlocker blocker(toggle);
                toggle->setChecked(settings_.group("app").value(key).toBool());
            }
        });
    };
    trayOption("closeToTray", tr("Beim Schließen im Systembereich behalten"));
    if (support_.minimizeToTray)
        trayOption("minimizeToTray", tr("Beim Minimieren im Systembereich behalten"));
    auto *autostart = new QCheckBox(tr("Beim Anmelden starten"));
    autostart->setEnabled(support_.autostart.supported);
    autostart->setObjectName("autostart");
    autostart->setChecked(platform_.autostart().enabled());
    general->addWidget(autostart);
    connect(autostart, &QCheckBox::toggled, this, [this, autostart](bool enabled) {
        QString error;
        auto &login = platform_.autostart();
        const bool before = login.enabled();
        if (!controller_.active() && !busy_ && login.update(enabled, error)) {
            if (setOption("app", "autostart", enabled))
                return;
            login.update(before, error);
        }
        const QSignalBlocker blocker(autostart);
        autostart->setChecked(login.enabled());
        notify(error.isEmpty() ? tr("Autostart konnte nicht geändert werden.") : error);
    });
    trayOption("startHidden", tr("Beim Anmelden im Hintergrund starten"));
    auto *privacy = card(layouts[8], tr("Speicherung"));
    auto *recordHistory = new QCheckBox(tr("Transkriptionsverlauf"));
    recordHistory->setChecked(settings_.group("history").value("enabled").toBool());
    privacy->addWidget(recordHistory);
    connect(recordHistory, &QCheckBox::toggled, this, [this](bool on) {
        if (setOption("history", "enabled", on))
            refreshHistory();
    });
    auto *retention = new QComboBox;
    for (int n : {1, 7, 30})
        retention->addItem(n == 1 ? tr("1 Tag") : tr("%1 Tage").arg(n), n);
    retention->setCurrentIndex(
        retention->findData(settings_.group("history").value("retentionDays").toInt()));
    row(privacy, tr("Aufbewahrung"))->addWidget(retention);
    connect(retention, &QComboBox::activated, this, [this, retention](int i) {
        if (setOption("history", "retentionDays", retention->itemData(i).toInt()))
            refreshHistory();
    });
    auto *deleteHistory = button(tr("Verlauf löschen"));
    privacy->addWidget(deleteHistory);
    connect(deleteHistory, &QPushButton::clicked, this, [this] {
        if (history_.isOpen() && QMessageBox::question(this, tr("Verlauf löschen"),
                                                       tr("Alle Einträge löschen?")) == QMessageBox::Yes) {
            QSqlQuery(history_).exec("DELETE FROM diktat");
            refreshHistory();
        }
    });
    privacy->addWidget(label(platform_.labels().privacy, "muted"));
    auto *diag = card(layouts[9], tr("Systemprüfung"));
    diagnostics_ = label("");
    diag->addWidget(diagnostics_);
    auto *check = button(tr("Fähigkeiten prüfen"));
    diag->addWidget(check);
    check->setObjectName("checkComponents");
    auto *components = label("", "muted");
    components->setObjectName("componentReport");
    diag->addWidget(components);
    auto *probe = new QFutureWatcher<PlatformCapabilities>(this);
    connect(probe, &QFutureWatcher<PlatformCapabilities>::finished, this, [this, probe, components, check] {
        auto result = probe->result();
        shortcutsAvailable_ = result.shortcuts.available;
        if (!QSystemTrayIcon::isSystemTrayAvailable())
            result.notes << tr("Kein Systembereich erkannt. Beim Schließen wird die App beendet.");
        if (!headless_ && QMediaDevices::audioInputs().isEmpty())
            result.notes << tr("Kein Mikrofon erkannt. Prüfe die Audioeinstellungen.");
        components->setText(result.notes.join("\n\n"));
        check->setEnabled(true);
        refresh();
    });
    auto inspect = [this, probe, components, check] {
        check->setEnabled(false);
        components->setText(tr("Systemkomponenten werden geprüft …"));
        probe->setFuture(platform_.inspect());
    };
    connect(check, &QPushButton::clicked, this, inspect);
    if (!headless_)
        inspect();
    for (auto *layout : layouts)
        layout->addStretch();
    updatePending();
}
void Window::manageTypingApps() {
    auto *apps = platform_.typingApps();
    if (!apps || busy_ || controller_.active() || outputTestActive_ || meter_)
        return;
    if (!usesDirect() || !direct_.authorized()) {
        notify(platform_.labels().directDenied);
        return;
    }
    const auto saved = settings_.group("output").value("typingApps").toObject();
    const auto running = apps->runningApps();
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Unicode-Eingabe für Apps verwalten"));
    dialog.setMinimumWidth(520);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(label(tr("Öffne WordCraft vor diesem Dialog. Markiere nur vertrauenswürdige Apps. "
                               "Entferne den Haken, um eine Freigabe zurückzuziehen.")));
    layout->addWidget(label(tr("SendInput tippt in das aktive Fenster. Die Freigabe gilt für die gesamte "
                               "App. Interne Fokuswechsel und Passwortfelder sind nicht immer erkennbar. "
                               "Diktiere nur im Dokument und wechsle während der Eingabe nicht das Fenster."),
                            "notice"));
    auto *list = new QListWidget;
    list->setObjectName("typingApps");
    layout->addWidget(list);
    auto paths = running.keys();
    for (const auto &path : saved.keys())
        if (!running.contains(path))
            paths.append(path);
    for (const auto &path : paths) {
        const auto id = running.value(path).toString(saved.value(path).toString());
        if (id.isEmpty())
            continue;
        auto *item = new QListWidgetItem(QDir::toNativeSeparators(path), list);
        item->setToolTip(item->text());
        item->setData(Qt::UserRole, path);
        item->setData(Qt::UserRole + 1, id);
        item->setCheckState(saved.value(path).toString() == id ? Qt::Checked : Qt::Unchecked);
    }
    if (!list->count())
        layout->addWidget(
            label(tr("Keine kompatible App geöffnet. Starte WordCraft und öffne diesen Dialog erneut.")));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || !direct_.authorized() || controller_.active() || busy_)
        return;
    QJsonObject selected;
    for (int i = 0; i < list->count(); ++i) {
        const auto *item = list->item(i);
        if (item->checkState() == Qt::Checked)
            selected.insert(item->data(Qt::UserRole).toString(), item->data(Qt::UserRole + 1).toString());
    }
    if (!setOption("output", "typingApps", selected))
        return;
    apps->setGrants(selected);
    outputTestRequested_ = false;
    notify(tr("Apps mit freigegebener Unicode-Eingabe: %1").arg(selected.size()));
    refreshOutput();
}

void Window::setupTray() {
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    tray_.setIcon(windowIcon());
    auto *menu = new QMenu(this);
    menu->addAction(tr("Einstellungen"), this, [this] {
        showNormal();
        raise();
        activateWindow();
    });
    menu->addAction(tr("Pause / Fortsetzen"), this, &Window::togglePause);
    menu->addAction(tr("Abbrechen"), this, &Window::cancel);
    menu->addAction(tr("Ausstehendes Ergebnis"), this, [this] {
        showNormal();
        pages_->setCurrentIndex(0);
        raise();
        activateWindow();
    });
    menu->addAction(tr("Beenden"), this, [this] {
        quitting_ = true;
        cancel();
        qApp->quit();
    });
    tray_.setContextMenu(menu);
    tray_.show();
    connect(&tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            showNormal();
            raise();
            activateWindow();
        }
    });
}

void Window::notify(const QString &text) {
    message_->setText(text);
}
void Window::refresh() {
    const auto state = controller_.state();
    const bool active = controller_.active().has_value();
    const auto text = state == State::Paused      ? tr("Pausiert")
                      : state == State::Recording ? tr("Aufnahme")
                      : state == State::Starting  ? tr("Startet")
                      : busy_                     ? tr("Beschäftigt")
                      : ready_                    ? tr("Bereit")
                                                  : tr("Einrichtung");
    status_->setText(text);
    if (state == State::Recording)
        status_->setStyleSheet("background:#ffdfeb;color:#992d4f;");
    else if (state == State::Paused || state == State::Setup)
        status_->setStyleSheet("background:#fff0d6;color:#885b15;");
    else
        status_->setStyleSheet("");
    tray_.setToolTip("PushToDictate · " + text);
    pause_->setText(state == State::Paused ? tr("Fortsetzen") : tr("Pause"));
    hold_->setText(state == State::Recording ? tr("● Aufnahme läuft")
                   : busy_                   ? tr("Transkribiere …")
                                             : tr("Zum Diktieren halten"));
    if (!active)
        hold_->setEnabled((internal_ && controller_.held()) ||
                          (ready_ && !busy_ && !meter_ && state != State::Paused));
    for (QWidget *control : QList<QWidget *>{languages_, modelLanguages_, import_, microphones_})
        control->setEnabled(!active && !busy_ && !meter_);
    for (int i = 2; i < pages_->count() - 1; ++i)
        pages_->widget(i)->setEnabled(!active && !busy_ && !meter_);
    refreshModelControls();
    refreshTrigger();
    const auto language = displayLanguage(settings_.group("speech"));
    languages_->setText(language + " ▾");
    modelLanguages_->setText(language + " ▾");
    diagnostics_->setText(platform_.labels().diagnostics.arg(
        platform_.sessionName(), QString::fromLatin1(qVersion()),
        headless_ ? tr("Geräteprüfung im Headless-Test deaktiviert")
                  : (trigger_.bound() || shortcutsAvailable_ ? tr("verfügbar") : tr("nicht verfügbar")),
        trigger_.bound() ? trigger_.dictationShortcut() : tr("unbelegt"),
        outputMode_ ? outputMode_->currentText() +
                          (usesDirect() ? (direct_.authorized() ? platform_.labels().directConnected
                                                                : platform_.labels().directDisconnected)
                                        : (output_.authorized() ? platform_.labels().pasteGranted
                                                                : tr(" · ohne Tastatursimulation")))
                    : tr("Vorschau"),
        activeModel_.isEmpty() ? tr("keines") : activeModel_.left(12)));
}
bool Window::saveShortcut(const QString &shortcut) {
    auto trigger = settings_.group("trigger");
    const auto kind = shortcut.isEmpty() ? QString("unbound") : QString("keyboard");
    if (trigger.value("shortcut").toString() == shortcut && trigger.value("kind").toString() == kind)
        return true;
    trigger["shortcut"] = shortcut;
    trigger["kind"] = kind;
    return settings_.replace("trigger", trigger);
}
void Window::refreshTrigger() {
    if (!triggerState_ || !triggerLink_ || !bindShortcut_ || !testShortcut_)
        return;
    const bool editable = !controller_.active() && !busy_ && !meter_ && controller_.state() != State::Paused;
    const auto stored = settings_.group("trigger").value("shortcut").toString();
    if (trigger_.bound()) {
        triggerState_->setText(trigger_.dictationShortcut());
        triggerLink_->setText(trigger_.dictationShortcut() + " ›");
        bindShortcut_->setText(tr("Globale Taste ändern"));
    } else {
        triggerState_->setText(trigger_.pending() ? tr("Verbindung wird eingerichtet …")
                               : stored.isEmpty() ? tr("Noch nicht festgelegt")
                                                  : tr("%1 · nicht verbunden").arg(stored));
        triggerLink_->setText(tr("Taste festlegen"));
        bindShortcut_->setText(tr("Globale Taste festlegen"));
    }
    bindShortcut_->setEnabled(support_.shortcuts.supported && editable && !trigger_.pending() &&
                              !shortcutTestActive_ && !shortcutTestPressed_);
    testShortcut_->setEnabled(editable && trigger_.bound() && !shortcutTestActive_ && !shortcutTestPressed_);
    refreshOutput();
}
bool Window::setOption(const QString &group, const QString &key, const QJsonValue &value) {
    if (controller_.active() || busy_) {
        notify(tr("Änderungen während eines Diktats gesperrt."));
        return false;
    }
    auto data = settings_.group(group);
    data[key] = value;
    if (!settings_.replace(group, data)) {
        notify(settings_.error());
        return false;
    }
    return true;
}
SpeechOptions Window::options() const {
    SpeechOptions result;
    const auto speech = settings_.group("speech");
    for (const auto value : speech.value("languages").toArray())
        result.languages << value.toString();
    result.all = speech.value("languageMode").toString() == "auto";
    result.keepLoaded = speech.value("keepLoaded").toBool();
    const auto dict = settings_.group("dictionary");
    if (dict.value("enabled").toBool())
        result.prompt = dict.value("terms").toString().left(1024);
    return result;
}
QAudioDevice Window::device() const {
    const auto id = settings_.group("audio").value("deviceId").toString();
    if (id == "default")
        return QMediaDevices::defaultAudioInput();
    for (const auto &mic : QMediaDevices::audioInputs())
        if (QString::fromLatin1(mic.id().toBase64()) == id)
            return mic;
    return {};
}
void Window::begin(bool internal) {
    const bool ownTestField = internal || (isActiveWindow() && isVisible() && pages_->currentIndex() == 0);
    const auto target = ownTestField ? FocusSnapshot{} : focus_.snapshot();
    if (!ownTestField && target.kind == FocusKind::Protected) {
        notify(tr("Geschütztes Eingabefeld. Aufnahme verworfen."));
        return;
    }
    if (busy_ || controller_.active() || meter_ || outputTestActive_) {
        notify(tr("Beschäftigt."));
        return;
    }
    if (!ready_) {
        notify(tr("Aktiviere zuerst ein Sprachmodell."));
        return;
    }
    if (controller_.state() == State::Paused) {
        notify(tr("Diktat ist pausiert."));
        return;
    }
    if (controller_.held())
        return;
    jobUsesDirect_ = !ownTestField && usesDirect();
    jobDirectTarget_ = jobUsesDirect_ ? direct_.acquire() : DirectTarget{};
    if (jobDirectTarget_.kind == FocusKind::Protected) {
        notify(platform_.labels().protectedRecording);
        return;
    }
    internal_ = internal;
    outputToTestField_ = ownTestField;
    jobTarget_ = target;
    auto id = controller_.press();
    if (!id) {
        direct_.cancel(jobDirectTarget_);
        jobDirectTarget_ = {};
        return;
    }
    if (overlayPreview_.isActive()) {
        overlayPreview_.stop();
        overlay_.hide();
    }
    recentPeak_ = 0;
    timedOut_ = false;
    jobDictionary_ = settings_.group("dictionary");
    cancelled_ = std::make_shared<std::atomic_bool>(false);
    if (!capture_.start(device(), settings_.group("audio").value("maxSeconds").toInt()) ||
        !controller_.started(*id)) {
        cancel();
        notify(tr("Mikrofon konnte nicht geöffnet werden."));
        return;
    }
    elapsed_.start();
    clock_->setText("00:00");
    if (settings_.group("feedback").value("overlay").toBool())
        overlay_.record(recentPeak_, clock_->text());
    ticker_.start(40);
    deadline_.start(settings_.group("audio").value("maxSeconds").toInt() * 1000);
    wave_->recording(true);
    if (settings_.group("feedback").value("startSound").toBool())
        QApplication::beep();
    notify(tr("Aufnahme läuft · Loslassen zum Beenden."));
    refresh();
}
void Window::release(bool timedOut) {
    if (!(timedOut ? controller_.limit() : controller_.release())) {
        refresh();
        return;
    }
    const auto id = *controller_.active();
    deadline_.stop();
    ticker_.stop();
    wave_->recording(false);
    auto audio = capture_.stop();
    timedOut_ = timedOut;
    busy_ = true;
    const auto duration = elapsed_.elapsed();
    if (settings_.group("feedback").value("stopSound").toBool())
        QApplication::beep();
    const auto config = options();
    const auto cancellation = cancelled_;
    notify(tr("Transkribiere …"));
    if (settings_.group("feedback").value("overlay").toBool())
        overlay_.processing();
    refresh();
    QMetaObject::invokeMethod(engine_, [this, id, audio = std::move(audio), config, cancellation,
                                        duration]() mutable {
        auto result = engine_->transcribe(audio, config, cancellation);
        audio.bytes.fill('\0');
        QMetaObject::invokeMethod(this, [this, id, result = std::move(result), duration] {
            busy_ = false;
            overlay_.hide();
            if (!controller_.result(id)) {
                refresh();
                return;
            }
            if (!result.error.isEmpty())
                notify(result.error);
            else if (result.text.isEmpty())
                notify(tr("Keine Sprache erkannt."));
            else if (!outputToTestField_ && focus_.snapshot().kind == FocusKind::Protected) {
                notify(tr("Geschütztes Eingabefeld. Ergebnis verworfen."));
            } else {
                auto transformed = result;
                transformed.text = applyDictionary(result.text);
                lastLanguage_ = result.language;
                languageLabel_->setText(
                    tr("Sprache: %1 · %2 s").arg(result.language).arg(duration / 1000.0, 0, 'f', 1));
                if (outputToTestField_ && !timedOut_ && !result.uncertain) {
                    if (!test_->toPlainText().isEmpty() && test_->textCursor().atEnd() &&
                        !test_->toPlainText().back().isSpace())
                        test_->insertPlainText(" ");
                    test_->insertPlainText(transformed.text);
                    saveHistory(transformed);
                    notify(tr("Diktat im internen Testfeld übernommen."));
                } else {
                    const auto mode = settings_.group("output").value("mode").toString();
                    QString reason;

                    if (!outputToTestField_ && !timedOut_ && !result.uncertain && mode == "automatic") {
                        const auto delivery = jobUsesDirect_
                                                  ? attemptDirect(transformed.text, jobDirectTarget_)
                                                  : attemptPaste(transformed.text, jobTarget_);
                        if (delivery.result == CommitResult::Requested)
                            notify(tr("Einfügen angefordert. Bereit für das nächste Diktat."));
                        else {
                            if (delivery.result != CommitResult::Protected)
                                queuePreview(transformed.text);
                            notify(delivery.message);
                        }
                    } else if (!outputToTestField_ && !timedOut_ && !result.uncertain &&
                               mode == "clipboard" && jobTarget_.kind == FocusKind::Editable &&
                               focus_.unchanged(jobTarget_)) {
                        if (platform_.clipboard().copyForOutput(transformed.text))
                            notify(tr("Text kopiert. Bereit für das nächste Diktat."));
                        else
                            reason = tr("Zwischenablage nicht verfügbar. Text in Vorschau.");
                    } else
                        reason = result.uncertain ? tr("Sprache prüfen. Text zur Vorschau zurückgehalten.")
                                                  : tr("Text in Vorschau. Weitere Diktate bleiben möglich.");
                    if (!reason.isEmpty()) {
                        queuePreview(transformed.text);
                        notify(reason);
                    }
                }
            }
            direct_.cancel(jobDirectTarget_);
            jobDirectTarget_ = {};
            controller_.finish(id);
            refresh();
        });
    });
}
void Window::cancel() {
    overlayPreview_.stop();
    direct_.cancel(jobDirectTarget_);
    jobDirectTarget_ = {};
    direct_.cancel(outputTestDirectTarget_);
    outputTestDirectTarget_ = {};
    overlay_.hide();
    if (cancelled_)
        cancelled_->store(true);
    controller_.cancel();
    deadline_.stop();
    ticker_.stop();
    capture_.discard();
    wave_->recording(false);
    notify(tr("Diktat abgebrochen."));
    refresh();
}
void Window::togglePause() {
    if (controller_.state() == State::Paused) {
        controller_.resume(ready_);
        if (!headless_ && settings_.group("trigger").value("kind").toString() == "keyboard")
            trigger_.restore(settings_.group("trigger").value("shortcut").toString());
        else
            notify(tr("Fortgesetzt. Globale Taste bei Bedarf erneut freigeben."));
        if (!headless_ && settings_.group("output").value("mode").toString() == "automatic") {
            if (usesDirect()) {
                if (!direct_.authorize())
                    notify(platform_.labels().directUnavailable);
            } else if (usesPaste() && focus_.start())
                output_.authorize();
        }
    } else {
        cancel();
        shortcutTestActive_ = shortcutTestPressed_ = false;
        shortcutTestDeadline_.stop();
        outputTestActive_ = outputTestPressed_ = outputTestRequested_ = false;
        outputTestDeadline_.stop();
        trigger_.close();
        output_.close();
        direct_.close();
        focus_.invalidate();
        controller_.pause();
        notify(tr("Pausiert. Globale Belegung freigegeben."));
    }
    refresh();
}
void Window::chooseLanguages() {
    if (busy_ || controller_.active())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Diktatsprachen"));
    dialog.resize(390, 500);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(
        label(tr("Eine Sprache festlegen oder mehrere für die automatische Erkennung auswählen.")));
    auto *search = new QLineEdit;
    search->setPlaceholderText(tr("Sprache suchen"));
    layout->addWidget(search);
    auto *all = new QCheckBox(tr("Alle automatisch erkennen"));
    all->setChecked(options().all);
    layout->addWidget(all);
    auto *list = new QListWidget;
    const auto selected = options().languages;
    for (const auto &code : Engine::languages()) {
        auto *item = new QListWidgetItem(localeName(code), list);
        item->setData(Qt::UserRole, code);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(selected.contains(code) ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(list);
    list->setEnabled(!all->isChecked());
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Übernehmen"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Abbrechen"));
    layout->addWidget(buttons);
    auto validate = [&] {
        bool any = false;
        for (int i = 0; i < list->count(); ++i)
            any |= list->item(i)->checkState() == Qt::Checked;
        buttons->button(QDialogButtonBox::Ok)->setEnabled(any || all->isChecked());
        list->setEnabled(!all->isChecked());
    };
    connect(all, &QCheckBox::toggled, &dialog, validate);
    connect(list, &QListWidget::itemChanged, &dialog, validate);
    connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &text) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(text, Qt::CaseInsensitive));
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    validate();
    if (dialog.exec() != QDialog::Accepted)
        return;
    QJsonArray chosen;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked)
            chosen.append(list->item(i)->data(Qt::UserRole).toString());
    auto speech = settings_.group("speech");
    speech["languageMode"] = all->isChecked() ? "auto" : "selected";
    speech["languages"] = chosen;
    if (activeModel_.isEmpty()) {
        settings_.replace("speech", speech);
        refresh();
        return;
    }
    auto config = options();
    config.all = all->isChecked();
    config.languages.clear();
    for (const auto v : chosen)
        config.languages << v.toString();
    const auto path = Settings::modelDirectory() + "/" + activeModel_;
    busy_ = true;
    refresh();
    QMetaObject::invokeMethod(engine_, [this, path, config, speech] {
        auto error = engine_->activate(path, config);
        QMetaObject::invokeMethod(this, [this, error, speech] {
            busy_ = false;
            if (error.isEmpty()) {
                if (!settings_.replace("speech", speech))
                    notify(settings_.error());
                else
                    notify(tr("Sprachauswahl gespeichert."));
            } else
                notify(error);
            refresh();
        });
    });
}
void Window::refreshModels() {
    const auto candidate = models_->currentData().toString();
    QSignalBlocker a(models_), b(quickModels_);
    models_->clear();
    quickModels_->clear();
    quickModels_->addItem(tr("Modell auswählen"), QString());
    for (const auto &info :
         QDir(Settings::modelDirectory()).entryInfoList({"*.bin"}, QDir::Files | QDir::NoSymLinks)) {
        const auto id = info.fileName();
        if (!QRegularExpression("^[a-f0-9]{64}\\.bin$").match(id).hasMatch())
            continue;
        QString name = id.left(12);
        for (const auto &model : catalog())
            if (model.id() == id)
                name = model.name;
        const auto text = name + QString(" · %1 MB").arg(info.size() / 1000000);
        models_->addItem(text, id);
        quickModels_->addItem(text, id);
    }
    if (models_->count() == 0) {
        models_->addItem(tr("Keine Modelle installiert"), QString());
        quickModels_->setItemText(0, tr("Kein Modell installiert"));
    }
    quickModels_->setCurrentIndex(std::max(0, quickModels_->findData(activeModel_)));
    const auto selected = models_->findData(candidate.isEmpty() ? activeModel_ : candidate);
    if (selected >= 0)
        models_->setCurrentIndex(selected);
    refreshModelControls();
}
void Window::refreshModelControls() {
    if (!models_ || !activate_ || !quickModels_ || !recommendedDownload_ || !removeModel_)
        return;
    const bool editable = !controller_.active() && !busy_ && !meter_;
    const auto selected = models_->currentData().toString();
    const bool installed = !selected.isEmpty();
    models_->setEnabled(editable && installed);
    quickModels_->setEnabled(editable && quickModels_->count() > 1);
    activate_->setEnabled(editable && installed && (selected != activeModel_ || !ready_));
    removeModel_->setEnabled(editable && installed && selected != activeModel_);
    recommendedDownload_->setVisible(!installed);
    recommendedDownload_->setEnabled(editable && !downloader_.active());
    if (!installed) {
        modelHint_->setText(
            tr("Installiere zuerst ein Modell. Small ist der empfohlene Einstieg. Alternativ kannst du unten "
               "eine lokale Datei importieren oder ein anderes Modell herunterladen."));
    } else if (activeModel_.isEmpty() || !ready_) {
        modelHint_->setText(tr("Wähle ein installiertes Modell aus und klicke auf Aktivieren."));
    } else {
        const auto index = models_->findData(activeModel_);
        modelHint_->setText(
            tr("Aktiv: %1").arg(index >= 0 ? models_->itemText(index) : activeModel_.left(12)));
    }
}
void Window::downloadModel(const CatalogModel &model) {
    if (downloader_.active()) {
        notify(tr("Ein Modelldownload läuft bereits."));
        return;
    }
    const auto directory = Settings::modelDirectory();
    const auto description = tr("%1 (%2 MB) herunterladen?\nQuelle: Hugging Face\nZiel: %3")
                                 .arg(model.name)
                                 .arg(model.bytes / 1000000)
                                 .arg(directory);
    if (QMessageBox::question(this, tr("Modelldownload"), description) == QMessageBox::Yes) {
        downloader_.start(model, directory);
        if (downloader_.active())
            notify(tr("%1 wird heruntergeladen. Fortschritt unter Weitere Modelle.").arg(model.name));
        refresh();
    }
}
void Window::activateModel(const QString &id) {
    if (id.isEmpty()) {
        notify(tr("Installiere zuerst ein Modell."));
        return;
    }
    if (busy_ || controller_.active() || !QRegularExpression("^[a-f0-9]{64}\\.bin$").match(id).hasMatch())
        return;
    const auto path = Settings::modelDirectory() + "/" + id;
    const auto config = options();
    const auto previous = activeModel_;
    busy_ = true;
    notify(tr("Modell wird geprüft und geladen …"));
    refresh();
    QMetaObject::invokeMethod(engine_, [this, id, path, config, previous] {
        auto error = engine_->activate(path, config);
        QMetaObject::invokeMethod(this, [this, id, error, previous, config] {
            if (error.isEmpty()) {
                auto speech = settings_.group("speech");
                speech["activeModelId"] = id;
                if (settings_.replace("speech", speech)) {
                    activeModel_ = id;
                    ready_ = true;
                    notify(tr("Modell aktiviert."));
                } else {
                    ready_ = false;
                    notify(settings_.error());
                }
            } else
                notify(error);
            busy_ = false;
            controller_.configure(ready_);
            if (!ready_ && !headless_ && isHidden() && support_.synchronousShortcut)
                showNormal();
            refreshModels();
            refresh();
        });
    });
}
void Window::importModel() {
    if (busy_ || controller_.active())
        return;
    const auto source = QFileDialog::getOpenFileName(this, tr("Whisper-Modell importieren"), {},
                                                     tr("Whisper-Modell (*.bin)"));
    if (source.isEmpty())
        return;
    const auto config = options();
    const auto directory = Settings::modelDirectory();
    busy_ = true;
    notify(tr("Modelldatei wird kopiert und geprüft …"));
    refresh();
    QMetaObject::invokeMethod(engine_, [this, source, directory, config] {
        QString error;
        auto id = engine_->importModel(source, directory, config, error);
        QMetaObject::invokeMethod(this, [this, id, error] {
            busy_ = false;
            refreshModels();
            notify(error.isEmpty() ? tr("Modell importiert. Zum Aktivieren auswählen.") : error);
            if (!id.isEmpty())
                models_->setCurrentIndex(models_->findData(id));
            refresh();
        });
    });
}
bool Window::usesPaste() const {
    return support_.paste.supported && settings_.group("output").value("adapter").toString() == output_.id();
}
bool Window::usesDirect() const {
    return support_.direct.supported && settings_.group("output").value("adapter").toString() == direct_.id();
}
bool Window::outputAuthorized() const {
    return usesDirect() ? direct_.authorized() : usesPaste() && output_.authorized();
}
bool Window::prepareFocus() {
    if (!focus_.start()) {
        notify(tr("Fokusprüfung nicht verfügbar. Verwende Kopieren."));
        return false;
    }
    if (focus_.accessibility() == AccessibilityStatus::Disabled) {
        const auto answer = QMessageBox::question(
            this, tr("Barrierefreiheit für die Textausgabe"),
            tr("Die Desktop-Barrierefreiheit ist deaktiviert. Sie ermöglicht die Prüfung des fokussierten "
               "Eingabefelds. Soll die Einstellung für deinen Benutzer aktiviert werden? Andere Programme "
               "können dann ebenfalls zugängliche UI-Informationen abrufen."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes || !focus_.enableAccessibility()) {
            notify(tr("Desktop-Barrierefreiheit nicht aktiviert. Vorschau bleibt verfügbar."));
            return false;
        }
    }
    return true;
}
Window::Delivery Window::attemptPaste(const QString &text, const FocusSnapshot &target) {
    if (!usesPaste() || !output_.authorized())
        return {CommitResult::Rejected, tr("Tastatursimulation nicht freigegeben. Text in Vorschau.")};
    if (target.kind != FocusKind::Editable)
        return {CommitResult::Rejected,
                tr("Kein editierbares Eingabefeld beim Start erkannt. Text in Vorschau.")};
    if (!focus_.unchanged(target))
        return {CommitResult::Rejected,
                tr("Eingabefokus hat sich geändert oder ist nicht mehr verfügbar. Text in Vorschau.")};
    if (QGuiApplication::queryKeyboardModifiers() != Qt::NoModifier)
        return {CommitResult::Rejected, tr("Modifikatortaste noch gedrückt. Text in Vorschau.")};
    if (!platform_.clipboard().copyForOutput(text) || !focus_.unchanged(target) ||
        QGuiApplication::queryKeyboardModifiers() != Qt::NoModifier)
        return {CommitResult::Rejected, tr("Zwischenablage oder Fokus unklar. Kein Einfügen ausgelöst.")};
    if (!output_.requestPaste())
        return {CommitResult::Rejected,
                tr("Einfügeanforderung unklar. Prüfe das Zielfeld vor einer manuellen Wiederholung.")};
    return {CommitResult::Requested, {}};
}
Window::Delivery Window::attemptDirect(const QString &text, const DirectTarget &target) {
    if (!direct_.authorized())
        return {CommitResult::Rejected, platform_.labels().directDenied};
    if (target.kind == FocusKind::Protected)
        return {CommitResult::Protected, platform_.labels().directProtected};
    if (target.kind != FocusKind::Editable)
        return {CommitResult::Rejected,
                target.reason.isEmpty() ? platform_.labels().directNoTarget : target.reason};
    const auto result = direct_.commit(target, text);
    if (result == CommitResult::Protected) {
        return {CommitResult::Protected, platform_.labels().directProtected};
    }
    if (result != CommitResult::Requested)
        return {CommitResult::Rejected, platform_.labels().directUnconfirmed};
    return {CommitResult::Requested, {}};
}
void Window::confirmOutput() {
    if (pending_.isEmpty() || busy_ || controller_.active() || outputTestActive_ || outputTestPressed_)
        return;
    const auto target = focus_.snapshot();
    const auto directTarget = usesDirect() ? direct_.acquire() : DirectTarget{};
    if (target.kind == FocusKind::Protected || directTarget.kind == FocusKind::Protected) {
        direct_.cancel(directTarget);
        pending_.clear();
        updatePending();
        notify(tr("Geschütztes Ziel. Ergebnis verworfen."));
        return;
    }
    const auto delivery =
        usesDirect() ? attemptDirect(pending_, directTarget) : attemptPaste(pending_, target);
    direct_.cancel(directTarget);
    if (delivery.result != CommitResult::Requested) {
        if (delivery.result == CommitResult::Protected) {
            pending_.clear();
            updatePending();
        }
        notify(delivery.message);
        return;
    }
    pending_.clear();
    updatePending();
    notify(tr("Einfügen angefordert. Übernahme im Zielfeld prüfen."));
}
void Window::queuePreview(const QString &text) {
    if (text.isEmpty())
        return;
    if (pending_.isEmpty()) {
        pending_ = text;
        expiry_.start(300000);
    } else
        pending_ += "\n" + text;
    updatePending();
}
void Window::updatePending() {
    if (pendingFrame_)
        pendingFrame_->setVisible(!pending_.isEmpty());
    pendingText_->setPlainText(pending_);
    copyPending_->setEnabled(!pending_.isEmpty());
    discardPending_->setEnabled(!pending_.isEmpty());
    if (pending_.isEmpty())
        expiry_.stop();
    if (hold_)
        refresh();
}
void Window::refreshOutput() {
    if (!outputMode_ || !enableAutomatic_ || !prepareOutputTest_)
        return;
    QSignalBlocker blocker(outputMode_);
    const auto mode = settings_.group("output").value("mode").toString();
    const bool unknown = !usesDirect() && !usesPaste();
    outputMode_->setCurrentIndex(unknown && mode == "automatic" ? 0
                                                                : std::max(0, outputMode_->findData(mode)));
    const bool editable = !busy_ && !controller_.active() && !meter_ && controller_.state() != State::Paused;
    outputMode_->setEnabled(editable && !outputTestActive_);
    if (outputAdapterLabel_)
        outputAdapterLabel_->setText(
            unknown ? tr("Vorschau")
            : usesDirect()
                ? (direct_.authorized() ? platform_.labels().directActive : platform_.labels().directInactive)
                : (output_.authorized() ? platform_.labels().pasteActive : platform_.labels().pasteInactive));
    prepareOutputTest_->setEnabled(editable && outputAuthorized() && trigger_.bound() && !outputTestActive_ &&
                                   !outputTestPressed_);
    enableAutomatic_->setEnabled(editable && outputAuthorized() && outputTestRequested_);
}
QString Window::applyDictionary(const QString &text) const {
    return jobDictionary_.value("enabled").toBool()
               ? replaceWords(text, jobDictionary_.value("replacements").toArray())
               : text;
}
void Window::refreshHistory() {
    const auto config = settings_.group("history");
    if (!history_.isOpen()) {
        const auto path =
            QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/history.sqlite";
        if (!config.value("enabled").toBool() && !QFile::exists(path))
            return;
        history_ = QSqlDatabase::addDatabase("QSQLITE", "history");
        history_.setDatabaseName(path);
        if (!history_.open()) {
            notify(tr("Verlauf konnte nicht geöffnet werden."));
            return;
        }
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QSqlQuery(history_).exec(
            "CREATE TABLE IF NOT EXISTS diktat (id INTEGER PRIMARY KEY, created TEXT NOT NULL, text TEXT NOT "
            "NULL, language TEXT NOT NULL, model TEXT NOT NULL)");
    }
    QSqlQuery prune(history_);
    prune.prepare("DELETE FROM diktat WHERE created < ?");
    prune.addBindValue(QDateTime::currentDateTimeUtc()
                           .addDays(-std::clamp(config.value("retentionDays").toInt(7), 1, 30))
                           .toString(Qt::ISODate));
    prune.exec();
    historyList_->clear();
    QSqlQuery query("SELECT id, created, text, language FROM diktat ORDER BY id DESC", history_);
    while (query.next()) {
        auto *item = new QListWidgetItem(query.value(1).toString() + " · " + query.value(3).toString() +
                                             "\n" + query.value(2).toString(),
                                         historyList_);
        item->setData(Qt::UserRole, query.value(0));
        item->setData(Qt::UserRole + 1, query.value(2));
    }
}
void Window::saveHistory(const SpeechResult &result) {
    if (!settings_.group("history").value("enabled").toBool())
        return;
    refreshHistory();
    if (!history_.isOpen())
        return;
    QSqlQuery query(history_);
    query.prepare("INSERT INTO diktat(created,text,language,model) VALUES(?,?,?,?)");
    query.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    query.addBindValue(result.text);
    query.addBindValue(result.language);
    query.addBindValue(activeModel_);
    if (!query.exec())
        notify(tr("Verlauf konnte nicht gespeichert werden."));
    refreshHistory();
}
void Window::changeEvent(QEvent *event) {
    QMainWindow::changeEvent(event);
    if (event->type() != QEvent::WindowStateChange || !isMinimized() || !support_.minimizeToTray)
        return;
    // Finish the native minimize transition before hiding the taskbar window.
    QTimer::singleShot(0, this, [this] {
        if (isMinimized() && tray_.isVisible() && QSystemTrayIcon::isSystemTrayAvailable() &&
            settings_.group("app").value("minimizeToTray").toBool())
            hide();
    });
}
void Window::closeEvent(QCloseEvent *event) {
    if (!quitting_ && tray_.isVisible() && QSystemTrayIcon::isSystemTrayAvailable() &&
        settings_.group("app").value("closeToTray").toBool()) {
        hide();
        event->ignore();
    } else {
        cancel();
        qApp->quit();
        event->accept();
    }
}
void Window::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        cancel();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}
} // namespace ptd
