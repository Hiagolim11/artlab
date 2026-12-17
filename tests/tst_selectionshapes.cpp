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
};

QTEST_MAIN(TstSelectionShapes)
#include "tst_selectionshapes.moc"
