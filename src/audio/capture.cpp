#include "capture.h"
#include <QIODevice>
#include <algorithm>
#include <cmath>
#include <samplerate.h>
#include <stdexcept>
#include <utility>
namespace ptd {
bool Capture::start(const QAudioDevice &device, int maxSeconds) {
    discard();
    if (device.isNull())
        return false;
    QAudioFormat requested;
    requested.setChannelCount(1);
    requested.setSampleRate(16000);
    requested.setSampleFormat(QAudioFormat::Float);
    data_.format = device.isFormatSupported(requested) ? requested : device.preferredFormat();
    if (!data_.format.isValid())
        return false;
    maximum_ =
        qsizetype(data_.format.bytesPerFrame()) * data_.format.sampleRate() * std::clamp(maxSeconds, 10, 600);
    if (maximum_ <= 0 || maximum_ > 512 * 1024 * 1024)
        return false;
    source_ = new QAudioSource(device, data_.format, this);
    stream_ = source_->start();
    if (!stream_ || source_->error() != QAudio::NoError) {
        discard();
        return false;
    }
    connect(stream_, &QIODevice::readyRead, this, &Capture::read);
    connect(source_, &QAudioSource::stateChanged, this, [this](QAudio::State state) {
        if (source_ && state == QAudio::StoppedState && source_->error() != QAudio::NoError)
            emit failed();
    });
    return true;
}
void Capture::read() {
    if (!stream_)
        return;
    const auto bytes = stream_->readAll();
    if (bytes.size() >= maximum_ - data_.bytes.size()) {
        data_.bytes.append(bytes.constData(), maximum_ - data_.bytes.size());
        const auto generation = generation_;
        QMetaObject::invokeMethod(
            this,
            [this, generation] {
                if (generation == generation_)
                    emit limitReached();
            },
            Qt::QueuedConnection);
        return;
    }
    data_.bytes.append(bytes);
    float level = 0;
    const auto stride = data_.format.bytesPerSample();
    if (stride > 0)
        for (qsizetype i = 0; i + stride <= bytes.size(); i += stride)
            level = std::max(level, std::abs(data_.format.normalizedSampleValue(bytes.constData() + i)));
    emit peak(std::clamp(level, 0.0f, 1.0f));
}
AudioData Capture::stop() {
    if (stream_)
        read();
    ++generation_;
    auto *stopped = source_;
    source_ = nullptr;
    stream_ = nullptr;
    if (stopped) {
        stopped->disconnect(this);
        stopped->stop();
        stopped->deleteLater();
    }
    return std::exchange(data_, {});
}
void Capture::discard() {
    ++generation_;
    auto *stopped = source_;
    source_ = nullptr;
    stream_ = nullptr;
    if (stopped) {
        stopped->disconnect(this);
        stopped->stop();
        stopped->deleteLater();
    }
    data_.bytes.fill('\0');
    data_ = {};
}
std::vector<float> Capture::convert(const AudioData &data) {
    const int frame = data.format.bytesPerFrame(), channels = data.format.channelCount(),
              stride = data.format.bytesPerSample();
    if (frame <= 0 || channels <= 0 || stride <= 0 || data.format.sampleRate() <= 0)
        return {};
    std::vector<float> mono(data.bytes.size() / frame);
    for (size_t i = 0; i < mono.size(); ++i) {
        float mixed = 0;
        for (int c = 0; c < channels; ++c) {
            float value = data.format.normalizedSampleValue(data.bytes.constData() + i * frame + c * stride);
            mixed += std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0.0f;
        }
        mono[i] = mixed / channels;
    }
    if (data.format.sampleRate() == 16000 || mono.empty())
        return mono;
    const double ratio = 16000.0 / data.format.sampleRate();
    std::vector<float> output(static_cast<size_t>(std::ceil(mono.size() * ratio)) + 256);
    SRC_DATA conversion{};
    conversion.data_in = mono.data();
    conversion.data_out = output.data();
    conversion.input_frames = mono.size();
    conversion.output_frames = output.size();
    conversion.src_ratio = ratio;
    conversion.end_of_input = 1;
    if (src_simple(&conversion, SRC_SINC_MEDIUM_QUALITY, 1) != 0 ||
        conversion.input_frames_used != conversion.input_frames)
        throw std::runtime_error("resampling failed");
    output.resize(conversion.output_frames_gen);
    return output;
}
} // namespace ptd
