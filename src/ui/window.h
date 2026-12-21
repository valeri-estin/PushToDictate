#pragma once
#include "audio/capture.h"
#include "controller.h"
#include "models/catalog.h"
#include "platform/interfaces/desktop.h"
#include "speech/engine.h"
#include "storage/settings.h"
#include <QElapsedTimer>
#include <QJsonArray>
#include <QMainWindow>
#include <QSqlDatabase>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>
class QLabel;
class QPushButton;
class QTextEdit;
class QComboBox;
class QStackedWidget;
class QProgressBar;
class QListWidget;
class QCheckBox;
class QFrame;
namespace ptd {
class Wave;
class Window : public QMainWindow {
    Q_OBJECT
  public:
    explicit Window(IPlatformServices &platform, bool headless = false, QWidget *parent = nullptr);
    ~Window() override;
    bool startHiddenAtLogin() const;

  protected:
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

  private:
    void setupUi();
    void setupTray();
    void manageTypingApps();
    void notify(const QString &text);
    void refresh();
    void begin(bool internal);
    void release(bool timedOut = false);
    void cancel();
    void togglePause();
    void chooseLanguages();
    void activateModel(const QString &id);
    void importModel();
    void refreshModels();
    void refreshModelControls();
    void downloadModel(const CatalogModel &model);
    void refreshHistory();
    void saveHistory(const SpeechResult &result);
    QString applyDictionary(const QString &text) const;
    SpeechOptions options() const;
    QAudioDevice device() const;
    void updatePending();
    Q_SLOT void queuePreview(const QString &text);
    bool prepareFocus();
    bool usesPaste() const;
    bool usesDirect() const;
    bool outputAuthorized() const;
    struct Delivery {
        CommitResult result;
        QString message;
    };
    Delivery attemptPaste(const QString &text, const FocusSnapshot &target);
    Delivery attemptDirect(const QString &text, const DirectTarget &target);
    void refreshOutput();
    void restoreDirectAtStartup(int retries);
    void confirmOutput();
    void refreshTrigger();
    bool saveShortcut(const QString &shortcut);
    bool setOption(const QString &group, const QString &key, const QJsonValue &value);
    Settings settings_;
    Controller controller_;
    Capture capture_;
    IPlatformServices &platform_;
    const PlatformCapabilities support_;
    ITrigger &trigger_;
    IFocusGuard &focus_;
    IPasteOutput &output_;
    IDirectOutput &direct_;
    IOverlay &overlay_;
    Downloader downloader_;
    QThread worker_;
    Engine *engine_ = nullptr;
    QTimer ticker_, deadline_, overlayPreview_, expiry_, meterDeadline_, shortcutTestDeadline_,
        outputTestDeadline_;
    QElapsedTimer elapsed_;
    QSystemTrayIcon tray_;
    float recentPeak_ = 0;
    bool shortcutTestActive_ = false, shortcutTestPressed_ = false;
    bool outputTestActive_ = false, outputTestPressed_ = false, outputTestRequested_ = false;
    bool outputToTestField_ = false;
    FocusSnapshot jobTarget_, outputTestTarget_;
    DirectTarget jobDirectTarget_, outputTestDirectTarget_;
    bool jobUsesDirect_ = false, testUsesDirect_ = false;
    QSqlDatabase history_;
    bool headless_ = false, shortcutsAvailable_ = false;
    bool busy_ = false, ready_ = false, internal_ = false, timedOut_ = false, meter_ = false,
         quitting_ = false;
    QString activeModel_, pending_, lastLanguage_;
    QJsonObject jobDictionary_;
    std::shared_ptr<std::atomic_bool> cancelled_;
    QLabel *status_ = nullptr, *message_ = nullptr, *clock_ = nullptr, *diagnostics_ = nullptr,
           *languageLabel_ = nullptr, *modelHint_ = nullptr, *triggerState_ = nullptr,
           *shortcutTestState_ = nullptr, *outputAdapterLabel_ = nullptr;
    QPushButton *hold_ = nullptr, *pause_ = nullptr, *languages_ = nullptr, *modelLanguages_ = nullptr,
                *copyPending_ = nullptr, *discardPending_ = nullptr, *activate_ = nullptr, *import_ = nullptr,
                *recommendedDownload_ = nullptr, *removeModel_ = nullptr, *triggerLink_ = nullptr,
                *bindShortcut_ = nullptr, *testShortcut_ = nullptr, *enableAutomatic_ = nullptr,
                *prepareOutputTest_ = nullptr;
    QTextEdit *test_ = nullptr, *pendingText_ = nullptr;
    QFrame *pendingFrame_ = nullptr;
    QStackedWidget *pages_ = nullptr;
    QComboBox *models_ = nullptr, *quickModels_ = nullptr, *microphones_ = nullptr, *outputMode_ = nullptr;
    QProgressBar *meterBar_ = nullptr;
    QListWidget *historyList_ = nullptr;
    Wave *wave_ = nullptr;
};
} // namespace ptd
