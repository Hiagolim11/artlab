#include <QtTest>

#include "TouchGestures.h"

using K = GestureAction::Kind;

class TstTouchGestures : public QObject
{
    Q_OBJECT

    static QList<K> kinds(const QList<GestureAction>& actions)
    {
        QList<K> out;
        for (const GestureAction& a : actions)
            out << a.kind;
        return out;
    }
    static bool has(const QList<GestureAction>& actions, K kind) { return kinds(actions).contains(kind); }
    static TouchPoint pt(int id, double x, double y) { return TouchPoint{id, QPointF(x, y)}; }

private slots:
    void oneFingerDraws()
    {
        TouchGestures g;
        QList<GestureAction> a = g.begin({pt(1, 10, 10)}, 0);
        QCOMPARE(kinds(a), (QList<K>{K::ToolPress}));
        QCOMPARE(a.at(0).pos, QPointF(10, 10));
        a = g.update({pt(1, 30, 10)}, 50);
        QCOMPARE(kinds(a), (QList<K>{K::ToolMove}));
        QCOMPARE(a.at(0).pos, QPointF(30, 10));
        a = g.end({pt(1, 40, 10)}, 400);
        QCOMPARE(kinds(a), (QList<K>{K::ToolRelease}));
        QCOMPARE(a.at(0).pos, QPointF(40, 10));
    }

    void secondFingerCancelsStroke()
    {
        TouchGestures g;
        g.begin({pt(1, 10, 10)}, 0);
        g.update({pt(1, 20, 10)}, 30);
        const QList<GestureAction> a = g.update({pt(1, 20, 10), pt(2, 120, 10)}, 60);
        QCOMPARE(kinds(a), (QList<K>{K::ToolCancel, K::PanZoomBegin}));
    }

    void pinchScale()
    {
        TouchGestures g;
        g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        const QList<GestureAction> a = g.update({pt(1, 50, 100), pt(2, 250, 100)}, 100);
        QCOMPARE(kinds(a), (QList<K>{K::PanZoom}));
        QCOMPARE(a.at(0).scale, 2.0);
        QCOMPARE(a.at(0).center, QPointF(150, 100));
        QCOMPARE(a.at(0).startCenter, QPointF(150, 100));
    }

    void twoFingerPan()
    {
        TouchGestures g;
        g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        const QList<GestureAction> a = g.update({pt(1, 130, 140), pt(2, 230, 140)}, 100);
        QCOMPARE(a.at(0).scale, 1.0);
        QCOMPARE(a.at(0).center, QPointF(180, 140));
        QCOMPARE(a.at(0).startCenter, QPointF(150, 100));
    }

    void twoFingerTapUndo()
    {
        TouchGestures g;
        QList<GestureAction> all = g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        all += g.update({pt(1, 105, 100), pt(2, 200, 100)}, 100);
        all += g.update({pt(2, 200, 100)}, 150); // um dedo sai antes do outro
        const QList<GestureAction> last = g.end({pt(2, 200, 100)}, 200);
        all += last;
        QCOMPARE(kinds(last), (QList<K>{K::Undo}));
        QVERIFY(!has(all, K::PanZoomEnd));
        QVERIFY(!has(all, K::Redo));
    }

    void slowTwoFingerIsNotUndo()
    {
        TouchGestures g;
        g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        const QList<GestureAction> a = g.end({pt(1, 100, 100), pt(2, 200, 100)}, 300);
        QCOMPARE(kinds(a), (QList<K>{K::PanZoomEnd}));
    }

    void movedTwoFingerIsNotUndo()
    {
        TouchGestures g;
        g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        g.update({pt(1, 111, 100), pt(2, 200, 100)}, 50);
        const QList<GestureAction> a = g.end({pt(1, 111, 100), pt(2, 200, 100)}, 100);
        QCOMPARE(kinds(a), (QList<K>{K::PanZoomEnd}));
    }

    void threeFingerTapRedo()
    {
        TouchGestures g;
        g.begin({pt(1, 100, 100)}, 0);
        g.update({pt(1, 100, 100), pt(2, 150, 100), pt(3, 200, 100)}, 40);
        const QList<GestureAction> a = g.end({pt(1, 100, 100), pt(2, 150, 100), pt(3, 200, 100)}, 180);
        QCOMPARE(kinds(a), (QList<K>{K::Redo}));
    }

    void leftoverFingerDoesNotDraw()
    {
        TouchGestures g;
        QList<GestureAction> all = g.begin({pt(1, 100, 100), pt(2, 200, 100)}, 0);
        all += g.update({pt(1, 50, 100), pt(2, 250, 100)}, 100);
        all += g.update({pt(2, 250, 100)}, 150);
        all += g.update({pt(2, 300, 160)}, 200);
        all += g.update({pt(2, 320, 180)}, 250);
        all += g.end({pt(2, 320, 180)}, 600);
        QVERIFY(!has(all, K::ToolPress));
        QVERIFY(!has(all, K::ToolMove));
        QVERIFY(!has(all, K::ToolRelease));
        QCOMPARE(kinds(all).last(), K::PanZoomEnd);
    }

    void penOnlyFingerPans()
    {
        TouchGestures g;
        g.setPenOnly(true);
        QList<GestureAction> all = g.begin({pt(1, 10, 10)}, 0);
        QCOMPARE(kinds(all), (QList<K>{K::PanZoomBegin}));
        const QList<GestureAction> a = g.update({pt(1, 60, 30)}, 100);
        QCOMPARE(kinds(a), (QList<K>{K::PanZoom}));
        QCOMPARE(a.at(0).scale, 1.0);
        QCOMPARE(a.at(0).center, QPointF(60, 30));
        QCOMPARE(a.at(0).startCenter, QPointF(10, 10));
        all += a;
        all += g.end({pt(1, 60, 30)}, 600);
        for (K k : {K::ToolPress, K::ToolMove, K::ToolRelease})
            QVERIFY(!has(all, k));
        QCOMPARE(kinds(all).last(), K::PanZoomEnd);
    }

    void cancelEndsToolOrPan()
    {
        TouchGestures g;
        g.begin({pt(1, 10, 10)}, 0);
        QCOMPARE(kinds(g.cancel()), (QList<K>{K::ToolCancel}));
        g.begin({pt(1, 10, 10), pt(2, 50, 10)}, 0);
        QCOMPARE(kinds(g.cancel()), (QList<K>{K::PanZoomEnd}));
        QVERIFY(g.cancel().isEmpty());
    }
};

QTEST_MAIN(TstTouchGestures)
#include "tst_touchgestures.moc"
