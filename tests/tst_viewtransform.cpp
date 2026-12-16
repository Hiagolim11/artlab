#include <QtTest>

#include "ViewTransform.h"

class TstViewTransform : public QObject
{
    Q_OBJECT
private slots:
    void widgetToPixelFloorsNegatives()
    {
        ViewTransform v;
        v.setZoom(8);
        v.setOffset({100, 100});
        QCOMPARE(v.widgetToPixel({100, 100}), QPoint(0, 0));
        QCOMPARE(v.widgetToPixel({107.9, 115}), QPoint(0, 1));
        QCOMPARE(v.widgetToPixel({99.5, 100}), QPoint(-1, 0));
        QCOMPARE(v.widgetToPixel({83, 91}), QPoint(-3, -2));
    }

    void pixelRectToWidgetScales()
    {
        ViewTransform v;
        v.setZoom(4);
        v.setOffset({10, 20});
        QCOMPARE(v.pixelRectToWidget(QRect(2, 3, 2, 1)), QRectF(18, 32, 8, 4));
    }

    void zoomAtKeepsAnchorPixel()
    {
        ViewTransform v;
        v.setZoom(4);
        v.setOffset({10, 20});
        const QPointF a{57, 83};
        const QPoint before = v.widgetToPixel(a);
        v.zoomAt(a, 16);
        QCOMPARE(v.widgetToPixel(a), before);
        QCOMPARE(v.zoom(), 16);
        v.zoomAt(a, 1);
        QCOMPARE(v.widgetToPixel(a), before);
    }

    void zoomIsClamped()
    {
        ViewTransform v;
        v.setZoom(100);
        QCOMPARE(v.zoom(), 64);
        v.setZoom(0);
        QCOMPARE(v.zoom(), 1);
    }

    void stepZoomWalksSteps()
    {
        ViewTransform v;
        v.setZoom(8);
        QCOMPARE(v.stepZoom(+1), 12);
        QCOMPARE(v.stepZoom(-1), 6);
        v.setZoom(64);
        QCOMPARE(v.stepZoom(+1), 64);
        v.setZoom(1);
        QCOMPARE(v.stepZoom(-1), 1);
        v.setZoom(5);
        QCOMPARE(v.stepZoom(+1), 6);
        QCOMPARE(v.stepZoom(-1), 4);
    }

    void fitPicksLargestStepThatFits()
    {
        ViewTransform v;
        v.fit({32, 32}, {800, 600});
        QCOMPARE(v.zoom(), 16);
        QCOMPARE(v.offset(), QPointF((800 - 512) / 2.0, (600 - 512) / 2.0));
        v.fit({2048, 2048}, {800, 600});
        QCOMPARE(v.zoom(), 1);
    }

    void centerKeepsZoom()
    {
        ViewTransform v;
        v.setZoom(2);
        v.center({10, 10}, {100, 60});
        QCOMPARE(v.zoom(), 2);
        QCOMPARE(v.offset(), QPointF(40, 20));
    }
};

QTEST_GUILESS_MAIN(TstViewTransform)
#include "tst_viewtransform.moc"
