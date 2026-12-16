#include <QtTest>

#include "Onion.h"
#include "Sprite.h"

class TstOnion : public QObject
{
    Q_OBJECT
    static OnionSettings settings(int opacity, int before, int after)
    {
        OnionSettings o;
        o.opacityPercent = opacity;
        o.before = before;
        o.after = after;
        return o;
    }

private slots:
    void disabledIsEmpty()
    {
        OnionSettings o;
        o.enabled = false;
        QVERIFY(onionFrames(o, 3, 6).isEmpty());
    }

    void defaultOneBeforeOneAfter()
    {
        const QList<OnionFrame> expected{{2, kOnionBefore, 30}, {4, kOnionAfter, 30}};
        QCOMPARE(onionFrames(OnionSettings{}, 3, 6), expected);
    }

    void fadesWithDistance()
    {
        const QList<OnionFrame> expected{{2, kOnionBefore, 20}, {3, kOnionBefore, 40}, {4, kOnionBefore, 60}};
        QCOMPARE(onionFrames(settings(60, 3, 0), 5, 8), expected);
    }

    void farthestFirstBothSides()
    {
        const QList<OnionFrame> expected{
            {2, kOnionBefore, 25}, {6, kOnionAfter, 25}, {3, kOnionBefore, 50}, {5, kOnionAfter, 50}};
        QCOMPARE(onionFrames(settings(50, 2, 2), 4, 8), expected);
    }

    void clampsAtEdges()
    {
        const QList<OnionFrame> expected{{1, kOnionAfter, 30}};
        QCOMPARE(onionFrames(settings(30, 3, 3), 0, 2), expected);
        QVERIFY(onionFrames(settings(30, 3, 3), 0, 1).isEmpty());
    }

    void silhouetteKeepsAlpha()
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, qRgba(10, 20, 30, 128));
        img.setPixel(1, 0, 0);
        const QImage s = onionSilhouette(img, kOnionBefore);
        QCOMPARE(s.format(), QImage::Format_ARGB32);
        QCOMPARE(s.pixel(0, 0), qRgba(0xe0, 0x43, 0x4f, 128));
        QCOMPARE(qAlpha(s.pixel(1, 0)), 0);
    }
};

QTEST_MAIN(TstOnion)
#include "tst_onion.moc"
