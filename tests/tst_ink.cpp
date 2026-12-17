#include <QtTest>

#include "Ink.h"

class TstInk : public QObject
{
    Q_OBJECT
    const QRgb A = qRgb(10, 10, 10);
    const QRgb B = qRgb(100, 100, 100);
    const QRgb C = qRgb(200, 200, 200);

private slots:
    void shadeMovesAlongPalette()
    {
        const QList<QRgb> pal{A, B, C};
        QCOMPARE(shadeColor(B, pal, -1), std::optional<QRgb>(A));
        QCOMPARE(shadeColor(B, pal, 1), std::optional<QRgb>(C));
        QCOMPARE(shadeColor(A, pal, -1), std::optional<QRgb>(A));
        QCOMPARE(shadeColor(C, pal, 1), std::optional<QRgb>(C));
    }

    void shadeIgnoresUnknownAndTransparent()
    {
        const QList<QRgb> pal{A, B, C, 0u};
        QCOMPARE(shadeColor(qRgb(1, 2, 3), pal, 1), std::optional<QRgb>());
        QCOMPARE(shadeColor(0u, pal, -1), std::optional<QRgb>());
        QCOMPARE(shadeColor(B, {}, 1), std::optional<QRgb>());
    }

    void shadeUsesFirstOccurrence()
    {
        const QList<QRgb> pal{A, B, A, C};
        QCOMPARE(shadeColor(A, pal, 1), std::optional<QRgb>(B));
    }

    void ditherIsCheckerboard()
    {
        QVERIFY(ditherHit({0, 0}));
        QVERIFY(!ditherHit({1, 0}));
        QVERIFY(ditherHit({1, 1}));
        QVERIFY(!ditherHit({0, 3}));
        QVERIFY(!ditherHit({-1, 0}));
    }
};

QTEST_MAIN(TstInk)
#include "tst_ink.moc"
