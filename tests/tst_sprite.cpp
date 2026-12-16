#include <QtTest>

#include "NewSprite.h"
#include "Sprite.h"

class TstSprite : public QObject
{
    Q_OBJECT
private slots:
    void createRejectsInvalidSizes()
    {
        QVERIFY(!Sprite::create(0, 10));
        QVERIFY(!Sprite::create(10, -1));
        QVERIFY(!Sprite::create(2049, 10));
        QVERIFY(!Sprite::create(10, 2049));
        QVERIFY(Sprite::create(2048, 1));
        QVERIFY(Sprite::create(1, 2048));
    }

    void newSpriteHasOneLayerOneFrame()
    {
        auto s = Sprite::create(16, 8);
        QVERIFY(s);
        QCOMPARE(s->size(), QSize(16, 8));
        QCOMPARE(s->width(), 16);
        QCOMPARE(s->height(), 8);
        QCOMPARE(s->layerCount(), 1);
        QCOMPARE(s->frameCount(), 1);
        QCOMPARE(s->layer(0).name, QStringLiteral("Camada 1"));
        QVERIFY(s->layer(0).visible);
        QVERIFY(!s->layer(0).locked);
        QCOMPARE(s->layer(0).opacityPercent, 100);
        QCOMPARE(s->frame(0).durationMs, 100);
        QVERIFY(s->cel(0, 0).isNull());
        QCOMPARE(s->palette().colors().size(), 32);
        QCOMPARE(s->palette().colors().at(0), qRgba(0, 0, 0, 255));
        QCOMPARE(s->palette().colors().at(13), qRgba(0xf2, 0xa4, 0x3c, 255));
        QCOMPARE(s->palette().colors().at(31), qRgba(0x8f, 0x7a, 0xa8, 255));
        QCOMPARE(s->onion().before, 1);
        QCOMPARE(s->onion().after, 1);
        QCOMPARE(s->onion().opacityPercent, 30);
        QVERIFY(s->onion().enabled);
    }

    void ensureCelCreatesTransparentArgb32()
    {
        auto s = Sprite::create(4, 4);
        QImage& c = s->ensureCel(0, 0);
        QCOMPARE(c.format(), QImage::Format_ARGB32);
        QCOMPARE(c.size(), QSize(4, 4));
        QCOMPARE(c.pixel(3, 3), 0u);
        c.setPixel(1, 1, qRgba(9, 8, 7, 255));
        QCOMPARE(s->cel(0, 0).pixel(1, 1), qRgba(9, 8, 7, 255));
    }

    void addLayerAndFrameGrowCelGrid()
    {
        auto s = Sprite::create(4, 4);
        QCOMPARE(s->addLayer(QStringLiteral("Topo")), 1);
        QCOMPARE(s->addFrame(250), 1);
        QCOMPARE(s->layerCount(), 2);
        QCOMPARE(s->frameCount(), 2);
        QCOMPARE(s->layer(1).name, QStringLiteral("Topo"));
        QVERIFY(s->cel(1, 1).isNull());
        QVERIFY(s->cel(0, 1).isNull());
        QCOMPARE(s->frame(1).durationMs, 250);
        s->ensureCel(1, 1);
        QVERIFY(!s->cel(1, 1).isNull());
    }

    void setCelRejectsWrongSize()
    {
        auto s = Sprite::create(4, 4);
        QVERIFY(!s->setCel(0, 0, QImage(5, 4, QImage::Format_ARGB32)));
        QVERIFY(s->cel(0, 0).isNull());
    }

    void setCelConvertsToArgb32AndAcceptsNull()
    {
        auto s = Sprite::create(2, 2);
        QImage rgb(2, 2, QImage::Format_RGB32);
        rgb.fill(qRgb(1, 2, 3));
        QVERIFY(s->setCel(0, 0, rgb));
        QCOMPARE(s->cel(0, 0).format(), QImage::Format_ARGB32);
        QCOMPARE(s->cel(0, 0).pixel(1, 1), qRgba(1, 2, 3, 255));
        QVERIFY(s->setCel(0, 0, QImage()));
        QVERIFY(s->cel(0, 0).isNull());
    }

    void createSpriteFillsBackground()
    {
        auto s = createSprite({8, 8, qRgba(10, 20, 30, 255)});
        QVERIFY(s);
        QCOMPARE(s->cel(0, 0).pixel(7, 7), qRgba(10, 20, 30, 255));
        auto t = createSprite({8, 8, std::nullopt});
        QVERIFY(t);
        QVERIFY(t->cel(0, 0).isNull());
        QVERIFY(!createSprite({0, 8, std::nullopt}));
    }
};

QTEST_GUILESS_MAIN(TstSprite)
#include "tst_sprite.moc"
