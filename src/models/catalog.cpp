#include "catalog.h"
#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStorageInfo>
#include <utility>
namespace ptd {
namespace {
constexpr auto revision = "5359861c739e955e79d9a303bcbc70fb988958b1";
bool allowed(const QUrl &url) {
    const auto host = url.host().toLower();
    return url.isValid() && url.scheme() == "https" && url.userInfo().isEmpty() &&
           (url.port() == -1 || url.port() == 443) &&
           (host == "huggingface.co" || host == "cdn-lfs.huggingface.co" || host.endsWith(".hf.co") ||
            host.endsWith(".xethub.hf.co"));
}
} // namespace
QUrl CatalogModel::url() const {
    return QUrl(
        QString("https://huggingface.co/ggerganov/whisper.cpp/resolve/%1/%2").arg(revision, filename));
}
const QList<CatalogModel> &catalog() {
    static const QList<CatalogModel> entries = {
        {"Tiny", "ggml-tiny.bin", "be07e048e1e599ad46341c8d2a135645097a538221678b7acdd1b1919c6e1b21",
         77691713LL},
        {"Base", "ggml-base.bin", "60ed5bc3dd14eea856493d334349b405782ddcaf0028d4b5df4088345fba2efe",
         147951465LL},
        {"Small", "ggml-small.bin", "1be3a9b2063867b937e64e2ec7483364a79917e157fa98c5d94b5c1fffea987b",
         487601967LL},
        {"Small Q5_1", "ggml-small-q5_1.bin",
         "ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb", 190085487LL},
        {"Medium", "ggml-medium.bin", "6c14d5adee5f86394037b4e4e8b59f1673b6cee10e3cf0b11bbdbee79c156208",
         1533763059LL},
        {"Large v3", "ggml-large-v3.bin", "64d182b440b98d5203c4f9bd541544d84c605196c4f7b845dfa11fb23594d1e2",
         3095033483LL},
        {"Large v3 Turbo", "ggml-large-v3-turbo.bin",
         "1fc70f774d38eb169993ac391eea357ef47c88757ef72ee5943879b7e8e2bc69", 1624555275LL},
    };
    return entries;
}
Downloader::Downloader(QObject *parent) : QObject(parent) {}
void Downloader::start(const CatalogModel &model, const QString &directory) {
    if (active())
        return;
    model_ = model;
    received_ = 0;
    redirects_ = 0;
    hash_.reset();
    const auto target = directory + "/" + model.id();
    if (QFile::exists(target)) {
        emit finished(model.id(), tr("Modell bereits vorhanden."));
        return;
    }
    if (QStorageInfo(directory).bytesAvailable() < model.bytes) {
        emit finished({}, tr("Nicht genügend Speicherplatz."));
        return;
    }
    file_ = std::make_unique<QSaveFile>(target);
    if (!file_->open(QIODevice::WriteOnly)) {
        fail(file_->errorString());
        return;
    }
    file_->setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    request(model.url());
    if (active())
        emit progress(0, model.bytes);
}
void Downloader::request(const QUrl &url) {
    if (!allowed(url) || redirects_ > 6) {
        fail(tr("Download-Weiterleitung nicht zugelassen."));
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(30000);
    reply_ = network_.get(request);
    reply_->setReadBufferSize(1024 * 1024);
    connect(reply_, &QNetworkReply::readyRead, this, &Downloader::consume);
    connect(reply_, &QNetworkReply::finished, this, [this] {
        if (!reply_)
            return;
        const auto status = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 300 && status < 400) {
            auto next = reply_->url().resolved(
                reply_->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl());
            auto *old = std::exchange(reply_, nullptr);
            old->deleteLater();
            ++redirects_;
            this->request(next);
            return;
        }
        if (reply_->error() != QNetworkReply::NoError || status != 200) {
            fail(tr("Download fehlgeschlagen."));
            return;
        }
        consume();
        if (!reply_)
            return;
        if (received_ != model_.bytes || QString::fromLatin1(hash_.result().toHex()) != model_.hash) {
            fail(tr("Größe oder SHA-256-Prüfsumme ungültig."));
            return;
        }
        if (!file_->commit()) {
            fail(tr("Modelldatei konnte nicht gespeichert werden."));
            return;
        }
        auto *completed = std::exchange(reply_, nullptr);
        completed->deleteLater();
        file_.reset();
        emit finished(model_.id(), {});
    });
}
void Downloader::consume() {
    if (!reply_)
        return;
    if (reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
        reply_->readAll();
        return;
    }
    while (reply_->bytesAvailable() > 0) {
        const auto bytes = reply_->read(1024 * 1024);
        if (bytes.isEmpty())
            return;
        if (bytes.size() > model_.bytes - received_ || file_->write(bytes) != bytes.size()) {
            fail(tr("Größenlimit oder Schreibfehler."));
            return;
        }
        hash_.addData(bytes);
        received_ += bytes.size();
        emit progress(received_, model_.bytes);
    }
}
void Downloader::fail(const QString &message) {
    auto *old = std::exchange(reply_, nullptr);
    if (old) {
        old->disconnect(this);
        old->abort();
        old->deleteLater();
    }
    file_.reset();
    emit finished({}, message);
}
void Downloader::cancel() {
    if (active())
        fail(tr("Download abgebrochen."));
}
} // namespace ptd
