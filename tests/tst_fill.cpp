#include <QtTest>

#include <QElapsedTimer>

#include "Document.h"
#include "FloodFill.h"
#include "Sprite.h"

class TstFill : public QObject
{
    Q_OBJECT
    const QRgb red = qRgba(255, 0, 0, 255);
    const QRgb black = qRgba(0, 0, 0, 255);

    static QImage blank(int w, int h)
    {
        QImage img(w, h, QImage::Format_ARGB32);
        img.fill(0);
        return img;
    }

private slots:
    void toleranceZeroIsExact()
    {
        QVERIFY(colorsMatch(qRgba(10, 20, 30, 255), qRgba(10, 20, 30, 255), 0));
        QVERIFY(!colorsMatch(qRgba(10, 20, 30, 255), qRgba(11, 20, 30, 255), 0));
    }

    void transparentPixelsAllMatch() { QVERIFY(colorsMatch(qRgba(255, 0, 0, 0), qRgba(0, 9, 0, 0), 0)); }

    void toleranceUsesMaxChannel()
    {
        QVERIFY(colorsMatch(qRgba(0, 0, 0, 255), qRgba(25, 0, 0, 255), 10));
        QVERIFY(!colorsMatch(qRgba(0, 0, 0, 255), qRgba(27, 0, 0, 255), 10));
        QVERIFY(colorsMatch(qRgba(0, 0, 0, 255), qRgba(255, 255, 255, 255), 100));
    }

    void contiguousStopsAtWall()
    {
        QImage img = blank(8, 8);
        for (int y = 0; y < 8; ++y)
            img.setPixel(4, y, black);
        QCOMPARE(floodFill(img, {1, 1}, red, 0, true), QRect(0, 0, 4, 8));
        QCOMPARE(img.pixel(3, 7), red);
        QCOMPARE(img.pixel(5, 0), 0u);
        QCOMPARE(img.pixel(4, 3), black);
    }

    void diagonalGapDoesNotLeak()
    {
        QImage img = blank(8, 8);
        for (int i = 0; i < 8; ++i)
            img.setPixel(i, i, black);
        floodFill(img, {6, 1}, red, 0, true);
        QCOMPARE(img.pixel(6, 1), red);
        QCOMPARE(img.pixel(1, 6), 0u);
    }

    void globalFillsAllMatching()
    {
        QImage img = blank(8, 8);
        img.setPixel(1, 1, black);
        img.setPixel(6, 6, black);
        QCOMPARE(floodFill(img, {1, 1}, red, 0, false), QRect(1, 1, 6, 6));
        QCOMPARE(img.pixel(6, 6), red);
        QCOMPARE(img.pixel(3, 3), 0u);
    }

    void seedOutsideDoesNothing()
    {
        QImage img = blank(4, 4);
        QVERIFY(floodFill(img, {9, 9}, red, 0, true).isEmpty());
    }

    void fillAtIsOneUndoStep()
    {
        Document doc(Sprite::create(16, 16));
        QVERIFY(fillAt(doc, 0, 0, {3, 3}, red, 0, true));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 0), red);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(15, 15), red);
        QCOMPARE(doc.undoStack().count(), 1);
        QCOMPARE(doc.undoStack().text(0), QStringLiteral("Preencher"));
        doc.undoStack().undo();
        QCOMPARE(doc.sprite().cel(0, 0).pixel(15, 15), 0u);
    }

    void fillAtSameColorPushesNothing()
    {
        Document doc(Sprite::create(16, 16));
        doc.sprite().ensureCel(0, 0).fill(red);
        QVERIFY(!fillAt(doc, 0, 0, {3, 3}, red, 0, true));
        QCOMPARE(doc.undoStack().count(), 0);
    }

    void fillAtOnLockedOrHiddenLayer()
    {
        Document doc(Sprite::create(16, 16));
        doc.sprite().layer(0).locked = true;
        QVERIFY(!fillAt(doc, 0, 0, {3, 3}, red, 0, true));
        doc.sprite().layer(0).locked = false;
        doc.sprite().layer(0).visible = false;
        QVERIFY(!fillAt(doc, 0, 0, {3, 3}, red, 0, true));
        QCOMPARE(doc.undoStack().count(), 0);
        QVERIFY(doc.sprite().cel(0, 0).isNull());
    }

    void hugeFillIsFastAndIterative()
    {
        Document doc(Sprite::create(2048, 2048));
        QElapsedTimer t;
        t.start();
        QVERIFY(fillAt(doc, 0, 0, {0, 0}, red, 0, true));
        QVERIFY2(t.elapsed() < 1000, qPrintable(QString::number(t.elapsed())));
        QCOMPARE(doc.sprite().cel(0, 0).pixel(2047, 2047), red);
    }
};

QTEST_MAIN(TstFill)
#include "tst_fill.moc"
