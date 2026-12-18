#pragma once
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QByteArray>
#include <QObject>
#include <vector>
namespace ptd {
struct AudioData {
    QByteArray bytes;
    QAudioFormat format;
};
class Capture : public QObject {
    Q_OBJECT
  public:
    explicit Capture(QObject *parent = nullptr) : QObject(parent) {}
    bool start(const QAudioDevice &device, int maxSeconds);
    AudioData stop();
    void discard();
    static std::vector<float> convert(const AudioData &data);
  signals:
    void peak(float value);
    void failed();
    void limitReached();

  private:
    void read();
    QAudioSource *source_ = nullptr;
    QIODevice *stream_ = nullptr;
    AudioData data_;
    qsizetype maximum_ = 0;
    quint64 generation_ = 0;
};
} // namespace ptd
