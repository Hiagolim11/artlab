#include <QtTest>

#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "PixelLabClient.h"
#include "Skeleton.h"
#include "TestApiServer.h"

namespace {

QImage sample(QRgb c)
{
    QImage img(16, 16, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    img.setPixel(8, 8, c);
    return img;
}

QJsonObject imageJson(const QImage& img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QJsonObject{{"type", "base64"}, {"base64", QString::fromLatin1(bytes.toBase64())}, {"format", "png"}};
}

const QByteArray kSubmitted = R"({"background_job_id":"j1","status":"processing"})";
const QByteArray kProcessing = R"({"id":"j1","status":"processing"})";

QByteArray completed(int images)
{
    QJsonArray list;
    for (int i = 0; i < images; ++i)
        list.append(imageJson(sample(qRgba(10 * (i + 1), 0, 0, 255))));
    return QJsonDocument(QJsonObject{{"id", "j1"},
                                     {"status", "completed"},
                                     {"usage", QJsonObject{{"type", "generations"}, {"generations", 1}}},
                                     {"last_response", QJsonObject{{"images", list}}}})
        .toJson(QJsonDocument::Compact);
}

AnimationRequest request()
{
    AnimationRequest r;
    r.model = PixelLabModel::TextV3;
    r.firstFrame = sample(qRgba(255, 0, 0, 255));
    r.action = QStringLiteral("walking");
    r.frames = 4;
    return r;
}

struct Result
{
    int ready = 0;
    int failed = 0;
    int cancelled = 0;
    int progress = 0;
    PixelLabJob job;
    QString message;
};

void watch(PixelLabClient& c, Result& r)
{
    QObject::connect(&c, &PixelLabClient::animationReady, &c, [&r](const PixelLabJob& job) {
        ++r.ready;
        r.job = job;
    });
    QObject::connect(&c, &PixelLabClient::animationFailed, &c, [&r](const QString& m) {
        ++r.failed;
        r.message = m;
    });
    QObject::connect(&c, &PixelLabClient::cancelled, &c, [&r] { ++r.cancelled; });
    QObject::connect(&c, &PixelLabClient::progress, &c, [&r](int) { ++r.progress; });
}

} // namespace

class TstPixelLabClient : public QObject
{
    Q_OBJECT

    std::unique_ptr<TestApiServer> server;
    std::unique_ptr<PixelLabClient> client;
    Result result;

private slots:
    void init()
    {
        server = std::make_unique<TestApiServer>();
        QVERIFY(server->listen());
        client = std::make_unique<PixelLabClient>();
        client->setBaseUrl(server->base());
        client->setApiKey(QStringLiteral("pl-k"));
        client->setPollInterval(20);
        result = Result{};
        watch(*client, result);
    }
    void cleanup()
    {
        client.reset();
        server.reset();
    }

    void defaults()
    {
        PixelLabClient c;
        QCOMPARE(c.baseUrl(), QUrl(QStringLiteral("https://api.pixellab.ai/v2/")));
        QVERIFY(!c.isBusy());
    }

    void sendsBearerAndBody()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"), {{200, completed(4)}});
        QVERIFY(client->startAnimation(request()));
        QVERIFY(client->isBusy());
        QTRY_COMPARE(result.ready, 1);
        const TestApiServer::Request& post = server->requests.first();
        QCOMPARE(post.method, QByteArray("POST"));
        QCOMPARE(post.headers.value("authorization"), QByteArray("Bearer pl-k"));
        QVERIFY(post.headers.value("content-type").startsWith("application/json"));
        QCOMPARE(post.body, requestBody(request()));
        for (const TestApiServer::Request& r : server->requests)
            QCOMPARE(r.headers.value("authorization"), QByteArray("Bearer pl-k"));
    }

    // A chave só vai para o endereço base: um redirecionamento para outro servidor não é seguido.
    void redirectToOtherServerNotFollowed()
    {
        TestApiServer other;
        QVERIFY(other.listen());
        other.on(QStringLiteral("GET /v2/balance"),
                 {{200, R"({"subscription":{"status":"active","generations":5,"total":40}})"}});
        const QByteArray location = "Location: " + other.base().toString().toUtf8() + "balance\r\n";
        server->on(QStringLiteral("GET /v2/balance"), {{302, "{}", location}});
        QSignalSpy ready(client.get(), &PixelLabClient::balanceReady);
        QSignalSpy failed(client.get(), &PixelLabClient::balanceFailed);
        client->fetchBalance();
        QTRY_COMPARE(ready.size() + failed.size(), 1);
        QTest::qWait(50);
        QCOMPARE(failed.size(), 1);
        QCOMPARE(other.requests.size(), 0);
    }

    void pollsUntilCompleted()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"),
                   {{200, kProcessing}, {200, kProcessing}, {200, completed(2)}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.ready, 1);
        QCOMPARE(int(result.job.images.size()), 2);
        QCOMPARE(result.job.charged, std::optional<double>(1));
        QCOMPARE(server->count(QStringLiteral("GET /v2/background-jobs/j1")), 3);
        QVERIFY(result.progress >= 1);
        QVERIFY(!client->isBusy());
        QCOMPARE(result.failed, 0);
    }

    void busyRefusesSecondJob()
    {
        server->silent(QStringLiteral("POST /v2/animate-with-text-v3"));
        QVERIFY(client->startAnimation(request()));
        QVERIFY(!client->startAnimation(request()));
    }

    void failedJobMessage()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"),
                   {{200, R"({"id":"j1","status":"failed","last_response":{"detail":"boom"}})"}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.failed, 1);
        QVERIFY2(result.message.contains(QStringLiteral("boom")), qPrintable(result.message));
        QVERIFY(!client->isBusy());
    }

    void httpErrorsOnSubmit_data()
    {
        QTest::addColumn<int>("status");
        QTest::newRow("401") << 401;
        QTest::newRow("402") << 402;
        QTest::newRow("429") << 429;
    }
    void httpErrorsOnSubmit()
    {
        QFETCH(int, status);
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{status, R"({"detail":"x"})"}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.failed, 1);
        QCOMPARE(result.message, pixelLabHttpError(status, {}));
        QVERIFY(!client->isBusy());
    }

    void toleratesTwoPollErrors()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"), {{500, {}}, {500, {}}, {200, completed(2)}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.ready, 1);
        QCOMPARE(result.failed, 0);
    }

    void givesUpAfterFourPollErrors()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"),
                   {{500, {}}, {500, {}}, {500, {}}, {500, {}}, {200, completed(2)}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.failed, 1);
        QCOMPARE(result.message, QStringLiteral("Perdi a conexão com o PixelLab durante a geração."));
        QCOMPARE(result.ready, 0);
    }

    void timesOut()
    {
        client->setTimeout(100);
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"), {{200, kProcessing}});
        server->on(QStringLiteral("DELETE /v2/background-jobs/j1"), {{200, "{}"}});
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.failed, 1);
        QCOMPARE(result.message, QStringLiteral("O PixelLab demorou demais (mais de 10 minutos). Tente de novo."));
        QVERIFY(!client->isBusy());
    }

    void cancelSendsDelete()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("GET /v2/background-jobs/j1"), {{200, kProcessing}, {200, completed(2)}});
        server->on(QStringLiteral("DELETE /v2/background-jobs/j1"), {{200, "{}"}});
        QVERIFY(client->startAnimation(request()));
        QTRY_VERIFY(server->count(QStringLiteral("GET /v2/background-jobs/j1")) >= 1);
        client->cancel();
        QCOMPARE(result.cancelled, 1);
        QVERIFY(!client->isBusy());
        QTRY_COMPARE(server->count(QStringLiteral("DELETE /v2/background-jobs/j1")), 1);
        QTest::qWait(150);
        QCOMPARE(result.ready, 0);
        QCOMPARE(result.failed, 0);
    }

    void cancelBeforeJobIdStillDeletes()
    {
        server->on(QStringLiteral("POST /v2/animate-with-text-v3"), {{200, kSubmitted}});
        server->on(QStringLiteral("DELETE /v2/background-jobs/j1"), {{200, "{}"}});
        QVERIFY(client->startAnimation(request()));
        client->cancel(); // a resposta do envio ainda não chegou
        QCOMPARE(result.cancelled, 1);
        QTRY_COMPARE(server->count(QStringLiteral("DELETE /v2/background-jobs/j1")), 1);
        QCOMPARE(server->count(QStringLiteral("GET /v2/background-jobs/j1")), 0);
        QCOMPARE(result.ready, 0);
    }

    void estimateSkeletonSendsImage()
    {
        server->on(QStringLiteral("POST /v2/estimate-skeleton"),
                   {{200, R"({"usage":{"type":"generations","generations":0.1},"keypoints":[)"
                          R"({"x":0.5,"y":0.5,"label":"NECK","z_index":0}]})"}});
        std::optional<SkeletonEstimate> got;
        connect(client.get(), &PixelLabClient::skeletonReady, this, [&got](const SkeletonEstimate& e) { got = e; });
        const QImage img = sample(qRgba(255, 0, 0, 255));
        QVERIFY(client->estimateSkeleton(img));
        QVERIFY(client->isEstimating());
        QTRY_VERIFY(got.has_value());
        QVERIFY(!client->isEstimating());
        QCOMPARE(got->joints[size_t(SkeletonJoint::Neck)], std::optional(QPoint(8, 8)));
        QCOMPARE(server->requests.size(), 1);
        const TestApiServer::Request& post = server->requests.first();
        QCOMPARE(post.method, QByteArray("POST"));
        QCOMPARE(post.path, QStringLiteral("/v2/estimate-skeleton"));
        QCOMPARE(post.headers.value("authorization"), QByteArray("Bearer pl-k"));
        QVERIFY(post.headers.value("content-type").startsWith("application/json"));
        QCOMPARE(post.body, estimateSkeletonBody(img));
    }

    void estimateSkeletonError()
    {
        server->on(QStringLiteral("POST /v2/estimate-skeleton"), {{402, R"({"detail":"no credits"})"}});
        QString message;
        connect(client.get(), &PixelLabClient::skeletonFailed, this, [&message](const QString& m) { message = m; });
        QVERIFY(client->estimateSkeleton(sample(qRgba(255, 0, 0, 255))));
        QTRY_COMPARE(message, pixelLabHttpError(402, R"({"detail":"no credits"})"));
        QVERIFY(!client->isEstimating());
    }

    void estimateSkeletonNeedsKeyAndOneAtATime()
    {
        client->setApiKey(QString());
        QVERIFY(!client->estimateSkeleton(sample(qRgba(255, 0, 0, 255))));
        QTest::qWait(50);
        QVERIFY(server->requests.isEmpty());
        QVERIFY(!client->isEstimating());

        client->setApiKey(QStringLiteral("pl-k"));
        server->silent(QStringLiteral("POST /v2/estimate-skeleton"));
        QVERIFY(client->estimateSkeleton(sample(qRgba(255, 0, 0, 255))));
        QVERIFY(!client->estimateSkeleton(sample(qRgba(0, 255, 0, 255))));
        QTRY_COMPARE(server->requests.size(), 1);
        QVERIFY(client->isEstimating());
        QVERIFY(!client->isBusy()); // independente da animação
    }

    void estimateSkeletonCancelled()
    {
        server->silent(QStringLiteral("POST /v2/estimate-skeleton"));
        int signals_ = 0;
        connect(client.get(), &PixelLabClient::skeletonReady, this, [&signals_](const SkeletonEstimate&) { ++signals_; });
        connect(client.get(), &PixelLabClient::skeletonFailed, this, [&signals_](const QString&) { ++signals_; });
        QVERIFY(client->estimateSkeleton(sample(qRgba(255, 0, 0, 255))));
        QTRY_COMPARE(server->requests.size(), 1);
        client->cancelSkeleton();
        QVERIFY(!client->isEstimating());
        QTest::qWait(100);
        QCOMPARE(signals_, 0);
        // Depois de cancelar dá para detectar de novo.
        server->on(QStringLiteral("POST /v2/estimate-skeleton"),
                   {{200, R"({"keypoints":[{"x":0,"y":0,"label":"NOSE","z_index":0}]})"}});
        QVERIFY(client->estimateSkeleton(sample(qRgba(255, 0, 0, 255))));
        QTRY_COMPARE(signals_, 1);
    }

    void balance()
    {
        server->on(QStringLiteral("GET /v2/balance"),
                   {{200, R"({"credits":{"usd":0},"subscription":{"status":"trialing","plan":"Free","generations":12,"total":40}})"}});
        double remaining = -1;
        connect(client.get(), &PixelLabClient::balanceReady, this,
                [&remaining](const PixelLabBalance& b) { remaining = b.remaining; });
        client->fetchBalance();
        QTRY_COMPARE(remaining, 12.0);
        QCOMPARE(server->requests.first().headers.value("authorization"), QByteArray("Bearer pl-k"));
    }

    void balanceError()
    {
        server->on(QStringLiteral("GET /v2/balance"), {{401, R"({"detail":"bad"})"}});
        QString message;
        connect(client.get(), &PixelLabClient::balanceFailed, this, [&message](const QString& m) { message = m; });
        client->fetchBalance();
        QTRY_COMPARE(message, pixelLabHttpError(401, {}));
    }

    void noKeyRefuses()
    {
        client->setApiKey(QString());
        QVERIFY(!client->startAnimation(request()));
        QTest::qWait(50);
        QVERIFY(server->requests.isEmpty());
        QVERIFY(!client->isBusy());
    }

    void noServer()
    {
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost, 0));
        const quint16 port = closed.serverPort();
        closed.close();
        client->setBaseUrl(QUrl(QStringLiteral("http://127.0.0.1:%1/v2/").arg(port)));
        QVERIFY(client->startAnimation(request()));
        QTRY_COMPARE(result.failed, 1);
        QCOMPARE(result.message, QStringLiteral("Não foi possível falar com o PixelLab. Verifique a internet."));
    }
};

QTEST_MAIN(TstPixelLabClient)
#include "tst_pixellabclient.moc"
