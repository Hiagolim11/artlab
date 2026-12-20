#include <QtTest>

#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "PixelLab.h"
#include "Skeleton.h"

namespace {

QImage sample(int w, int h, QRgb c = qRgba(200, 40, 40, 255))
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    for (int y = h / 4; y < h - h / 4; ++y)
        for (int x = w / 4; x < w - w / 4; ++x)
            img.setPixel(x, y, c);
    return img;
}

QByteArray pngBase64(const QImage& img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return bytes.toBase64();
}

QJsonObject imageJson(const QImage& img, bool dataPrefix = false)
{
    QString b64 = QString::fromLatin1(pngBase64(img));
    if (dataPrefix)
        b64.prepend(QStringLiteral("data:image/png;base64,"));
    return QJsonObject{{"type", "base64"}, {"base64", b64}, {"format", "png"}};
}

bool sameImage(const QImage& a, const QImage& b)
{
    return a.convertToFormat(QImage::Format_ARGB32) == b.convertToFormat(QImage::Format_ARGB32);
}

} // namespace

class TstPixelLab : public QObject
{
    Q_OBJECT

private slots:
    void limitsV3()
    {
        QVERIFY(checkAnimationRequest(PixelLabModel::TextV3, QSize(64, 64), 8).isEmpty());
        QVERIFY(checkAnimationRequest(PixelLabModel::TextV3, QSize(64, 64), 7).contains(QStringLiteral("par")));
        QVERIFY(checkAnimationRequest(PixelLabModel::TextV3, QSize(64, 64), 18).contains(QStringLiteral("par")));
        QVERIFY(checkAnimationRequest(PixelLabModel::TextV3, QSize(257, 10), 8).contains(QStringLiteral("256")));
        QCOMPARE(checkAnimationRequest(PixelLabModel::TextV3, QSize(256, 256), 10),
                 QStringLiteral("Quadros demais para esse tamanho no modelo v3: diminua os quadros."));
        QVERIFY(checkAnimationRequest(PixelLabModel::TextV3, QSize(256, 256), 8).isEmpty());
        const PixelLabLimits l = pixelLabLimits(PixelLabModel::TextV3);
        QCOMPARE(l.minFrames, 4);
        QCOMPARE(l.maxFrames, 16);
        QCOMPARE(l.step, 2);
        QCOMPARE(l.maxSide, 256);
        QCOMPARE(l.pixelBudget, qint64(524288));
    }

    void limitsPixMiniMax()
    {
        QVERIFY(checkAnimationRequest(PixelLabModel::PixMiniMax, QSize(64, 64), 40).isEmpty());
        QCOMPARE(checkAnimationRequest(PixelLabModel::PixMiniMax, QSize(64, 64), 42),
                 QStringLiteral("O PixMiniMax pede de 4 a 40 quadros, em múltiplo de 4."));
        QVERIFY(checkAnimationRequest(PixelLabModel::PixMiniMax, QSize(64, 64), 6).contains(QStringLiteral("múltiplo de 4")));
        QCOMPARE(checkAnimationRequest(PixelLabModel::PixMiniMax, QSize(300, 20), 8),
                 QStringLiteral("O personagem tem que caber em 256×256 px."));
        const PixelLabLimits l = pixelLabLimits(PixelLabModel::PixMiniMax);
        QCOMPARE(l.step, 4);
        QCOMPARE(l.maxFrames, 40);
        QCOMPARE(l.pixelBudget, qint64(0));
    }

    void bodyV3()
    {
        AnimationRequest r;
        r.model = PixelLabModel::TextV3;
        r.firstFrame = sample(32, 40);
        r.action = QStringLiteral("walking");
        r.frames = 8;
        r.enhance = true;
        QCOMPARE(endpointPath(r.model), QStringLiteral("animate-with-text-v3"));
        const QJsonObject o = QJsonDocument::fromJson(requestBody(r)).object();
        const QJsonObject ff = o.value("first_frame").toObject();
        QCOMPARE(ff.value("type").toString(), QStringLiteral("base64"));
        QCOMPARE(ff.value("format").toString(), QStringLiteral("png"));
        QImage decoded;
        QVERIFY(decoded.loadFromData(QByteArray::fromBase64(ff.value("base64").toString().toLatin1()), "PNG"));
        QVERIFY(sameImage(decoded, r.firstFrame));
        QCOMPARE(o.value("action").toString(), QStringLiteral("walking"));
        QCOMPARE(o.value("frame_count").toInt(), 8);
        QCOMPARE(o.value("no_background").toBool(), true);
        QCOMPARE(o.value("enhance_prompt").toBool(), true);
        QVERIFY(!o.contains("description"));
    }

    void bodyPixMiniMax()
    {
        AnimationRequest r;
        r.model = PixelLabModel::PixMiniMax;
        r.firstFrame = sample(16, 16);
        r.action = QStringLiteral("jumps and spins");
        r.frames = 12;
        QCOMPARE(endpointPath(r.model), QStringLiteral("animate-pixminimax"));
        const QJsonObject o = QJsonDocument::fromJson(requestBody(r)).object();
        QVERIFY(o.value("first_frame").isObject());
        QCOMPARE(o.value("description").toString(), QStringLiteral("jumps and spins"));
        QCOMPARE(o.value("frame_count").toInt(), 12);
        QCOMPARE(o.value("no_background").toBool(), true);
        QCOMPARE(o.value("enhance_prompt").toBool(), false);
        QVERIFY(!o.contains("action"));
    }

    void estimateCost()
    {
        const QSize s(64, 64);
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 4), std::optional<double>(1));
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 8), std::optional<double>(1));
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 16), std::optional<double>(2));
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 24), std::optional<double>(4));
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 32), std::optional<double>(5));
        QCOMPARE(estimatedGenerations(PixelLabModel::PixMiniMax, s, 40), std::optional<double>(6));
        QVERIFY(!estimatedGenerations(PixelLabModel::PixMiniMax, QSize(200, 200), 8).has_value());
        QVERIFY(!estimatedGenerations(PixelLabModel::TextV3, s, 8).has_value());
    }

    void parseSubmit()
    {
        QString err;
        const auto job = parseJob(R"({"background_job_id":"j1","status":"processing"})", PixelLabModel::TextV3, &err);
        QVERIFY2(job.has_value(), qPrintable(err));
        QCOMPARE(job->id, QStringLiteral("j1"));
        QCOMPARE(job->status, QStringLiteral("processing"));
        QVERIFY(job->images.empty());
        QVERIFY(!job->charged.has_value());
    }

    void parseCompletedV3()
    {
        const QImage a = sample(32, 32, qRgba(255, 0, 0, 255));
        const QImage b = sample(32, 32, qRgba(0, 255, 0, 255));
        const QJsonObject o{
            {"id", "j1"},
            {"status", "completed"},
            {"usage", QJsonObject{{"type", "generations"}, {"generations", 1}}},
            {"last_response", QJsonObject{{"images", QJsonArray{imageJson(a), imageJson(b, true)}}}}};
        QString err;
        const auto job = parseJob(QJsonDocument(o).toJson(), PixelLabModel::TextV3, &err);
        QVERIFY2(job.has_value(), qPrintable(err));
        QCOMPARE(job->id, QStringLiteral("j1"));
        QCOMPARE(job->status, QStringLiteral("completed"));
        QCOMPARE(int(job->images.size()), 2);
        QVERIFY(sameImage(job->images[0], a));
        QVERIFY(sameImage(job->images[1], b));
        QCOMPARE(job->charged, std::optional<double>(1));
    }

    void parseCompletedPixMiniMaxDropsInput()
    {
        const QImage in = sample(16, 16, qRgba(1, 2, 3, 255));
        const QImage f1 = sample(16, 16, qRgba(10, 20, 30, 255));
        const QImage f2 = sample(16, 16, qRgba(40, 50, 60, 255));
        const QJsonObject o{
            {"id", "j2"},
            {"status", "completed"},
            {"last_response", QJsonObject{{"images", QJsonArray{imageJson(in), imageJson(f1), imageJson(f2)}}}}};
        QString err;
        const auto job = parseJob(QJsonDocument(o).toJson(), PixelLabModel::PixMiniMax, &err);
        QVERIFY2(job.has_value(), qPrintable(err));
        QCOMPARE(int(job->images.size()), 2);
        QVERIFY(sameImage(job->images[0], f1));
        QVERIFY(sameImage(job->images[1], f2));
    }

    void parseFailed()
    {
        QString err;
        const auto job = parseJob(R"({"id":"j3","status":"failed","last_response":{"detail":"content policy"}})",
                                  PixelLabModel::TextV3, &err);
        QVERIFY2(job.has_value(), qPrintable(err));
        QCOMPARE(job->status, QStringLiteral("failed"));
        QCOMPARE(job->detail, QStringLiteral("content policy"));
    }

    void parseGarbage()
    {
        QString err;
        QVERIFY(!parseJob("not json", PixelLabModel::TextV3, &err).has_value());
        QVERIFY(!err.isEmpty());
    }

    void parseBalanceExample()
    {
        QString err;
        const auto b = parseBalance(
            R"({"credits":{"type":"usd","usd":10.5},"subscription":{"type":"generations","status":"active","plan":"Tier 2: Pixel Artisan","generations":450,"total":2000}})",
            &err);
        QVERIFY2(b.has_value(), qPrintable(err));
        QCOMPARE(b->remaining, 450.0);
        QCOMPARE(b->total, 2000.0);
        QCOMPARE(b->usd, 10.5);
        QCOMPARE(b->plan, QStringLiteral("Tier 2: Pixel Artisan"));
        QCOMPARE(b->status, QStringLiteral("active"));
    }

    void estimateSkeletonBodyHasImage()
    {
        QImage img(24, 32, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
        img.setPixel(3, 4, qRgba(10, 200, 30, 255));
        const QJsonObject o = QJsonDocument::fromJson(estimateSkeletonBody(img)).object();
        QCOMPARE(o.keys(), QStringList{QStringLiteral("image")});
        const QJsonObject image = o.value("image").toObject();
        QCOMPARE(image.value("type").toString(), QStringLiteral("base64"));
        QCOMPARE(image.value("format").toString(), QStringLiteral("png"));
        QImage back;
        QVERIFY(back.loadFromData(QByteArray::fromBase64(image.value("base64").toString().toLatin1())));
        QCOMPARE(back.size(), img.size());
        QCOMPARE(back.convertToFormat(QImage::Format_ARGB32).pixel(3, 4), img.pixel(3, 4));
    }

    void parseSkeletonEstimateToPixels()
    {
        const QByteArray json = R"({"usage":{"type":"generations","generations":0.1},"keypoints":[)"
                                R"({"x":0.5,"y":0.25,"label":"NOSE","z_index":0},)"
                                R"({"x":1.0,"y":1.0,"label":"RIGHT ARM","z_index":1},)"
                                R"({"x":0.1,"y":0.1,"label":"TAIL","z_index":0}]})";
        QString error;
        const std::optional<SkeletonEstimate> e = parseSkeletonEstimate(json, QSize(40, 60), &error);
        QVERIFY2(e.has_value(), qPrintable(error));
        QCOMPARE(e->joints[size_t(SkeletonJoint::Nose)], std::optional(QPoint(20, 15)));
        QCOMPARE(e->joints[size_t(SkeletonJoint::RightArm)], std::optional(QPoint(39, 59)));
        QVERIFY(!e->joints[size_t(SkeletonJoint::LeftEar)].has_value());
        QVERIFY(e->charged.has_value());
        QCOMPARE(*e->charged, 0.1);
        QCOMPARE(kSkeletonEstimateCost, 0.1);
    }

    void parseSkeletonEstimateEmpty()
    {
        const QString message = QStringLiteral("O PixelLab não achou o esqueleto nesse quadro.");
        QString error;
        QVERIFY(!parseSkeletonEstimate(R"({"keypoints":[]})", QSize(40, 60), &error).has_value());
        QCOMPARE(error, message);
        error.clear();
        QVERIFY(!parseSkeletonEstimate(R"({"keypoints":[{"x":0.5,"y":0.5,"label":"TAIL"}]})", QSize(40, 60), &error));
        QCOMPARE(error, message);
        error.clear();
        QVERIFY(!parseSkeletonEstimate("lixo", QSize(40, 60), &error).has_value());
        QCOMPARE(error, message);
    }

    void httpErrors()
    {
        QCOMPARE(pixelLabHttpError(401, {}),
                 QStringLiteral("A chave do PixelLab não foi aceita. Confira em Preferências › IA."));
        QCOMPARE(pixelLabHttpError(402, {}), QStringLiteral("Seu plano do PixelLab está sem gerações."));
        QCOMPARE(pixelLabHttpError(429, {}),
                 QStringLiteral("O PixelLab já está fazendo outra tarefa sua. Espere ela terminar."));
        QCOMPARE(pixelLabHttpError(422, R"({"detail":"frame_count must be even"})"),
                 QStringLiteral("O PixelLab recusou o pedido: frame_count must be even"));
        QCOMPARE(pixelLabHttpError(500, {}), QStringLiteral("O PixelLab respondeu com erro (código 500)."));
    }
};

QTEST_GUILESS_MAIN(TstPixelLab)
#include "tst_pixellab.moc"
