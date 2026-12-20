#include "PixelLabClient.h"

#include <algorithm>

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace {

constexpr int kMaxPollErrors = 3; // falhas seguidas toleradas na consulta da tarefa
constexpr int kRequestTimeoutMs = 60000;

QString noConnection()
{
    return QObject::tr("Não foi possível falar com o PixelLab. Verifique a internet.");
}

int httpStatus(QNetworkReply* reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

} // namespace

PixelLabClient::PixelLabClient(QObject* parent)
    : QObject(parent)
    , network_(new QNetworkAccessManager(this))
{
    pollTimer_.setSingleShot(true);
    connect(&pollTimer_, &QTimer::timeout, this, &PixelLabClient::poll);
}

PixelLabClient::~PixelLabClient()
{
    stopWaiting();
    cancelSkeleton();
    if (balanceReply_) {
        balanceReply_->disconnect(this);
        balanceReply_->abort();
    }
}

void PixelLabClient::setBaseUrl(const QUrl& base)
{
    base_ = base;
    if (!base_.path().endsWith(QLatin1Char('/')))
        base_.setPath(base_.path() + QLatin1Char('/'));
}

void PixelLabClient::setApiKey(const QString& key)
{
    key_ = key.trimmed();
}

void PixelLabClient::setPollInterval(int ms)
{
    pollMs_ = std::max(1, ms);
}

void PixelLabClient::setTimeout(int ms)
{
    timeoutMs_ = std::max(1, ms);
}

int PixelLabClient::elapsedSeconds() const
{
    return busy_ ? int(clock_.elapsed() / 1000) : 0;
}

QNetworkRequest PixelLabClient::makeRequest(const QString& path) const
{
    QNetworkRequest request(base_.resolved(QUrl(path)));
    request.setTransferTimeout(kRequestTimeoutMs);
    // A chave só vai para o endereço base: redirecionamento para outro servidor vira erro, não é seguido.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setRawHeader("Authorization", "Bearer " + key_.toUtf8());
    request.setRawHeader("Accept", "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ArtLab/%1").arg(QStringLiteral(ARTLAB_VERSION)));
    return request;
}

void PixelLabClient::fetchBalance()
{
    if (balanceReply_) {
        balanceReply_->disconnect(this);
        balanceReply_->abort();
        balanceReply_->deleteLater();
    }
    if (key_.isEmpty()) {
        emit balanceFailed(tr("Cole sua chave do PixelLab em Preferências › IA."));
        return;
    }
    QNetworkReply* reply = network_->get(makeRequest(QStringLiteral("balance")));
    balanceReply_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply != balanceReply_)
            return;
        balanceReply_ = nullptr;
        const int status = httpStatus(reply);
        if (status >= 400) {
            emit balanceFailed(pixelLabHttpError(status, reply->readAll()));
            return;
        }
        if (status == 0 || reply->error() != QNetworkReply::NoError) {
            emit balanceFailed(noConnection());
            return;
        }
        QString error;
        const auto balance = parseBalance(reply->readAll(), &error);
        if (!balance) {
            emit balanceFailed(error);
            return;
        }
        emit balanceReady(*balance);
    });
}

bool PixelLabClient::estimateSkeleton(const QImage& image)
{
    if (skeletonReply_ || key_.isEmpty())
        return false;
    QNetworkRequest request = makeRequest(QStringLiteral("estimate-skeleton"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = network_->post(request, estimateSkeletonBody(image));
    skeletonReply_ = reply;
    const QSize size = image.size();
    connect(reply, &QNetworkReply::finished, this, [this, reply, size] {
        reply->deleteLater();
        if (reply != skeletonReply_)
            return;
        skeletonReply_ = nullptr;
        const int status = httpStatus(reply);
        const QByteArray body = reply->readAll();
        if (status >= 400) {
            emit skeletonFailed(pixelLabHttpError(status, body));
            return;
        }
        if (status == 0 || reply->error() != QNetworkReply::NoError) {
            emit skeletonFailed(noConnection());
            return;
        }
        QString error;
        const auto estimate = parseSkeletonEstimate(body, size, &error);
        if (!estimate) {
            emit skeletonFailed(error);
            return;
        }
        emit skeletonReady(*estimate);
    });
    return true;
}

void PixelLabClient::cancelSkeleton()
{
    if (!skeletonReply_)
        return;
    QNetworkReply* reply = skeletonReply_;
    skeletonReply_ = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

bool PixelLabClient::startAnimation(const AnimationRequest& r)
{
    if (busy_ || key_.isEmpty())
        return false;
    busy_ = true;
    ++generation_;
    model_ = r.model;
    jobId_.clear();
    pollErrors_ = 0;
    clock_.start();
    QNetworkRequest request = makeRequest(endpointPath(r.model));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = network_->post(request, requestBody(r));
    const quint64 generation = generation_;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation] { onSubmitFinished(reply, generation); });
    return true;
}

void PixelLabClient::onSubmitFinished(QNetworkReply* reply, quint64 generation)
{
    reply->deleteLater();
    const int status = httpStatus(reply);
    const QByteArray body = reply->readAll();
    if (!busy_ || generation != generation_) {
        // Tarefa cancelada antes de o PixelLab dizer o número dela: cancela lá também para não gastar à toa.
        if (status > 0 && status < 400)
            if (const auto job = parseJob(body, model_, nullptr); job && job->status == QStringLiteral("processing"))
                deleteJob(job->id);
        return;
    }
    if (status >= 400) {
        fail(pixelLabHttpError(status, body));
        return;
    }
    if (status == 0 || reply->error() != QNetworkReply::NoError) {
        fail(noConnection());
        return;
    }
    QString error;
    const auto job = parseJob(body, model_, &error);
    if (!job) {
        fail(error);
        return;
    }
    jobId_ = job->id;
    if (job->status == QStringLiteral("completed") && !job->images.empty()) {
        stopWaiting();
        emit animationReady(*job);
        return;
    }
    if (job->status == QStringLiteral("failed")) {
        fail(job->detail.isEmpty() ? tr("O PixelLab não conseguiu gerar a animação.")
                                   : tr("O PixelLab não conseguiu gerar a animação: %1").arg(job->detail));
        return;
    }
    schedulePoll();
}

void PixelLabClient::schedulePoll()
{
    if (clock_.elapsed() >= timeoutMs_) {
        const QString id = jobId_;
        fail(tr("O PixelLab demorou demais (mais de 10 minutos). Tente de novo."));
        deleteJob(id);
        return;
    }
    pollTimer_.start(pollMs_);
}

void PixelLabClient::poll()
{
    if (!busy_ || jobId_.isEmpty())
        return;
    if (clock_.elapsed() >= timeoutMs_) {
        schedulePoll(); // desiste
        return;
    }
    emit progress(elapsedSeconds());
    QNetworkReply* reply = network_->get(makeRequest(QStringLiteral("background-jobs/") + jobId_));
    pollReply_ = reply;
    const quint64 generation = generation_;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation] { onPollFinished(reply, generation); });
}

void PixelLabClient::onPollFinished(QNetworkReply* reply, quint64 generation)
{
    reply->deleteLater();
    if (!busy_ || generation != generation_ || reply != pollReply_)
        return;
    pollReply_ = nullptr;
    const int status = httpStatus(reply);
    const QByteArray body = reply->readAll();
    if (status == 0 || status >= 500) {
        if (++pollErrors_ > kMaxPollErrors) {
            fail(tr("Perdi a conexão com o PixelLab durante a geração."));
            return;
        }
        schedulePoll();
        return;
    }
    if (status >= 400) {
        fail(pixelLabHttpError(status, body));
        return;
    }
    pollErrors_ = 0;
    QString error;
    const auto job = parseJob(body, model_, &error);
    if (!job) {
        fail(error);
        return;
    }
    if (job->status == QStringLiteral("completed")) {
        if (job->images.empty()) {
            fail(tr("O PixelLab terminou sem mandar os quadros."));
            return;
        }
        stopWaiting();
        emit animationReady(*job);
        return;
    }
    if (job->status == QStringLiteral("failed")) {
        fail(job->detail.isEmpty() ? tr("O PixelLab não conseguiu gerar a animação.")
                                   : tr("O PixelLab não conseguiu gerar a animação: %1").arg(job->detail));
        return;
    }
    schedulePoll();
}

void PixelLabClient::cancel()
{
    if (!busy_)
        return;
    const QString id = jobId_;
    stopWaiting();
    if (!id.isEmpty())
        deleteJob(id);
    // Sem número ainda: onSubmitFinished cancela quando a resposta do envio chegar.
    emit cancelled();
}

void PixelLabClient::fail(const QString& message)
{
    stopWaiting();
    emit animationFailed(message);
}

void PixelLabClient::stopWaiting()
{
    busy_ = false;
    jobId_.clear();
    pollTimer_.stop();
    if (pollReply_) {
        QNetworkReply* reply = pollReply_;
        pollReply_ = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void PixelLabClient::deleteJob(const QString& id)
{
    if (id.isEmpty())
        return;
    QNetworkReply* reply = network_->deleteResource(makeRequest(QStringLiteral("background-jobs/") + id));
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}
