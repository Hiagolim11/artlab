#include <QtTest>

#include "PixelPerfect.h"

using Opt = std::optional<QPoint>;

class TstPixelPerfect : public QObject
{
    Q_OBJECT
private slots:
    void straightLineKeepsAll()
    {
        PixelPerfectFilter f;
        QVERIFY(!f.add({0, 0}));
        QVERIFY(!f.add({1, 0}));
        QVERIFY(!f.add({2, 0}));
    }

    void lCornerIsRemoved()
    {
        PixelPerfectFilter f;
        f.add({0, 0});
        f.add({1, 0});
        QCOMPARE(f.add({1, 1}), Opt(QPoint(1, 0)));
    }

    void staircaseBecomesDiagonal()
    {
        PixelPerfectFilter f;
        QList<QPoint> removed;
        for (QPoint p : {QPoint(0, 0), QPoint(1, 0), QPoint(1, 1), QPoint(2, 1), QPoint(2, 2)})
            if (auto r = f.add(p))
                removed << *r;
        QCOMPARE(removed, (QList<QPoint>{{1, 0}, {2, 1}}));
    }

    void diagonalLineKeepsAll()
    {
        PixelPerfectFilter f;
        for (QPoint p : {QPoint(0, 0), QPoint(1, 1), QPoint(2, 2), QPoint(3, 3)})
            QVERIFY(!f.add(p));
    }

    void repeatedPixelIgnored()
    {
        PixelPerfectFilter f;
        f.add({0, 0});
        f.add({1, 0});
        QVERIFY(!f.add({1, 0}));
        QCOMPARE(f.add({1, 1}), Opt(QPoint(1, 0)));
    }

    void resetForgetsPath()
    {
        PixelPerfectFilter f;
        f.add({0, 0});
        f.add({1, 0});
        f.reset();
        f.add({5, 5});
        QVERIFY(!f.add({6, 6}));
    }
};

QTEST_MAIN(TstPixelPerfect)
#include "tst_pixelperfect.moc"
