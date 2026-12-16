#include <QtTest>

#include "Composite.h"
#include "Sprite.h"

class TstComposite : public QObject
{
    Q_OBJECT
private slots:
    void emptyFrameIsTransparent()
    {
        auto s = Sprite::create(2, 2);
        const QImage out = compositeFrame(*s, 0);
        QCOMPARE(out.size(), QSize(2, 2));
        QCOMPARE(out.format(), QImage::Format_ARGB32);
        QCOMPARE(out.pixel(0, 0), 0u);
    }

    void hiddenLayerIsSkipped()
    {
        auto s = Sprite::create(1, 1);
        s->ensureCel(0, 0).setPixel(0, 0, qRgba(0, 255, 0, 255));
        s->addLayer(QStringLiteral("B"));
        s->ensureCel(1, 0).setPixel(0, 0, qRgba(255, 0, 0, 255));
        s->layer(1).visible = false;
        QCOMPARE(compositeFrame(*s, 0).pixel(0, 0), qRgba(0, 255, 0, 255));
    }

    void topLayerOpacityBlends()
    {
        auto s = Sprite::create(1, 1);
        s->ensureCel(0, 0).setPixel(0, 0, qRgba(0, 0, 255, 255));
        s->addLayer(QStringLiteral("B"));
        s->ensureCel(1, 0).setPixel(0, 0, qRgba(255, 0, 0, 255));
        s->layer(1).opacityPercent = 50;
        const QRgb p = compositeFrame(*s, 0).pixel(0, 0);
        QVERIFY2(qAbs(qRed(p) - 128) <= 1, qPrintable(QString::number(qRed(p))));
        QVERIFY2(qAbs(qBlue(p) - 127) <= 1, qPrintable(QString::number(qBlue(p))));
        QCOMPARE(qAlpha(p), 255);
    }

    void translucentPixelKeepsColor()
    {
        auto s = Sprite::create(1, 1);
        s->ensureCel(0, 0).setPixel(0, 0, qRgba(200, 100, 50, 128));
        const QRgb p = compositeFrame(*s, 0).pixel(0, 0);
        QCOMPARE(qAlpha(p), 128);
        QVERIFY(qAbs(qRed(p) - 200) <= 1);
        QVERIFY(qAbs(qGreen(p) - 100) <= 1);
    }
};

QTEST_MAIN(TstComposite)
#include "tst_composite.moc"
