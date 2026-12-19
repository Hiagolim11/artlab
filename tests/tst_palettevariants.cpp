#include <QtTest>

#include "PaletteVariants.h"

class TstPaletteVariants : public QObject
{
    Q_OBJECT
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb G = qRgba(0, 255, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

private slots:
    void applySwapsExactColors()
    {
        QImage img(3, 1, QImage::Format_ARGB32);
        img.setPixel(0, 0, R);
        img.setPixel(1, 0, qRgba(255, 0, 0, 128));
        img.setPixel(2, 0, 0);
        PaletteVariant v{QStringLiteral("azul"), {ColorSwap{R, B}, ColorSwap{0, G}}};
        const QImage out = applyPaletteVariant(img, v);
        QCOMPARE(out.pixel(0, 0), B);
        QCOMPARE(out.pixel(1, 0), qRgba(255, 0, 0, 128));
        QCOMPARE(qAlpha(out.pixel(2, 0)), 0);
        QCOMPARE(img.pixel(0, 0), R); // a original não muda
        QVERIFY(applyPaletteVariant(QImage(), v).isNull());
    }

    void cleanDropsNoOpsAndDuplicates()
    {
        PaletteVariant v{QStringLiteral("x"), {ColorSwap{R, R}, ColorSwap{R, B}, ColorSwap{R, G}, ColorSwap{0, G},
                                               ColorSwap{G, B}}};
        const PaletteVariant clean = cleanVariant(v);
        QCOMPARE(clean.swaps.size(), size_t(2));
        QCOMPARE(clean.swaps[0], (ColorSwap{R, B}));
        QCOMPARE(clean.swaps[1], (ColorSwap{G, B}));
        QCOMPARE(clean.name, QStringLiteral("x"));
    }

    void variantColorFallsBack()
    {
        PaletteVariant v{QStringLiteral("x"), {ColorSwap{R, B}}};
        QCOMPARE(variantColor(v, R), B);
        QCOMPARE(variantColor(v, G), G);
    }
};

QTEST_MAIN(TstPaletteVariants)
#include "tst_palettevariants.moc"
