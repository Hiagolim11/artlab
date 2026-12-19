#include <QtTest>

#include "Reference.h"
#include "Sprite.h"

namespace {

QImage solid(int w, int h, QRgb c)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(c);
    return img;
}

const QRgb kRed = qRgba(255, 0, 0, 255);
const QRgb kBlue = qRgba(0, 0, 255, 255);

} // namespace

class TstReference : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;

private slots:
    void rectFitsSprite()
    {
        QCOMPARE(referenceRect(QSize(200, 100), QSize(64, 64)), QRectF(0, 16, 64, 32));
        QCOMPARE(referenceRect(QSize(16, 16), QSize(64, 32)), QRectF(16, 0, 32, 32));
    }

    void colorFromTopVisibleReference()
    {
        auto sp = Sprite::create(4, 4);
        sp->layer(0).referenceImage = solid(2, 2, kRed);
        const int top = sp->addLayer(QStringLiteral("azul"));
        QImage blue = solid(2, 2, kBlue);
        blue.setPixel(0, 0, qRgba(0, 0, 0, 0));
        sp->layer(top).referenceImage = blue;
        sp->layer(top).opacityPercent = 50; // a cor vem da imagem, sem a opacidade
        QCOMPARE(referenceColorAt(*sp, QPointF(3, 3)), std::optional<QRgb>(kBlue));
        QCOMPARE(referenceColorAt(*sp, QPointF(0.5, 0.5)), std::optional<QRgb>(kRed));
        sp->layer(top).visible = false;
        QCOMPARE(referenceColorAt(*sp, QPointF(3, 3)), std::optional<QRgb>(kRed));
        QCOMPARE(referenceColorAt(*sp, QPointF(-1, 0)), std::nullopt);

        // Imagem larga: só a faixa do meio (y de 1 a 3) tem referência.
        auto wide = Sprite::create(4, 4);
        wide->layer(0).referenceImage = solid(4, 2, kRed);
        QCOMPARE(referenceColorAt(*wide, QPointF(1, 0.5)), std::nullopt);
        QCOMPARE(referenceColorAt(*wide, QPointF(1, 2)), std::optional<QRgb>(kRed));
    }

    void referenceInHiddenGroupIsHidden()
    {
        auto sp = Sprite::create(4, 4);
        sp->layer(0).referenceImage = solid(2, 2, kRed);
        sp->addLayer(QStringLiteral("grupo"));
        auto snap = sp->layersSnapshot();
        snap[1].info.group = true;
        snap[1].info.groupId = 1;
        snap[0].info.groupId = 1;
        sp->restoreLayers(snap);
        QCOMPARE(referenceColorAt(*sp, QPointF(1, 1)), std::optional<QRgb>(kRed));
        sp->layer(1).visible = false;
        QCOMPARE(referenceColorAt(*sp, QPointF(1, 1)), std::nullopt);
    }

    void referenceBehindOnlyBelowNormal()
    {
        auto sp = Sprite::create(4, 4);
        sp->layer(0).referenceImage = solid(2, 2, kRed);
        sp->addLayer(QStringLiteral("normal"));
        const int top = sp->addLayer(QStringLiteral("ref"));
        sp->layer(top).referenceImage = solid(2, 2, kBlue);
        QVERIFY(referenceBehind(*sp, 0));
        QVERIFY(!referenceBehind(*sp, 1));
        QVERIFY(!referenceBehind(*sp, 2));
    }

    void loadScalesHugeImage()
    {
        const QString big = dir.filePath(QStringLiteral("grande.png"));
        QVERIFY(solid(5000, 100, kRed).save(big));
        QString error;
        const QImage img = loadReferenceImage(big, &error);
        QVERIFY2(!img.isNull(), qPrintable(error));
        QCOMPARE(img.size(), QSize(4096, 82));
        QCOMPARE(img.format(), QImage::Format_ARGB32);

        const QString text = dir.filePath(QStringLiteral("nao-e-imagem.png"));
        QFile f(text);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("isto não é uma imagem");
        f.close();
        QVERIFY(loadReferenceImage(text, &error).isNull());
        QVERIFY(!error.isEmpty());
    }
};

QTEST_MAIN(TstReference)
#include "tst_reference.moc"
