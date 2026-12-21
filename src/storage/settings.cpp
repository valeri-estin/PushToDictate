#include "settings.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
namespace ptd {
QJsonObject Settings::defaults() {
    return {
        {"schemaVersion", 2},
        {"app", QJsonObject{{"interfaceLanguage", "en"},
                            {"autostart", false},
                            {"startHidden", false},
                            {"minimizeToTray", false},
                            {"closeToTray", true}}},
        {"trigger", QJsonObject{{"kind", "unbound"},
                                {"deviceId", QJsonValue::Null},
                                {"codes", QJsonArray{}},
                                {"shortcut", QString()},
                                {"escapeCancel", true}}},
        {"audio", QJsonObject{{"deviceId", "default"}, {"maxSeconds", 120}}},
        {"speech", QJsonObject{{"activeModelId", QString()},
                               {"languageMode", "selected"},
                               {"languages", QJsonArray{"de"}},
                               {"backend", "cpu"},
                               {"keepLoaded", true}}},
        {"feedback", QJsonObject{{"startSound", false},
                                 {"stopSound", false},
                                 {"volumePercent", 35},
                                 {"overlay", true},
                                 {"position", "top-center"}}},
        {"output", QJsonObject{{"mode", "preview"},
                               {"adapter", "portal"},
                               {"shortcut", "Ctrl+V"},
                               {"restoreClipboard", false},
                               {"terminalPreview", true}}},
        {"dictionary", QJsonObject{{"enabled", false}, {"terms", QString()}, {"replacements", QJsonArray{}}}},
        {"history", QJsonObject{{"enabled", false}, {"retentionDays", 7}}}};
}
Settings::Settings() : data_(defaults()) {
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(directory);
    QFile::setPermissions(directory,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    path_ = directory + "/settings.json";
    QFile file(path_);
    if (!file.exists())
        return;
    if (!file.open(QIODevice::ReadOnly)) {
        readOnly_ = true;
        error_ = QObject::tr("Konfiguration nicht lesbar");
        return;
    }
    QJsonParseError parseError;
    auto loaded = QJsonDocument::fromJson(file.readAll(), &parseError).object();
    const auto version = loaded.value("schemaVersion").toInt();
    if (parseError.error != QJsonParseError::NoError || version < 1 || version > 2) {
        readOnly_ = true;
        error_ = QObject::tr("Konfiguration beschädigt oder unbekannte Version");
        return;
    }
    if (version == 1) {
        if (!QFile::copy(path_, path_ + ".v1.backup") && !QFile::exists(path_ + ".v1.backup")) {
            readOnly_ = true;
            error_ = QObject::tr("Sicherung fehlgeschlagen");
            return;
        }
        auto speech = loaded.value("speech").toObject();
        auto old = speech.take("language").toString();
        if (old.isEmpty()) {
            readOnly_ = true;
            error_ = QObject::tr("Ungültiger Sprachcode in alter Konfiguration");
            return;
        }
        speech["languageMode"] = old == "auto" ? "auto" : "selected";
        speech["languages"] = old == "auto" ? QJsonArray{} : QJsonArray{old};
        loaded["speech"] = speech;
        loaded["schemaVersion"] = 2;
    }
    for (auto it = data_.begin(); it != data_.end(); ++it) {
        if (!it.value().isObject())
            continue;
        auto merged = it.value().toObject();
        const auto existing = loaded.value(it.key()).toObject();
        for (auto entry = existing.begin(); entry != existing.end(); ++entry)
            merged[entry.key()] = entry.value();
        it.value() = merged;
    }
    const auto speech = group("speech");
    const auto mode = speech.value("languageMode").toString();
    const auto codes = speech.value("languages").toArray();
    QSet<QString> seen;
    bool valid =
        (mode == "auto" || (mode == "selected" && !codes.isEmpty())) && speech.value("languages").isArray();
    for (const auto code : codes) {
        const auto text = code.toString();
        if (!QRegularExpression("^[a-z]{2,3}$").match(text).hasMatch() || seen.contains(text))
            valid = false;
        seen.insert(text);
    }
    const auto limit = group("audio").value("maxSeconds").toInt();
    valid = valid && limit >= 10 && limit <= 600;
    const auto retention = group("history").value("retentionDays").toInt();
    valid = valid && (retention == 1 || retention == 7 || retention == 30);
    const auto model = speech.value("activeModelId").toString();
    valid = valid && (model.isEmpty() || QRegularExpression("^[a-f0-9]{64}\\.bin$").match(model).hasMatch());
    if (!valid) {
        data_ = defaults();
        readOnly_ = true;
        error_ = QObject::tr("Ungültige Einstellungen. Bestehende Datei bleibt erhalten.");
        return;
    }
    if (version == 1)
        save();
}
bool Settings::replace(const QString &name, const QJsonObject &value) {
    const auto old = data_;
    data_[name] = value;
    if (save())
        return true;
    data_ = old;
    return false;
}
bool Settings::save() {
    if (readOnly_)
        return false;
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly)) {
        error_ = file.errorString();
        return false;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    auto bytes = QJsonDocument(data_).toJson();
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        error_ = file.errorString();
        return false;
    }
    return true;
}
QString Settings::modelDirectory() {
    auto path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/models";
    QDir().mkpath(path);
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return path;
}
} // namespace ptd
