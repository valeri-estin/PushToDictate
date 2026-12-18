#include "engine.h"
#include "language.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QStorageInfo>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <whisper.h>
namespace ptd {
namespace {
int threads() {
    return std::clamp(QThread::idealThreadCount() / 2, 1, 8);
}
bool compatible(whisper_context *context, const SpeechOptions &options) {
    return whisper_is_multilingual(context) || (!options.all && options.languages == QStringList{"en"});
}
} // namespace
Engine::Engine() {
    whisper_log_set([](ggml_log_level, const char *, void *) {}, nullptr);
}
Engine::~Engine() {
    if (context_)
        whisper_free(context_);
}
QStringList Engine::languages() {
    QStringList result;
    for (int i = 0; i <= whisper_lang_max_id(); ++i)
        if (const auto *code = whisper_lang_str(i))
            result.append(QString::fromLatin1(code));
    return result;
}
bool Engine::probeModel(const QString &path) {
    auto params = whisper_context_default_params();
    params.use_gpu = false;
    auto *candidate = whisper_init_from_file_with_params(QFile::encodeName(path).constData(), params);
    if (!candidate)
        return false;
    std::vector<float> silence(16000, 0.0f);
    auto probe = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    probe.n_threads = threads();
    probe.language = "en";
    probe.no_context = true;
    probe.print_progress = false;
    probe.print_realtime = false;
    probe.print_timestamps = false;
    probe.print_special = false;
    const bool success = whisper_full(candidate, probe, silence.data(), silence.size()) == 0;
    whisper_free(candidate);
    return success;
}
bool Engine::load(const QString &path, const SpeechOptions &options, QString &error) {
    const auto supported = languages();
    if ((!options.all && options.languages.isEmpty()) ||
        std::any_of(options.languages.begin(), options.languages.end(),
                    [&supported](const auto &code) { return !supported.contains(code); })) {
        error = tr("Ungültige Sprachauswahl.");
        return false;
    }

    if (context_ && path == path_) {
        if (compatible(context_, options))
            return true;
        error = tr("Modell und Sprache sind inkompatibel.");
        return false;
    }
    QFileInfo info(path);
    QFile model(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!info.isFile() || info.isSymLink() || !model.open(QIODevice::ReadOnly) || !hash.addData(&model) ||
        QString::fromLatin1(hash.result().toHex()) != info.completeBaseName()) {
        error = tr("Modelldatei oder Integrität ungültig.");
        return false;
    }
    model.close();
    auto params = whisper_context_default_params();
    params.use_gpu = false;
    auto *candidate = whisper_init_from_file_with_params(QFile::encodeName(path).constData(), params);
    if (!candidate) {
        error = tr("Modell konnte nicht geladen werden.");
        return false;
    }
    if (!compatible(candidate, options)) {
        whisper_free(candidate);
        error = tr("Mehrsprachiges Modell erforderlich.");
        return false;
    }
    std::vector<float> silence(16000, 0.0f);
    auto probe = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    probe.n_threads = threads();
    probe.language = "en";
    probe.no_context = true;
    probe.print_progress = false;
    probe.print_realtime = false;
    probe.print_timestamps = false;
    probe.print_special = false;
    if (whisper_full(candidate, probe, silence.data(), silence.size()) != 0) {
        whisper_free(candidate);
        error = tr("Modelltest fehlgeschlagen.");
        return false;
    }
    if (context_)
        whisper_free(context_);
    context_ = candidate;
    path_ = path;
    return true;
}
QString Engine::activate(const QString &path, const SpeechOptions &options) {
    QString error;
    if (!load(path, options, error))
        return error;
    if (!options.keepLoaded) {
        whisper_free(context_);
        context_ = nullptr;
    }
    return {};
}
QString Engine::importModel(const QString &source, const QString &directory, const SpeechOptions &options,
                            QString &error) {
    QFileInfo info(source);
    if (!info.isFile() || info.isSymLink() || info.size() <= 0 || info.size() > 8LL * 1024 * 1024 * 1024) {
        error = tr("Ungültige Modelldatei.");
        return {};
    }
    if (QStorageInfo(directory).bytesAvailable() < info.size()) {
        error = tr("Nicht genügend Speicherplatz.");
        return {};
    }
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) {
        error = input.errorString();
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&input) || !input.seek(0)) {
        error = tr("Prüfsumme konnte nicht berechnet werden.");
        return {};
    }
    const QString name = QString::fromLatin1(hash.result().toHex()) + ".bin";
    const QString target = directory + "/" + name;
    if (QFile::exists(target)) {
        QFile existing(target);
        QCryptographicHash check(QCryptographicHash::Sha256);
        if (!QFileInfo(target).isSymLink() && existing.open(QIODevice::ReadOnly) &&
            check.addData(&existing) && check.result() == hash.result())
            return name;
        error = tr("Vorhandene Modelldatei beschädigt.");
        return {};
    }
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return {};
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    QCryptographicHash copied(QCryptographicHash::Sha256);
    while (!input.atEnd()) {
        auto chunk = input.read(1024 * 1024);
        if (chunk.isEmpty() || file.write(chunk) != chunk.size()) {
            error = tr("Modellimport fehlgeschlagen.");
            return {};
        }
        copied.addData(chunk);
    }
    if (copied.result() != hash.result() || !file.commit()) {
        error = tr("Modelldatei wurde beim Import verändert.");
        return {};
    }
    // A malformed imported model must not crash the desktop process.
    QProcess probe;
    probe.setProgram(QCoreApplication::applicationFilePath());
    probe.setArguments({"--probe-model", target});
    probe.setStandardOutputFile(QProcess::nullDevice());
    probe.setStandardErrorFile(QProcess::nullDevice());
    probe.start();
    if (!probe.waitForStarted(5000) || !probe.waitForFinished(180000) ||
        probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0) {
        if (probe.state() != QProcess::NotRunning) {
            probe.kill();
            probe.waitForFinished();
        }
        QFile::remove(target);
        error = tr("Modellprüfung fehlgeschlagen.");
        return {};
    }
    return name;
}
SpeechResult Engine::transcribe(const AudioData &data, const SpeechOptions &options,
                                const std::shared_ptr<std::atomic_bool> &cancelled) {
    SpeechResult result;
    auto release = [this, &options] {
        if (!options.keepLoaded && context_) {
            whisper_free(context_);
            context_ = nullptr;
        }
    };
    struct Cleanup {
        decltype(release) &fn;
        ~Cleanup() {
            fn();
        }
    } cleanup{release};
    std::vector<float> pcm;
    try {
        pcm = Capture::convert(data);
    } catch (...) {
        result.error = tr("Audio-Konvertierung fehlgeschlagen.");
        return result;
    }
    if (cancelled->load() || pcm.size() < 2400)
        return result;
    // Conservative silence prefilter. Do not remove low-volume short utterances.
    float peak = 0;
    for (float value : pcm)
        peak = std::max(peak, std::abs(value));
    if (peak < 0.0005f)
        return result;
    if (path_.isEmpty() || !load(path_, options, result.error)) {
        if (result.error.isEmpty())
            result.error = tr("Modell erforderlich.");
        return result;
    }
    if (cancelled->load())
        return result;
    std::vector<std::string> selected;
    for (const auto &code : options.languages)
        selected.push_back(code.toStdString());
    std::map<std::string, float> probabilities;
    if (options.all || selected.size() > 1) {
        std::vector<float> scores(whisper_lang_max_id() + 1);
        if (whisper_pcm_to_mel(context_, pcm.data(), pcm.size(), threads()) != 0 ||
            whisper_lang_auto_detect(context_, 0, threads(), scores.data()) < 0) {
            result.error = tr("Spracherkennung fehlgeschlagen.");
            return result;
        }
        for (int i = 0; i < static_cast<int>(scores.size()); ++i)
            if (const auto *code = whisper_lang_str(i))
                probabilities[code] = scores[i];
    }
    auto choice = chooseLanguage(selected, options.all, probabilities, pcm.size() / 16000.0);
    if (choice.code.empty()) {
        result.error = tr("Sprache konnte nicht bestimmt werden.");
        return result;
    }
    if (cancelled->load())
        return result;
    const auto prompt = options.prompt.toUtf8();
    auto params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    params.language = choice.code.c_str();
    params.translate = false;
    params.no_context = true;
    params.n_threads = threads();
    params.print_progress = false;
    params.print_realtime = false;
    params.print_special = false;
    params.print_timestamps = false;
    params.initial_prompt = prompt.isEmpty() ? nullptr : prompt.constData();
    params.abort_callback = [](void *pointer) { return static_cast<std::atomic_bool *>(pointer)->load(); };
    params.abort_callback_user_data = cancelled.get();
    const auto status = whisper_full(context_, params, pcm.data(), pcm.size());
    std::fill(pcm.begin(), pcm.end(), 0.0f);
    if (cancelled->load())
        return {};
    if (status != 0) {
        result.error = tr("Transkription fehlgeschlagen.");
        return result;
    }
    for (int i = 0; i < whisper_full_n_segments(context_); ++i) {
        if (whisper_full_get_segment_no_speech_prob(context_, i) < 0.6f)
            result.text += QString::fromUtf8(whisper_full_get_segment_text(context_, i));
    }
    result.text = result.text.trimmed();
    result.language = QString::fromStdString(choice.code);
    result.uncertain = choice.uncertain;
    return result;
}
} // namespace ptd
