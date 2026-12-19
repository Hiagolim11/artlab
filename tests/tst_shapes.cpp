#include <QtTest>

#include <algorithm>

#include "Document.h"
#include "ShapeAlgorithms.h"
#include "ShapeSession.h"
#include "Sprite.h"

using Points = QList<QPoint>;

class TstShapes : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb red = qRgba(255, 0, 0, 255);
    const QRgb blue = qRgba(0, 0, 255, 255);

    QRgb px(int x, int y) const
    {
        const QImage& c = doc->sprite().cel(0, 0);
        return c.isNull() ? 0u : c.pixel(x, y);
    }
    ShapeOptions opts(ShapeKind kind, bool filled = false) const
    {
        ShapeOptions o;
        o.kind = kind;
        o.filled = filled;
        return o;
    }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(16, 16)); }

    void rectFromCornersNormalizes() { QCOMPARE(rectFromCorners({5, 1}, {2, 4}), QRect(2, 1, 4, 4)); }

    void rectangleOutlineAndFilled()
    {
        QCOMPARE(rectanglePoints(QRect(0, 0, 4, 3), false).size(), 10);
        QCOMPARE(rectanglePoints(QRect(0, 0, 4, 3), true).size(), 12);
        QCOMPARE(rectanglePoints(QRect(2, 2, 1, 1), false), (Points{{2, 2}}));
        QCOMPARE(rectanglePoints(QRect(0, 0, 3, 1), false).size(), 3);
    }

    void ellipseOnePixel() { QCOMPARE(ellipsePoints(QRect(3, 3, 1, 1), false), (Points{{3, 3}})); }

    void ellipse5x5Outline()
    {
        const auto e = ellipsePoints(QRect(0, 0, 5, 5), false);
        for (QPoint p : {QPoint(2, 0), QPoint(0, 2), QPoint(4, 2), QPoint(2, 4)})
            QVERIFY2(e.contains(p), qPrintable(QStringLiteral("%1,%2").arg(p.x()).arg(p.y())));
        QVERIFY(!e.contains({0, 0}));
        QVERIFY(!e.contains({2, 2}));
        for (QPoint p : e)
            QVERIFY(e.contains({4 - p.x(), p.y()}) && e.contains({p.x(), 4 - p.y()}));
        QCOMPARE(QSet<QPoint>(e.begin(), e.end()).size(), e.size());
    }

    void ellipseEvenSizeIsSymmetricAndInside()
    {
        const auto e = ellipsePoints(QRect(0, 0, 6, 4), false);
        QVERIFY(!e.isEmpty());
        for (QPoint p : e) {
            QVERIFY(QRect(0, 0, 6, 4).contains(p));
            QVERIFY(e.contains({5 - p.x(), p.y()}));
            QVERIFY(e.contains({p.x(), 3 - p.y()}));
        }
        for (int x : {0, 5})
            QVERIFY(std::any_of(e.begin(), e.end(), [x](QPoint p) { return p.x() == x; }));
        for (int y : {0, 3})
            QVERIFY(std::any_of(e.begin(), e.end(), [y](QPoint p) { return p.y() == y; }));
    }

    void ellipseThinBoxes()
    {
        const auto line = ellipsePoints(QRect(0, 0, 1, 4), false);
        QCOMPARE(QSet<QPoint>(line.begin(), line.end()), (QSet<QPoint>{{0, 0}, {0, 1}, {0, 2}, {0, 3}}));
        const auto e = ellipsePoints(QRect(0, 0, 2, 5), false);
        for (QPoint p : e)
            QVERIFY(QRect(0, 0, 2, 5).contains(p));
        QVERIFY(e.contains({0, 0}) || e.contains({1, 0}));
        QVERIFY(e.contains({0, 4}) || e.contains({1, 4}));
    }

    void ellipseFilledRowsAreContiguous()
    {
        const auto outline = ellipsePoints(QRect(0, 0, 7, 5), false);
        const auto filled = ellipsePoints(QRect(0, 0, 7, 5), true);
        QVERIFY(filled.contains({3, 2}));
        for (QPoint p : outline)
            QVERIFY(filled.contains(p));
        for (int y = 0; y < 5; ++y) {
            QList<int> xs;
            for (QPoint p : filled)
                if (p.y() == y)
                    xs << p.x();
            std::sort(xs.begin(), xs.end());
            QVERIFY(!xs.isEmpty());
            QCOMPARE(xs.last() - xs.first() + 1, xs.size());
        }
    }

    void constrainLineSnaps()
    {
        QCOMPARE(constrainLineEnd({0, 0}, {10, 1}), QPoint(10, 0));
        QCOMPARE(constrainLineEnd({0, 0}, {10, 4}), QPoint(10, 5));
        QCOMPARE(constrainLineEnd({0, 0}, {7, 7}), QPoint(7, 7));
        QCOMPARE(constrainLineEnd({0, 0}, {-3, 9}), QPoint(-4, 8));
        QCOMPARE(constrainLineEnd({5, 5}, {5, 1}), QPoint(5, 1));
        QCOMPARE(constrainLineEnd({2, 2}, {2, 2}), QPoint(2, 2));
    }

    void constrainSquareFollowsDirection()
    {
        QCOMPARE(constrainSquare({2, 2}, {5, 9}), QRect(2, 2, 8, 8));
        QCOMPARE(constrainSquare({2, 2}, {0, 1}), QRect(0, 0, 3, 3));
    }

    void lineCommitIsOneStep()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Line));
        QVERIFY(s.isActive());
        s.update({1, 1}, {6, 1}, false);
        QCOMPARE(doc->undoStack().count(), 0);
        QVERIFY(s.commit());
        for (int x = 1; x <= 6; ++x)
            QCOMPARE(px(x, 1), red);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Linha"));
        doc->undoStack().undo();
        QCOMPARE(px(3, 1), 0u);
    }

    void lineStampsCustomBrush()
    {
        QImage tip(1, 2, QImage::Format_ARGB32);
        tip.setPixel(0, 0, red);
        tip.setPixel(0, 1, blue);
        ShapeOptions o = opts(ShapeKind::Line);
        o.stroke.brush.shape = BrushShape::Custom;
        o.stroke.brush.image = tip;
        ShapeSession s(*doc, 0, 0, qRgba(0, 255, 0, 255), o);
        s.update({2, 2}, {5, 2}, false);
        QVERIFY(s.commit());
        for (int x = 2; x <= 5; ++x) {
            QCOMPARE(px(x, 2), red);
            QCOMPARE(px(x, 3), blue);
        }
        QCOMPARE(px(6, 2), 0u);
    }

    void updateReplacesPreview()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Line));
        s.update({1, 1}, {6, 1}, false);
        QCOMPARE(px(6, 1), red);
        s.update({1, 1}, {1, 6}, false);
        QCOMPARE(px(6, 1), 0u);
        QCOMPARE(px(1, 6), red);
        QVERIFY(s.commit());
    }

    void cancelRestoresCel()
    {
        doc->sprite().ensureCel(0, 0).setPixel(3, 3, blue);
        {
            ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Rectangle, true));
            s.update({0, 0}, {5, 5}, false);
            QCOMPARE(px(3, 3), red);
            s.cancel();
        }
        QCOMPARE(px(3, 3), blue);
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void destructorCancels()
    {
        {
            ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Ellipse));
            s.update({0, 0}, {5, 5}, false);
        }
        QCOMPARE(px(2, 0), 0u);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void shiftMakesCircle()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Ellipse));
        s.update({0, 0}, {6, 3}, true);
        QCOMPARE(px(3, 6), red);
        QCOMPARE(px(3, 0), red);
        QVERIFY(s.commit());
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Elipse"));
    }

    void shiftSnapsLine()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Line));
        s.update({1, 1}, {10, 2}, true);
        QCOMPARE(px(10, 1), red);
        QCOMPARE(px(10, 2), 0u);
    }

    void rectangleTextAndFill()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Rectangle));
        s.update({1, 1}, {4, 4}, false);
        QCOMPARE(px(1, 1), red);
        QCOMPARE(px(2, 2), 0u);
        QVERIFY(s.commit());
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Retângulo"));
    }

    void shapeWithCornerOutsideClips()
    {
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Rectangle));
        s.update({-5, -5}, {3, 3}, false);
        QCOMPARE(px(3, 0), red);
        QCOMPARE(px(0, 3), red);
        QVERIFY(s.commit());
        doc->undoStack().undo();
        QCOMPARE(px(3, 0), 0u);
    }

    void shapeOnLockedLayerDoesNothing()
    {
        doc->sprite().layer(0).locked = true;
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Line));
        QVERIFY(!s.isActive());
        s.update({0, 0}, {5, 0}, false);
        QVERIFY(doc->sprite().cel(0, 0).isNull());
        QVERIFY(!s.commit());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void commitWithoutChangesPushesNothing()
    {
        doc->sprite().ensureCel(0, 0).fill(red);
        ShapeSession s(*doc, 0, 0, red, opts(ShapeKind::Line));
        s.update({0, 0}, {5, 0}, false);
        QVERIFY(!s.commit());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void shapeUsesSymmetryAndBrush()
    {
        ShapeOptions o = opts(ShapeKind::Line);
        o.stroke.symmetry.horizontal = true;
        {
            ShapeSession s(*doc, 0, 0, red, o);
            s.update({1, 1}, {3, 1}, false);
            QVERIFY(s.commit());
        }
        for (int x : {12, 13, 14})
            QCOMPARE(px(x, 1), red);

        init();
        ShapeOptions b = opts(ShapeKind::Line);
        b.stroke.brush.size = 3;
        ShapeSession s(*doc, 0, 0, red, b);
        s.update({5, 5}, {5, 5}, false);
        QCOMPARE(px(4, 4), red);
        QCOMPARE(px(6, 6), red);
    }

    void wrappedLineCrossesEdge()
    {
        doc = std::make_unique<Document>(Sprite::create(8, 8));
        ShapeOptions o = opts(ShapeKind::Line);
        o.stroke.wrap = true;
        ShapeSession s(*doc, 0, 0, red, o);
        s.update({-2, 1}, {1, 1}, false);
        QVERIFY(s.commit());
        for (int x : {6, 7, 0, 1})
            QCOMPARE(px(x, 1), red);
        QCOMPARE(px(5, 1), 0u);
        QCOMPARE(px(2, 1), 0u);
    }
};

QTEST_MAIN(TstShapes)
#include "tst_shapes.moc"
