#pragma once
#include <QJsonObject>
#include <QString>
namespace ptd {
class Settings {
  public:
    Settings();
    const QJsonObject &data() const {
        return data_;
    }
    QJsonObject group(const QString &name) const {
        return data_.value(name).toObject();
    }
    bool replace(const QString &name, const QJsonObject &value);
    bool save();
    QString error() const {
        return error_;
    }
    static QJsonObject defaults();
    static QString modelDirectory();

  private:
    QJsonObject data_;
    QString path_, error_;
    bool readOnly_ = false;
};
} // namespace ptd
