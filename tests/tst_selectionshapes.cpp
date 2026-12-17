#include <QtTest>

#include "SelectionShapes.h"

class TstSelectionShapes : public QObject
{
    Q_OBJECT

    static QRegion ell() { return QRegion(0, 0, 1, 3) + QRegion(1, 2, 2, 1); } // L 3×3

private slots:
    void maskRoundTrip()
    {
        const QImage mask = regionMask(ell(), QRect(0, 0, 3, 3));
        QCOMPARE(mask.size(), QSize(3, 3));
        QVERIFY(qGray(mask.pixel(0, 0)) > 0);
        QCOMPARE(qGray(mask.pixel(1, 0)), 0);
        QCOMPARE(maskRegion(mask, QPoint(0, 0)), ell());

        const QRegion moved = ell().translated(5, 5);
        QCOMPARE(maskRegion(regionMask(moved, QRect(5, 5, 3, 3)), QPoint(5, 5)), moved);

        QImage full(2048, 2048, QImage::Format_Grayscale8);
        full.fill(255);
        const QRegion all = maskRegion(full, QPoint(0, 0));
        QCOMPARE(all, QRegion(0, 0, 2048, 2048));
        QCOMPARE(all.rectCount(), 1);
    }

    void maskedCopyClearsOutside()
    {
        QImage img(3, 3, QImage::Format_ARGB32);
        img.fill(qRgba(255, 0, 0, 255));
        const QImage out = maskedCopy(img, ell());
        QCOMPARE(out.size(), QSize(3, 3));
        QCOMPARE(out.pixel(0, 0), qRgba(255, 0, 0, 255));
        QCOMPARE(out.pixel(2, 2), qRgba(255, 0, 0, 255));
        QCOMPARE(out.pixel(1, 0), 0u);
        QCOMPARE(out.pixel(2, 1), 0u);
    }
    void wandContiguousStopsAtOtherColor()
    {
        const QRgb R = qRgba(255, 0, 0, 255), B = qRgba(0, 0, 255, 255);
        QImage img(5, 1, QImage::Format_ARGB32);
        const QRgb row[5] = {R, R, B, R, R};
        for (int x = 0; x < 5; ++x)
            img.setPixel(x, 0, row[x]);
        QCOMPARE(wandRegion(img, img.size(), QPoint(0, 0), 0, true), QRegion(0, 0, 2, 1));
        QCOMPARE(wandRegion(img, img.size(), QPoint(0, 0), 0, false), QRegion(0, 0, 2, 1) + QRegion(3, 0, 2, 1));
    }

    void wandToleranceAndEmptyCel()
    {
        QCOMPARE(wandRegion(QImage(), QSize(4, 4), QPoint(1, 1), 0, true), QRegion(0, 0, 4, 4));
        QVERIFY(wandRegion(QImage(), QSize(4, 4), QPoint(9, 1), 0, true).isEmpty());
        QImage img(2, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, qRgba(255, 0, 0, 255));
        img.setPixel(1, 0, qRgba(250, 5, 0, 255));
        QCOMPARE(wandRegion(img, img.size(), QPoint(0, 0), 1, true), QRegion(0, 0, 1, 1));
        QCOMPARE(wandRegion(img, img.size(), QPoint(0, 0), 2, true), QRegion(0, 0, 2, 1));
    }

    void lassoFillsInsideByCenters()
    {
        const QRegion r =
            lassoRegion({QPoint(1, 1), QPoint(6, 1), QPoint(6, 6), QPoint(1, 6), QPoint(1, 1)}, QSize(10, 10));
        QVERIFY(r.contains(QPoint(3, 3)));
        QVERIFY(r.contains(QPoint(1, 1)));
        QVERIFY(r.contains(QPoint(6, 6)));
        QVERIFY(r.contains(QPoint(6, 3)));
        QVERIFY(!r.contains(QPoint(0, 0)));
        QVERIFY(!r.contains(QPoint(7, 7)));
        QCOMPARE(r, QRegion(1, 1, 6, 6));
    }

    void lassoSelfCrossingIsFilled()
    {
        // Um "8" deitado: o caminho se cruza no meio, os dois lados ficam cheios.
        const QRegion r = lassoRegion(
            {QPoint(0, 0), QPoint(10, 6), QPoint(10, 0), QPoint(0, 6), QPoint(0, 0)}, QSize(12, 8));
        QVERIFY(r.contains(QPoint(1, 3)));
        QVERIFY(r.contains(QPoint(9, 3)));
        QVERIFY(!r.contains(QPoint(5, 0)));
    }

    void lassoClipsToSprite()
    {
        const QRegion r = lassoRegion({QPoint(-5, -5), QPoint(20, -5), QPoint(20, 20), QPoint(-5, 20)}, QSize(8, 8));
        QCOMPARE(r, QRegion(0, 0, 8, 8));
        const QRegion dot = lassoRegion({QPoint(3, 3)}, QSize(8, 8));
        QCOMPARE(dot, QRegion(3, 3, 1, 1));
    }

    void combineModes()
    {
        const QRegion a(0, 0, 4, 4), b(2, 2, 4, 4);
        QCOMPARE(combineSelection(a, b, SelectionMode::Replace), b);
        QCOMPARE(combineSelection(a, b, SelectionMode::Add), a.united(b));
        QCOMPARE(combineSelection(a, b, SelectionMode::Subtract), a.subtracted(b));
    }
    void outlineEdgesOfShape()
    {
        // Retângulo 2×1: borda de cima e da esquerda "de entrada"; de baixo e da direita "de saída".
        const RegionOutline a = regionOutline(QRegion(1, 1, 2, 1));
        QCOMPARE(a.leading, (QVector<QLine>{QLine(1, 1, 3, 1), QLine(1, 1, 1, 2)}));
        QCOMPARE(a.trailing, (QVector<QLine>{QLine(1, 2, 3, 2), QLine(3, 1, 3, 2)}));
        // L: a quina de dentro aparece; o canto de fora do retângulo envolvente, não.
        const RegionOutline l = regionOutline(QRegion(0, 0, 1, 2) + QRegion(1, 1, 1, 1));
        QVERIFY(l.leading.contains(QLine(1, 1, 2, 1)));
        QVERIFY(!l.leading.contains(QLine(0, 0, 2, 0)));
        QVERIFY(regionOutline(QRegion()).leading.isEmpty());
    }
};

QTEST_MAIN(TstSelectionShapes)
#include "tst_selectionshapes.moc"
