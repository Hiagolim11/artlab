#include <QtTest>

#include "Document.h"
#include "PaintCommand.h"
#include "Sprite.h"
#include "StrokeSession.h"

class TstStroke : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb red = qRgba(255, 0, 0, 255);

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(8, 8)); }

    void strokeIsOneUndoStep()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        QVERIFY(s.isActive());
        s.addPoint({0, 0});
        s.addPoint({3, 0});
        QVERIFY(s.finish());
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(2, 0), red);
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().cel(0, 0).pixel(2, 0), 0u);
        doc->undoStack().redo();
        QCOMPARE(doc->sprite().cel(0, 0).pixel(2, 0), red);
    }

    void pixelsAppearWhileDrawing()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        s.addPoint({5, 5});
        QCOMPARE(doc->sprite().cel(0, 0).pixel(5, 5), red);
        QCOMPARE(doc->undoStack().count(), 0);
        QVERIFY(s.finish());
    }

    void commandStoresOnlyDirtyRect()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        s.addPoint({1, 1});
        s.addPoint({2, 2});
        QVERIFY(s.finish());
        auto cmd = static_cast<const PaintCommand*>(doc->undoStack().command(0));
        QCOMPARE(cmd->rect(), QRect(1, 1, 2, 2));
        QCOMPARE(cmd->text(), QStringLiteral("Pintar"));
    }

    void outOfBoundsPointsAreClipped()
    {
        StrokeSession s(*doc, 0, 0, qRgba(0, 255, 0, 255), StrokeSession::Mode::Paint);
        s.addPoint({-5, -5});
        s.addPoint({20, 20});
        QVERIFY(s.finish());
        QCOMPARE(doc->sprite().cel(0, 0).pixel(7, 7), qRgba(0, 255, 0, 255));
        QCOMPARE(doc->sprite().cel(0, 0).pixel(0, 0), qRgba(0, 255, 0, 255));
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().cel(0, 0).pixel(7, 7), 0u);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(0, 0), 0u);
    }

    void strokeEntirelyOutsidePushesNothing()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        s.addPoint({-3, -3});
        s.addPoint({-1, -9});
        QVERIFY(!s.finish());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void eraseMakesTransparent()
    {
        {
            StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
            s.addPoint({4, 4});
            QVERIFY(s.finish());
        }
        StrokeSession e(*doc, 0, 0, red, StrokeSession::Mode::Erase);
        e.addPoint({4, 4});
        QVERIFY(e.finish());
        QCOMPARE(doc->sprite().cel(0, 0).pixel(4, 4), 0u);
        QCOMPARE(doc->undoStack().count(), 2);
        QCOMPARE(doc->undoStack().command(1)->text(), QStringLiteral("Apagar"));
    }

    void lockedOrHiddenLayerIsInactive()
    {
        doc->sprite().layer(0).locked = true;
        {
            StrokeSession s(*doc, 0, 0, qRgba(1, 2, 3, 255), StrokeSession::Mode::Paint);
            QVERIFY(!s.isActive());
            s.addPoint({1, 1});
            QVERIFY(!s.finish());
        }
        doc->sprite().layer(0).locked = false;
        doc->sprite().layer(0).visible = false;
        {
            StrokeSession s(*doc, 0, 0, qRgba(1, 2, 3, 255), StrokeSession::Mode::Paint);
            QVERIFY(!s.isActive());
            s.addPoint({1, 1});
            QVERIFY(!s.finish());
        }
        QCOMPARE(doc->undoStack().count(), 0);
        QVERIFY(doc->sprite().cel(0, 0).isNull());
    }

    void invalidIndicesAreInactive()
    {
        StrokeSession s(*doc, 3, 0, red, StrokeSession::Mode::Paint);
        QVERIFY(!s.isActive());
        s.addPoint({1, 1});
        QVERIFY(!s.finish());
    }

    void emptyStrokePushesNothing()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        QVERIFY(!s.finish());
        QCOMPARE(doc->undoStack().count(), 0);
    }
};

QTEST_MAIN(TstStroke)
#include "tst_stroke.moc"
