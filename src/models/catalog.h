#pragma once
#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSaveFile>
#include <QUrl>
#include <memory>
namespace ptd {
struct CatalogModel {
    QString name, filename, hash;
    qint64 bytes;
    QString id() const {
        return hash + ".bin";
    }
    QUrl url() const;
};
const QList<CatalogModel> &catalog();
class Downloader : public QObject {
    Q_OBJECT
  public:
    explicit Downloader(QObject *parent = nullptr);
    bool active() const {
        return reply_ != nullptr;
    }
    void start(const CatalogModel &model, const QString &directory);
    void cancel();
  signals:
    void progress(qint64 bytes, qint64 total);
    void finished(QString id, QString error);

  private:
    void request(const QUrl &url);
    void consume();
    void fail(const QString &message);
    QNetworkAccessManager network_;
    QNetworkReply *reply_ = nullptr;
    std::unique_ptr<QSaveFile> file_;
    QCryptographicHash hash_{QCryptographicHash::Sha256};
    CatalogModel model_;
    qint64 received_ = 0;
    int redirects_ = 0;
};
} // namespace ptd
