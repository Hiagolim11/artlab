#pragma once

#include "Lospec.h"

#include <QObject>
#include <QPointer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

// Baixa uma paleta do Lospec (lospecUrl) sem travar a janela. Um pedido por vez: fetch() cancela o
// anterior; abort() cancela sem emitir nada. Desiste depois de 15 s sem resposta.
class LospecFetcher : public QObject
{
    Q_OBJECT
public:
    explicit LospecFetcher(QObject* parent = nullptr);
    ~LospecFetcher() override;

    void setBaseUrl(const QUrl& base); // testes: servidor local no lugar do lospec.com
    void fetch(const QString& slug);
    void abort();
    bool isBusy() const { return !reply_.isNull(); }
    QString slug() const { return slug_; } // o do último fetch()

signals:
    void finished(const LospecPalette& palette);
    void failed(const QString& message);

private:
    void onReplyFinished(QNetworkReply* reply);

    QNetworkAccessManager* network_ = nullptr;
    QPointer<QNetworkReply> reply_;
    QUrl base_{QStringLiteral("https://lospec.com/palette-list/")};
    QString slug_;
};
