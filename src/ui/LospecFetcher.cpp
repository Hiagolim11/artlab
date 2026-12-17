#include "LospecFetcher.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

LospecFetcher::LospecFetcher(QObject* parent)
    : QObject(parent)
    , network_(new QNetworkAccessManager(this))
{
}

LospecFetcher::~LospecFetcher()
{
    abort();
}

void LospecFetcher::setBaseUrl(const QUrl& base)
{
    base_ = base;
}

void LospecFetcher::fetch(const QString& slug)
{
    abort();
    slug_ = slug;
    QNetworkRequest request(lospecUrl(slug, base_));
    request.setTransferTimeout(15000);
    // Só o nome da paleta vai no pedido; nada da pessoa.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ArtLab/%1").arg(QStringLiteral(ARTLAB_VERSION)));
    QNetworkReply* reply = network_->get(request);
    reply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onReplyFinished(reply); });
}

void LospecFetcher::abort()
{
    if (!reply_)
        return;
    QNetworkReply* reply = reply_;
    reply_ = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void LospecFetcher::onReplyFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != reply_)
        return;
    reply_ = nullptr;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 404) {
        emit failed(tr("Não achei a paleta \"%1\" no Lospec.").arg(slug_));
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        emit failed(tr("Não foi possível falar com o Lospec. Verifique a internet."));
        return;
    }
    QString error;
    const std::optional<LospecPalette> palette = parseLospecJson(reply->readAll(), &error);
    if (!palette) {
        emit failed(error);
        return;
    }
    emit finished(*palette);
}
