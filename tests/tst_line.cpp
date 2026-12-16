#include <QtTest>

#include "LineAlgorithms.h"

using Points = QList<QPoint>;

class TstLine : public QObject
{
    Q_OBJECT
private slots:
    void horizontal() { QCOMPARE(linePoints({0, 0}, {3, 0}), (Points{{0, 0}, {1, 0}, {2, 0}, {3, 0}})); }
    void vertical() { QCOMPARE(linePoints({2, 3}, {2, 1}), (Points{{2, 3}, {2, 2}, {2, 1}})); }
    void diagonal() { QCOMPARE(linePoints({0, 0}, {2, 2}), (Points{{0, 0}, {1, 1}, {2, 2}})); }
    void twoToOne() { QCOMPARE(linePoints({0, 0}, {3, 1}), (Points{{0, 0}, {1, 0}, {2, 1}, {3, 1}})); }
    void singlePoint() { QCOMPARE(linePoints({5, 5}, {5, 5}), (Points{{5, 5}})); }

    void reversedIsContiguous()
    {
        const auto p = linePoints({7, 2}, {-3, -1});
        QCOMPARE(p.size(), 11);
        QCOMPARE(p.first(), QPoint(7, 2));
        QCOMPARE(p.last(), QPoint(-3, -1));
        for (int i = 1; i < p.size(); ++i)
            QCOMPARE(qMax(qAbs(p[i].x() - p[i - 1].x()), qAbs(p[i].y() - p[i - 1].y())), 1);
    }
};

QTEST_GUILESS_MAIN(TstLine)
#include "tst_line.moc"
