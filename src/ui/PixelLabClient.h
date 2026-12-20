#pragma once

#include "PixelLab.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;

// Fala com a API v2 do PixelLab sem travar a janela: saldo e uma animação por vez (envia, consulta a tarefa a
// cada pollInterval, desiste depois de timeout). A chave vai só no cabeçalho Authorization para o endereço base;
// nunca é gravada nem escrita em log.
class PixelLabClient : public QObject
{
    Q_OBJECT
public:
    explicit PixelLabClient(QObject* parent = nullptr);
    ~PixelLabClient() override;

    void setBaseUrl(const QUrl& base); // testes: servidor local no lugar do PixelLab
    QUrl baseUrl() const { return base_; }
    void setApiKey(const QString& key);
    bool hasKey() const { return !key_.isEmpty(); }
    void setPollInterval(int ms);
    void setTimeout(int ms);

    void fetchBalance();
    // false (e nada é enviado) se já há uma tarefa ou não há chave.
    bool startAnimation(const AnimationRequest& r);
    // Para de esperar e pede ao PixelLab para cancelar a tarefa (DELETE); emite cancelled().
    void cancel();
    bool isBusy() const { return busy_; }
    int elapsedSeconds() const;

    // Detectar esqueleto: um pedido por vez, independente da animação. false (e nada é enviado) sem chave ou com
    // outra detecção em andamento.
    bool estimateSkeleton(const QImage& image);
    // Larga a resposta da detecção em andamento (não emite nada).
    void cancelSkeleton();
    bool isEstimating() const { return !skeletonReply_.isNull(); }

signals:
    void balanceReady(const PixelLabBalance& balance);
    void balanceFailed(const QString& message);
    void progress(int elapsedSeconds);
    void animationReady(const PixelLabJob& job);
    void animationFailed(const QString& message);
    void cancelled();
    void skeletonReady(const SkeletonEstimate& estimate);
    void skeletonFailed(const QString& message);

private:
    QNetworkRequest makeRequest(const QString& path) const;
    void onSubmitFinished(QNetworkReply* reply, quint64 generation);
    void schedulePoll();
    void poll();
    void onPollFinished(QNetworkReply* reply, quint64 generation);
    void fail(const QString& message);
    void stopWaiting();
    void deleteJob(const QString& id);

    QNetworkAccessManager* network_ = nullptr;
    QUrl base_{QStringLiteral("https://api.pixellab.ai/v2/")};
    QString key_;
    int pollMs_ = 3000;
    int timeoutMs_ = 600000;

    bool busy_ = false;
    quint64 generation_ = 0; // muda a cada tarefa; respostas de uma tarefa antiga são ignoradas
    PixelLabModel model_ = PixelLabModel::TextV3;
    QString jobId_;
    int pollErrors_ = 0;
    QElapsedTimer clock_;
    QTimer pollTimer_;
    QPointer<QNetworkReply> pollReply_;
    QPointer<QNetworkReply> balanceReply_;
    QPointer<QNetworkReply> skeletonReply_;
};
