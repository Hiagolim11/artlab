#include <QtTest>

#include "Document.h"
#include "Outline.h"
#include "RegionOps.h"
#include "Sprite.h"

class TstOutline : public QObject
{
    Q_OBJECT
    const QRgb K = qRgba(0, 0, 0, 255);
    const QRgb R = qRgba(255, 0, 0, 255);

    static QImage blank(int w = 5, int h = 5)
    {
        QImage img(w, h, QImage::Format_ARGB32);
        img.fill(0);
        return img;
    }
    OutlineOptions opts(bool inside = false, bool corners = false) const
    {
        OutlineOptions o;
        o.color = K;
        o.inside = inside;
        o.corners = corners;
        return o;
    }
    static int count(const QImage& img, QRgb c)
    {
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                n += img.pixel(x, y) == c ? 1 : 0;
        return n;
    }

private slots:
    void outsideFourNeighbours()
    {
        QImage src = blank();
        src.setPixel(2, 2, R);
        const QImage out = outlined(src, src.rect(), opts());
        for (QPoint p : {QPoint(1, 2), QPoint(3, 2), QPoint(2, 1), QPoint(2, 3)})
            QCOMPARE(out.pixel(p), K);
        QCOMPARE(count(out, K), 4);
        QCOMPARE(out.pixel(1, 1), 0u);
        QCOMPARE(out.pixel(2, 2), R);
    }

    void outsideWithCorners()
    {
        QImage src = blank();
        src.setPixel(2, 2, R);
        const QImage out = outlined(src, src.rect(), opts(false, true));
        QCOMPARE(count(out, K), 8);
        QCOMPARE(out.pixel(1, 1), K);
        QCOMPARE(out.pixel(2, 2), R);
    }

    void insideMarksEdgePixels()
    {
        QImage src = blank();
        for (int y = 1; y <= 3; ++y)
            for (int x = 1; x <= 3; ++x)
                src.setPixel(x, y, R);
        const QImage out = outlined(src, src.rect(), opts(true));
        QCOMPARE(count(out, K), 8);
        QCOMPARE(out.pixel(2, 2), R);
        QCOMPARE(out.pixel(0, 0), 0u);
    }

    void insideAtRegionEdge()
    {
        QImage src = blank(3, 3);
        src.fill(R);
        const QImage out = outlined(src, src.rect(), opts(true));
        QCOMPARE(count(out, K), 8);
        QCOMPARE(out.pixel(1, 1), R);
    }

    void regionLimitsOutline()
    {
        QImage src = blank();
        src.setPixel(2, 2, R);
        const QImage out = outlined(src, QRect(0, 0, 3, 5), opts());
        for (QPoint p : {QPoint(1, 2), QPoint(2, 1), QPoint(2, 3)})
            QCOMPARE(out.pixel(p), K);
        QCOMPARE(out.pixel(3, 2), 0u);
    }

    void semiTransparentCountsAsDrawing()
    {
        QImage src = blank();
        src.setPixel(2, 2, qRgba(255, 0, 0, 10));
        const QImage out = outlined(src, src.rect(), opts());
        QCOMPARE(count(out, K), 4);
    }

    void outlineIsOneUndoStep()
    {
        Document doc(Sprite::create(5, 5));
        doc.sprite().ensureCel(0, 0).setPixel(2, 2, R);
        QVERIFY(outlineSelection(doc, 0, 0, opts()));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 2), K);
        QCOMPARE(doc.undoStack().count(), 1);
        QCOMPARE(doc.undoStack().undoText(), QStringLiteral("Contorno"));
        doc.undoStack().undo();
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 2), 0u);
    }

    void outlineOnEmptyOrFullDoesNothing()
    {
        Document doc(Sprite::create(5, 5));
        QVERIFY(!outlineSelection(doc, 0, 0, opts()));
        doc.sprite().ensureCel(0, 0).fill(R);
        QVERIFY(!outlineSelection(doc, 0, 0, opts()));
        QCOMPARE(doc.undoStack().count(), 0);
    }

    void outlineUsesSelectionAtSpriteEdge()
    {
        Document doc(Sprite::create(5, 5));
        doc.sprite().ensureCel(0, 0).setPixel(4, 2, R);
        doc.setSelection(QRect(3, 0, 5, 5));
        QVERIFY(outlineSelection(doc, 0, 0, opts()));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(3, 2), K);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(2, 2), 0u);
    }
    void outlineRespectsShape()
    {
        Document doc(Sprite::create(5, 5));
        doc.sprite().ensureCel(0, 0).setPixel(0, 0, R);
        doc.setSelection(QRegion(0, 0, 1, 3) + QRegion(1, 2, 2, 1));
        QVERIFY(outlineSelection(doc, 0, 0, opts()));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 1), K);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 0), 0u);
    }
};

QTEST_MAIN(TstOutline)
#include "tst_outline.moc"
