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
    const QRgb R = qRgba(200, 10, 10, 255);
    const QRgb B = qRgba(10, 10, 200, 255);
    const QRgb G = qRgba(10, 200, 10, 255);
    const QRgb S = qRgba(10, 200, 10, 128); // semitransparente

    // 3×2:  R . B
    //       G S .
    QImage tip() const
    {
        QImage img(3, 2, QImage::Format_ARGB32);
        img.fill(0);
        img.setPixel(0, 0, R);
        img.setPixel(2, 0, B);
        img.setPixel(0, 1, G);
        img.setPixel(1, 1, S);
        return img;
    }
    BrushOptions custom(const QImage& image) const
    {
        BrushOptions b;
        b.shape = BrushShape::Custom;
        b.image = image;
        return b;
    }
    static QHash<QPoint, QRgb> asMap(const QList<BrushDab>& dabs)
    {
        QHash<QPoint, QRgb> m;
        for (const BrushDab& d : dabs)
            m.insert(d.pixel, d.color);
        return m;
    }

private slots:
    void customFootprintSkipsTransparent()
    {
        QCOMPARE(asSet(brushFootprint(custom(tip()))), (QSet<QPoint>{{-1, 0}, {1, 0}, {-1, 1}, {0, 1}}));
    }

    void customAnchorsLikeSquare()
    {
        QImage full(3, 2, QImage::Format_ARGB32);
        full.fill(R);
        QCOMPARE(asSet(brushFootprint(custom(full))), (QSet<QPoint>{{-1, 0}, {0, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}));
    }

    void customWithoutImageIsSquare()
    {
        BrushOptions b = custom(QImage());
        b.size = 3;
        QCOMPARE(asSet(brushFootprint(b)), asSet(brushFootprint(3, BrushShape::Square)));
        BrushOptions round;
        round.size = 4;
        round.shape = BrushShape::Round;
        QCOMPARE(brushFootprint(round), brushFootprint(4, BrushShape::Round));
    }

    void dabsUseImageColors()
    {
        const QRgb K = qRgba(1, 2, 3, 255);
        const QHash<QPoint, QRgb> m = asMap(brushDabs({{5, 5}}, custom(tip()), {}, {16, 16}, false, K));
        QCOMPARE(m, (QHash<QPoint, QRgb>{{{4, 5}, R}, {{6, 5}, B}, {{4, 6}, G}, {{5, 6}, S}}));
        BrushOptions shapeOnly = custom(tip());
        shapeOnly.imageUsesColor = true;
        QCOMPARE(asMap(brushDabs({{5, 5}}, shapeOnly, {}, {16, 16}, false, K)),
                 (QHash<QPoint, QRgb>{{{4, 5}, K}, {{6, 5}, K}, {{4, 6}, K}, {{5, 6}, K}}));
        BrushOptions square;
        square.size = 2;
        QCOMPARE(asMap(brushDabs({{5, 5}}, square, {}, {16, 16}, false, K)),
                 (QHash<QPoint, QRgb>{{{5, 5}, K}, {{6, 5}, K}, {{5, 6}, K}, {{6, 6}, K}}));
    }

    void dabsMirrorImage()
    {
        SymmetryOptions sym;
        sym.horizontal = true;
        const QHash<QPoint, QRgb> m = asMap(brushDabs({{3, 5}}, custom(tip()), sym, {16, 16}, false, 0));
        QCOMPARE(m.value({2, 5}), R);
        QCOMPARE(m.value({4, 5}), B);
        QCOMPARE(m.value({13, 5}), R); // a cópia espelhada inverte o desenho
        QCOMPARE(m.value({11, 5}), B);
    }

    void customBrushImageTrimsAndLimits()
    {
        QImage content(10, 10, QImage::Format_ARGB32);
        content.fill(0);
        content.setPixel(3, 4, R);
        content.setPixel(5, 6, S);
        QString error = QStringLiteral("x");
        const QImage img = customBrushImage(content, &error);
        QCOMPARE(img.size(), QSize(3, 3));
        QCOMPARE(img.pixel(0, 0), R);
        QCOMPARE(img.pixel(2, 2), S);
        QCOMPARE(img.pixel(1, 1), 0u);
        QVERIFY(error.isEmpty());

        QImage empty(5, 5, QImage::Format_ARGB32);
        empty.fill(0);
        QVERIFY(customBrushImage(empty, &error).isNull());
        QCOMPARE(error, QStringLiteral("A seleção está vazia."));

        QImage wide(65, 10, QImage::Format_ARGB32);
        wide.fill(R);
        QVERIFY(customBrushImage(wide, &error).isNull());
        QCOMPARE(error, QStringLiteral("O pincel pode ter no máximo 64×64 px."));
        wide = wide.copy(0, 0, 64, 10);
        QCOMPARE(customBrushImage(wide, &error).size(), QSize(64, 10));
    }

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

    void wrapPixelFolds()
    {
        QCOMPARE(wrapPixel({-1, 8}, {8, 8}), QPoint(7, 0));
        QCOMPARE(wrapPixel({17, -9}, {8, 8}), QPoint(1, 7));
        QCOMPARE(wrapPixel({3, 4}, {8, 8}), QPoint(3, 4));
    }

    void brushPixelsWrapsAtCorner()
    {
        BrushOptions b;
        b.size = 3;
        const QList<QPoint> clipped = brushPixels({{0, 0}}, b, {}, {8, 8});
        QCOMPARE(clipped.size(), 4);
        const QList<QPoint> wrapped = brushPixels({{0, 0}}, b, {}, {8, 8}, true);
        const QSet<QPoint> set(wrapped.cbegin(), wrapped.cend());
        QCOMPARE(set.size(), 9);
        for (const QPoint& p : {QPoint(7, 7), QPoint(7, 0), QPoint(0, 7), QPoint(1, 1)})
            QVERIFY(set.contains(p));
        for (const QPoint& p : set)
            QVERIFY(QRect(0, 0, 8, 8).contains(p));
    }

    void bigBrushWrapsInsideSmallSprite()
    {
        BrushOptions b;
        b.size = 32;
        const QList<QPoint> wrapped = brushPixels({{3, 3}}, b, {}, {8, 8}, true);
        const QSet<QPoint> set(wrapped.cbegin(), wrapped.cend());
        QCOMPARE(set.size(), 64);
        for (const QPoint& p : set)
            QVERIFY(QRect(0, 0, 8, 8).contains(p));
    }
};

QTEST_MAIN(TstBrush)
#include "tst_brush.moc"
