#include <QtTest>

#include "Blend.h"
#include "Composite.h"
#include "Sprite.h"

class TstComposite : public QObject
{
    Q_OBJECT
private slots:
    static std::unique_ptr<Sprite> twoLayers(QRgb bottom, QRgb top, BlendMode mode)
    {
        auto s = Sprite::create(1, 1);
        s->ensureCel(0, 0).setPixel(0, 0, bottom);
        s->addLayer(QStringLiteral("B"));
        s->ensureCel(1, 0).setPixel(0, 0, top);
        s->layer(1).blend = mode;
        return s;
    }
    static bool near(QRgb p, int r, int g, int b)
    {
        return qAbs(qRed(p) - r) <= 1 && qAbs(qGreen(p) - g) <= 1 && qAbs(qBlue(p) - b) <= 1 && qAlpha(p) == 255;
    }

    void multiplyDarkens()
    {
        auto s = twoLayers(qRgb(200, 100, 50), qRgb(128, 128, 128), BlendMode::Multiply);
        const QRgb p = compositeFrame(*s, 0).pixel(0, 0);
        QVERIFY2(near(p, 100, 50, 25), qPrintable(QColor(p).name()));
    }

    void screenLightens()
    {
        auto s = twoLayers(qRgb(200, 100, 50), qRgb(128, 128, 128), BlendMode::Screen);
        const QRgb p = compositeFrame(*s, 0).pixel(0, 0);
        QVERIFY2(near(p, 228, 178, 153), qPrintable(QColor(p).name()));
    }

    void blendOverTransparentIsNormal()
    {
        auto s = twoLayers(0, qRgb(128, 64, 32), BlendMode::Multiply);
        QCOMPARE(compositeFrame(*s, 0).pixel(0, 0), qRgb(128, 64, 32));
        QCOMPARE(blendFromKey(blendKey(BlendMode::Addition)), BlendMode::Addition);
        QCOMPARE(blendFromKey(QStringLiteral("nada")), BlendMode::Normal);
        QCOMPARE(blendName(BlendMode::Multiply), QStringLiteral("Multiplicar"));
        QCOMPARE(kBlendModeCount, 13);
    }

    // 0: azul solta; 1: verde e 2: vermelho no grupo 3.
    static std::unique_ptr<Sprite> grouped()
    {
        auto s = Sprite::create(1, 1);
        s->ensureCel(0, 0).setPixel(0, 0, qRgb(0, 0, 255));
        s->addLayer(QStringLiteral("verde"));
        s->ensureCel(1, 0).setPixel(0, 0, qRgb(0, 255, 0));
        s->addLayer(QStringLiteral("vermelho"));
        s->ensureCel(2, 0).setPixel(0, 0, qRgb(255, 0, 0));
        s->addLayer(QStringLiteral("grupo"));
        auto snap = s->layersSnapshot();
        snap[3].info.group = true;
        snap[3].info.groupId = 1;
        snap[1].info.groupId = 1;
        snap[2].info.groupId = 1;
        s->restoreLayers(snap);
        return s;
    }

    void hiddenGroupHidesMembers()
    {
        auto s = grouped();
        QCOMPARE(compositeFrame(*s, 0).pixel(0, 0), qRgb(255, 0, 0));
        s->layer(3).visible = false;
        QCOMPARE(compositeFrame(*s, 0).pixel(0, 0), qRgb(0, 0, 255));
        QCOMPARE(colorAt(*s, 0, {0, 0}).value(), qRgb(0, 0, 255));
    }

    void groupOpacityAppliesToWhole()
    {
        auto s = grouped();
        s->layer(3).opacityPercent = 50;
        const QRgb p = compositeFrame(*s, 0).pixel(0, 0);
        // O grupo é juntado antes (vermelho cobre o verde) e entra a 50%: nada de verde.
        QVERIFY2(near(p, 128, 0, 127), qPrintable(QColor(p).name()));
        s->layer(3).opacityPercent = 100;
        s->layer(3).blend = BlendMode::Multiply;
        QCOMPARE(compositeFrame(*s, 0).pixel(0, 0), qRgb(0, 0, 0)); // vermelho × azul
    }

    void includeHiddenShowsHiddenGroup()
    {
        auto s = grouped();
        s->layer(3).visible = false;
        QCOMPARE(compositeFrame(*s, 0, true).pixel(0, 0), qRgb(255, 0, 0));
    }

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
