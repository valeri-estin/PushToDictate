#pragma once
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

namespace ptd {
// The German source strings share one vocabulary across the app and overlay.
class Translations final : public QTranslator {
  public:
    explicit Translations(bool german) {
        QLocale::setDefault(german ? QLocale::German : QLocale::English);
        if (german) {
            if (qt_.load("qtbase_de", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
                QCoreApplication::installTranslator(&qt_);
            return;
        }
        QFile file(":/i18n/en.json");
        if (file.open(QIODevice::ReadOnly))
            messages_ = QJsonDocument::fromJson(file.readAll()).object();
        if (messages_.isEmpty())
            qFatal("Missing English interface catalog");
        QCoreApplication::installTranslator(this);
    }

    bool isEmpty() const override {
        return messages_.isEmpty();
    }
    QString translate(const char *, const char *source, const char *, int) const override {
        return messages_.value(QString::fromUtf8(source)).toString();
    }

  private:
    QTranslator qt_;
    QJsonObject messages_;
};
} // namespace ptd
