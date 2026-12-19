#include <QtTest>

#include "SpriteSlices.h"

class TstSlices : public QObject
{
    Q_OBJECT

    static SpriteSlice make(QRect bounds, std::optional<QRect> center = std::nullopt,
                            std::optional<QPoint> pivot = std::nullopt)
    {
        SpriteSlice s;
        s.name = QStringLiteral("s");
        s.bounds = bounds;
        s.center = center;
        s.pivot = pivot;
        return s;
    }

private slots:
    void clampCutsToSprite()
    {
        const auto cut = clampSlice(make(QRect(-2, 3, 6, 4)), QSize(16, 16));
        QVERIFY(cut);
        QCOMPARE(cut->bounds, QRect(0, 3, 4, 4));
        QVERIFY(!clampSlice(make(QRect(20, 0, 4, 4)), QSize(16, 16)));
        QVERIFY(!clampSlice(make(QRect(2, 2, 0, 4)), QSize(16, 16)));
    }

    void clampDropsEmptyCenter()
    {
        const auto outside = clampSlice(make(QRect(2, 2, 4, 4), QRect(5, 5, 2, 2)), QSize(16, 16));
        QVERIFY(outside);
        QVERIFY(!outside->center);
        const auto big = clampSlice(make(QRect(2, 2, 4, 4), QRect(1, 1, 10, 10)), QSize(16, 16));
        QVERIFY(big && big->center);
        QCOMPARE(*big->center, QRect(1, 1, 3, 3));
    }

    void clampKeepsPivotOnFarEdge()
    {
        const auto edge = clampSlice(make(QRect(2, 2, 4, 4), std::nullopt, QPoint(4, 4)), QSize(16, 16));
        QVERIFY(edge && edge->pivot);
        QCOMPARE(*edge->pivot, QPoint(4, 4));
        const auto out = clampSlice(make(QRect(2, 2, 4, 4), std::nullopt, QPoint(7, -2)), QSize(16, 16));
        QVERIFY(out && out->pivot);
        QCOMPARE(*out->pivot, QPoint(4, 0));
    }

    void moveShiftsCenterAndPivot()
    {
        const auto moved =
            moveSlice(make(QRect(2, 2, 6, 6), QRect(2, 2, 2, 2), QPoint(3, 6)), QPoint(-4, 0), QSize(12, 16));
        QVERIFY(moved);
        QCOMPARE(moved->bounds, QRect(0, 2, 4, 6));
        QVERIFY(moved->center && moved->pivot);
        QCOMPARE(*moved->center, QRect(0, 2, 2, 2));
        QCOMPARE(*moved->pivot, QPoint(1, 6)); // no sprite: (5,8) → (1,8); relativo ao canto (0,2)
        QVERIFY(!moveSlice(make(QRect(10, 10, 4, 4)), QPoint(0, 0), QSize(8, 8)));
    }

    void scaleRoundsToAtLeastOnePixel()
    {
        const SpriteSlice up =
            scaleSlice(make(QRect(2, 2, 4, 4), QRect(1, 1, 2, 2), QPoint(2, 4)), QSize(16, 16), QSize(32, 32));
        QCOMPARE(up.bounds, QRect(4, 4, 8, 8));
        QVERIFY(up.center && up.pivot);
        QCOMPARE(*up.center, QRect(2, 2, 4, 4));
        QCOMPARE(*up.pivot, QPoint(4, 8));
        const SpriteSlice down = scaleSlice(make(QRect(1, 1, 2, 2)), QSize(16, 16), QSize(4, 4));
        QCOMPARE(down.bounds, QRect(0, 0, 1, 1));
    }

    void defaultColorsCycle()
    {
        QVERIFY(defaultSliceColor(0) != defaultSliceColor(1));
        QCOMPARE(defaultSliceColor(8), defaultSliceColor(0));
    }
};

QTEST_MAIN(TstSlices)
#include "tst_slices.moc"
