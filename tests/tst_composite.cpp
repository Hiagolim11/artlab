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
    void regionMatchesFullComposite()
    {
        auto s = Sprite::create(8, 8);
        s->ensureCel(0, 0).setPixel(1, 1, qRgba(0, 0, 255, 255));
        s->addLayer(QStringLiteral("B"));
        s->ensureCel(1, 0).setPixel(2, 2, qRgba(255, 0, 0, 255));
        s->layer(1).opacityPercent = 50;
        QImage target = compositeFrame(*s, 0);
        s->ensureCel(1, 0).setPixel(1, 1, qRgba(0, 255, 0, 255));
        compositeRegion(target, *s, 0, QRect(1, 1, 1, 1));
        QCOMPARE(target, compositeFrame(*s, 0));
    }

    void regionLeavesOutsideUntouched()
    {
        auto s = Sprite::create(8, 8);
        QImage target(8, 8, QImage::Format_ARGB32);
        target.fill(qRgba(0, 255, 0, 255));
        compositeRegion(target, *s, 0, QRect(0, 0, 2, 2));
        QCOMPARE(target.pixel(5, 5), qRgba(0, 255, 0, 255));
        QCOMPARE(target.pixel(1, 1), 0u);
    }

    void colorAtReturnsVisibleColor()
    {
        auto s = Sprite::create(4, 4);
        s->ensureCel(0, 0).setPixel(1, 1, qRgba(0, 0, 255, 255));
        s->addLayer(QStringLiteral("B"));
        s->ensureCel(1, 0).setPixel(1, 1, qRgba(255, 0, 0, 255));
        s->layer(1).visible = false;
        QCOMPARE(colorAt(*s, 0, {1, 1}), std::optional<QRgb>(qRgba(0, 0, 255, 255)));
        QCOMPARE(colorAt(*s, 0, {0, 0}), std::optional<QRgb>(0u));
        QVERIFY(!colorAt(*s, 0, {4, 0}));
    }
};


QTEST_MAIN(TstComposite)
#include "tst_composite.moc"
