#include "audio/capture.h"
#include "storage/settings.h"
#include "text/rules.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <cmath>
#include <cstring>
#include <iostream>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            std::cerr << __LINE__ << ": " << #x << '\n';                                                     \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (false)
int main(int argc, char **argv) {
    QTemporaryDir directory;
    CHECK(directory.isValid());
    qputenv("XDG_CONFIG_HOME", directory.path().toUtf8());
    QCoreApplication app(argc, argv);
    app.setOrganizationName("PTD-Test");
    app.setApplicationName("Settings");
#ifdef Q_OS_WIN
    // Windows ignores XDG_CONFIG_HOME. Never reuse settings across test runs.
    app.setApplicationName(app.applicationName() + QUuid::createUuid().toString(QUuid::Id128));
#endif
    ptd::Settings settings;
    CHECK(settings.group("speech").value("languageMode").toString() == "selected");
    CHECK(settings.group("audio").value("maxSeconds").toInt() == 120);
    CHECK(settings.replace("audio", QJsonObject{{"deviceId", "default"}, {"maxSeconds", 60}}));
    ptd::Settings restored;
    CHECK(restored.group("audio").value("maxSeconds").toInt() == 60);
    QFile config(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.json");
    CHECK(config.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(config.write("{\"schemaVersion\":99}") > 0);
    config.close();
    ptd::Settings future;
    CHECK(!future.error().isEmpty());
    CHECK(!future.save());
    for (int rate : {44100, 48000}) {
        ptd::AudioData data;
        data.format.setSampleRate(rate);
        data.format.setChannelCount(2);
        data.format.setSampleFormat(QAudioFormat::Int16);
        data.bytes.resize(rate * 4);
        for (int i = 0; i < rate; ++i) {
            qint16 samples[2] = {1000, 1000};
            std::memcpy(data.bytes.data() + i * 4, samples, 4);
        }
        auto pcm = ptd::Capture::convert(data);
        CHECK(std::abs(static_cast<int>(pcm.size()) - 16000) <= 1);
        CHECK(std::isfinite(pcm.at(1000)));
        CHECK(std::abs(pcm.at(1000) - 1000.f / 32768.f) < .001f);
    }
    const QJsonArray rules{QJsonObject{{"from", "Secure Go"}, {"to", "SecuryGo"}},
                           QJsonObject{{"from", "Go"}, {"to", "Weiter"}},
                           QJsonObject{{"from", "SecuryGo"}, {"to", "replaced"}},
                           QJsonObject{{"from", "Ärger"}, {"to", "Freude"}, {"caseSensitive", true}}};
    CHECK(ptd::validRules(rules));
    CHECK(ptd::replaceWords(QString::fromUtf8("Secure Go, Go, Google, Ärger, ärger"), rules) ==
          QString::fromUtf8("SecuryGo, Weiter, Google, Freude, ärger"));
    CHECK(!ptd::validRules(
        QJsonArray{QJsonObject{{"from", "Go"}, {"to", "x"}}, QJsonObject{{"from", "go"}, {"to", "y"}}}));
    std::cout << "Native settings and resampling tests passed\n";
}
