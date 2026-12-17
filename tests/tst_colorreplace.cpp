#include <QtTest>

#include "ColorReplace.h"
#include "Document.h"
#include "RegionOps.h"
#include "Sprite.h"

class TstColorReplace : public QObject
{
    Q_OBJECT
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    ColorReplaceOptions opts(ReplaceScope scope = ReplaceScope::Cel) const
    {
        ColorReplaceOptions o;
        o.from = R;
        o.to = B;
        o.scope = scope;
        return o;
    }

private slots:
    void exactMatchOnly()
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, R);
        img.setPixel(1, 0, qRgba(254, 0, 0, 255));
        QCOMPARE(replaceColorIn(img, img.rect(), R, B, 0), 1);
        QCOMPARE(img.pixel(1, 0), qRgba(254, 0, 0, 255));
    }

    void toleranceIsPercentLikeTheBucket()
    {
        // 2% → diferença de canal até round(2 × 255 / 100) = 5; 1% → 3.
        QImage img(1, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, qRgba(250, 5, 0, 255));
        QCOMPARE(replaceColorIn(img, img.rect(), R, B, 1), 0);
        QCOMPARE(replaceColorIn(img, img.rect(), R, B, 2), 1);
    }

    void transparentMatchesAnyAlphaZero()
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, qRgba(9, 9, 9, 0));
        img.setPixel(1, 0, R);
        QCOMPARE(replaceColorIn(img, img.rect(), qRgba(50, 0, 0, 0), B, 0), 1);
        QCOMPARE(img.pixel(0, 0), B);
        QCOMPARE(img.pixel(1, 0), R);
    }

    void replaceCountsAndLimitsToArea()
    {
        QImage img(4, 1, QImage::Format_ARGB32);
        img.fill(R);
        QCOMPARE(replaceColorIn(img, QRect(1, 0, 2, 1), R, B, 0), 2);
        QCOMPARE(img.pixel(0, 0), R);
        QCOMPARE(img.pixel(1, 0), B);
        QCOMPARE(img.pixel(2, 0), B);
        QCOMPARE(img.pixel(3, 0), R);
    }

    void replaceToTransparentIsPureZero()
    {
        QImage img(2, 1, QImage::Format_ARGB32);
        img.fill(R);
        QCOMPARE(replaceColorIn(img, img.rect(), R, qRgba(10, 20, 30, 0), 0), 2);
        QCOMPARE(img.pixel(0, 0), 0u);
    }

    void celScopeIsOneUndoStep()
    {
        Document doc(Sprite::create(4, 4));
        QImage& cel = doc.sprite().ensureCel(0, 0);
        cel.setPixel(0, 0, R);
        cel.setPixel(1, 0, R);
        cel.setPixel(2, 2, R);
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 3);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(2, 2), B);
        QCOMPARE(doc.undoStack().count(), 1);
        QCOMPARE(doc.undoStack().undoText(), QStringLiteral("Trocar cor"));
        doc.undoStack().undo();
        QCOMPARE(doc.sprite().cel(0, 0).pixel(2, 2), R);
    }

    void layerScopeChangesAllFramesInOneStep()
    {
        Document doc(Sprite::create(4, 4));
        doc.sprite().addFrame();
        doc.sprite().addFrame();
        for (int f = 0; f < 3; ++f)
            doc.sprite().ensureCel(0, f).setPixel(f, 0, R);
        QCOMPARE(replaceColor(doc, 0, 1, opts(ReplaceScope::Layer)), 3);
        QCOMPARE(doc.undoStack().count(), 1);
        for (int f = 0; f < 3; ++f)
            QCOMPARE(doc.sprite().cel(0, f).pixel(f, 0), B);
        doc.undoStack().undo();
        for (int f = 0; f < 3; ++f)
            QCOMPARE(doc.sprite().cel(0, f).pixel(f, 0), R);
    }

    void spriteScopeSkipsHiddenAndLocked()
    {
        Document doc(Sprite::create(4, 4));
        doc.sprite().addLayer(QStringLiteral("oculta"));
        doc.sprite().addLayer(QStringLiteral("travada"));
        doc.sprite().layer(1).visible = false;
        doc.sprite().layer(2).locked = true;
        for (int l = 0; l < 3; ++l)
            doc.sprite().ensureCel(l, 0).setPixel(0, 0, R);
        QCOMPARE(replaceColor(doc, 0, 0, opts(ReplaceScope::Sprite)), 1);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 0), B);
        QCOMPARE(doc.sprite().cel(1, 0).pixel(0, 0), R);
        QCOMPARE(doc.sprite().cel(2, 0).pixel(0, 0), R);
    }

    void selectionLimitsArea()
    {
        Document doc(Sprite::create(4, 4));
        QImage& cel = doc.sprite().ensureCel(0, 0);
        cel.setPixel(0, 0, R);
        cel.setPixel(3, 3, R);
        doc.setSelection(QRect(0, 0, 2, 2));
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 1);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 0), B);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(3, 3), R);
        doc.setSelection(QRect(2, 2, 10, 10));
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 1);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(3, 3), B);
    }

    void nothingToReplaceMakesNoStep()
    {
        Document doc(Sprite::create(4, 4));
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 0); // cel vazia
        doc.sprite().ensureCel(0, 0).setPixel(0, 0, B);
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 0);
        ColorReplaceOptions same = opts();
        same.to = R;
        doc.sprite().ensureCel(0, 0).setPixel(1, 0, R);
        QCOMPARE(replaceColor(doc, 0, 0, same), 0);
        QCOMPARE(doc.undoStack().count(), 0);
    }
    void replaceRespectsShape()
    {
        Document doc(Sprite::create(3, 3));
        doc.sprite().ensureCel(0, 0).fill(R);
        doc.setSelection(QRegion(0, 0, 1, 3) + QRegion(1, 2, 2, 1));
        QCOMPARE(replaceColor(doc, 0, 0, opts()), 5);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(0, 1), B);
        QCOMPARE(doc.sprite().cel(0, 0).pixel(1, 0), R);
    }
};

QTEST_MAIN(TstColorReplace)
#include "tst_colorreplace.moc"
