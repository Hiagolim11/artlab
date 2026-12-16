#include <QtTest>

#include "Brush.h"
#include "Symmetry.h"

using Points = QList<QPoint>;

namespace {
QSet<QPoint> asSet(const Points& p)
{
    return QSet<QPoint>(p.begin(), p.end());
}
} // namespace

class TstBrush : public QObject
{
    Q_OBJECT
private slots:
    void footprintSizeOne() { QCOMPARE(brushFootprint(1, BrushShape::Square), (Points{{0, 0}})); }

    void squareThreeIsNine()
    {
        const auto f = brushFootprint(3, BrushShape::Square);
        QCOMPARE(f.size(), 9);
        QVERIFY(f.contains({-1, -1}) && f.contains({1, 1}));
    }

    void evenSizeAnchorsAtTopLeftOfCenter()
    {
        QCOMPARE(asSet(brushFootprint(2, BrushShape::Square)), (QSet<QPoint>{{0, 0}, {1, 0}, {0, 1}, {1, 1}}));
        const auto four = brushFootprint(4, BrushShape::Square);
        QVERIFY(four.contains({-1, -1}) && four.contains({2, 2}) && !four.contains({-2, 0}));
    }

    void roundSizes()
    {
        QCOMPARE(asSet(brushFootprint(3, BrushShape::Round)), (QSet<QPoint>{{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}}));
        QCOMPARE(brushFootprint(4, BrushShape::Round).size(), 12);
        QCOMPARE(brushFootprint(5, BrushShape::Round).size(), 21);
        QVERIFY(!brushFootprint(5, BrushShape::Round).contains({-2, -2}));
        QCOMPARE(brushFootprint(1, BrushShape::Round).size(), 1);
        QCOMPARE(brushFootprint(2, BrushShape::Round).size(), 4);
    }

    void sizeIsClamped()
    {
        QCOMPARE(brushFootprint(0, BrushShape::Square).size(), 1);
        QCOMPARE(brushFootprint(99, BrushShape::Square).size(), 32 * 32);
    }

    void mirrorHorizontalAtCenter()
    {
        SymmetryOptions s;
        s.horizontal = true;
        QCOMPARE(symmetricPixels({2, 5}, s, {16, 16}), (Points{{2, 5}, {13, 5}}));
    }

    void mirrorVerticalAtCenter()
    {
        SymmetryOptions s;
        s.vertical = true;
        QCOMPARE(symmetricPixels({2, 5}, s, {16, 12}), (Points{{2, 5}, {2, 6}}));
    }

    void mirrorBoth()
    {
        SymmetryOptions s;
        s.horizontal = s.vertical = true;
        const auto p = symmetricPixels({2, 5}, s, {16, 16});
        QCOMPARE(p.size(), 4);
        QCOMPARE(p.first(), QPoint(2, 5));
        QVERIFY(p.contains({13, 10}) && p.contains({13, 5}) && p.contains({2, 10}));
    }

    void noSymmetryReturnsPoint() { QCOMPARE(symmetricPixels({3, 4}, {}, {16, 16}), (Points{{3, 4}})); }

    void axisOnPixelColumnHasNoDuplicate()
    {
        SymmetryOptions s;
        s.horizontal = true;
        s.axisX2 = 15;
        QCOMPARE(symmetricPixels({7, 0}, s, {16, 16}), (Points{{7, 0}}));
        QCOMPARE(symmetricPixels({6, 0}, s, {16, 16}), (Points{{6, 0}, {8, 0}}));
    }

    void stampClipsAtBorderAndReportsRect()
    {
        QImage img(8, 8, QImage::Format_ARGB32);
        img.fill(0);
        BrushOptions b;
        b.size = 3;
        const QRect r = stampPixels(img, {{0, 0}}, b, {}, qRgba(255, 0, 0, 255));
        QCOMPARE(r, QRect(0, 0, 2, 2));
        QCOMPARE(img.pixel(1, 1), qRgba(255, 0, 0, 255));
        QCOMPARE(img.pixel(2, 2), 0u);
    }

    void stampSkipsSameColor()
    {
        QImage img(4, 4, QImage::Format_ARGB32);
        img.fill(qRgba(255, 0, 0, 255));
        QVERIFY(stampPixels(img, {{1, 1}}, {}, {}, qRgba(255, 0, 0, 255)).isEmpty());
    }

    void stampAppliesSymmetry()
    {
        QImage img(16, 16, QImage::Format_ARGB32);
        img.fill(0);
        SymmetryOptions s;
        s.horizontal = true;
        const QRect r = stampPixels(img, {{1, 1}, {2, 1}}, {}, s, qRgba(0, 0, 255, 255));
        QCOMPARE(r, QRect(1, 1, 14, 1));
        QCOMPARE(img.pixel(14, 1), qRgba(0, 0, 255, 255));
        QCOMPARE(img.pixel(13, 1), qRgba(0, 0, 255, 255));
    }
};

QTEST_MAIN(TstBrush)
#include "tst_brush.moc"
