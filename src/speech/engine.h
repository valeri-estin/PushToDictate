#pragma once
#include "audio/capture.h"
#include <QObject>
#include <QStringList>
#include <atomic>
#include <memory>
struct whisper_context;
namespace ptd {
struct SpeechOptions {
    QStringList languages;
    bool all = false;
    bool keepLoaded = true;
    QString prompt;
};
struct SpeechResult {
    QString text, language, error;
    bool uncertain = false;
};
class Engine : public QObject {
    Q_OBJECT
  public:
    Engine();
    ~Engine() override;
    QString activate(const QString &path, const SpeechOptions &options);
    QString importModel(const QString &source, const QString &directory, const SpeechOptions &options,
                        QString &error);
    SpeechResult transcribe(const AudioData &data, const SpeechOptions &options,
                            const std::shared_ptr<std::atomic_bool> &cancelled);
    static QStringList languages();
    static bool probeModel(const QString &path);

  private:
    whisper_context *context_ = nullptr;
    QString path_;
    bool load(const QString &path, const SpeechOptions &options, QString &error);
};
} // namespace ptd
