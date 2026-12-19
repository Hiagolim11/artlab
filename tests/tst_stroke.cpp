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

    void cancelRestoresCelWithoutUndo()
    {
        doc->sprite().ensureCel(0, 0).setPixel(1, 1, red);
        const QImage before = doc->sprite().cel(0, 0).copy();
        {
            StrokeSession s(*doc, 0, 0, qRgba(0, 0, 255, 255), StrokeSession::Mode::Paint);
            s.addPoint({0, 0});
            s.addPoint({4, 0});
            QCOMPARE(doc->sprite().cel(0, 0).pixel(2, 0), qRgba(0, 0, 255, 255));
            s.cancel();
            QVERIFY(!s.finish());
        }
        QCOMPARE(doc->sprite().cel(0, 0), before);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void cancelOnEmptyCelLeavesNoCel()
    {
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint);
        s.addPoint({3, 3});
        s.cancel();
        QVERIFY(doc->sprite().cel(0, 0).isNull());
        QCOMPARE(doc->undoStack().count(), 0);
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
    // ---- Fase 2: pincel, simetria e pixel-perfect (sprite 16×16) ----
    void brushSize3PaintsSquare()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.brush.size = 3;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({5, 5});
        }
        const QImage& c = d.sprite().cel(0, 0);
        for (int y = 4; y <= 6; ++y)
            for (int x = 4; x <= 6; ++x)
                QCOMPARE(c.pixel(x, y), red);
        QCOMPARE(c.pixel(3, 5), 0u);
        QCOMPARE(c.pixel(7, 5), 0u);
        QCOMPARE(d.undoStack().count(), 1);
    }

    void roundBrush4PaintsTwelve()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.brush.size = 4;
        o.brush.shape = BrushShape::Round;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({8, 8});
        }
        int painted = 0;
        const QImage& c = d.sprite().cel(0, 0);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                painted += c.pixel(x, y) == red;
        QCOMPARE(painted, 12);
    }

    void bigBrushAtBorderClips()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.brush.size = 5;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({0, 0});
        }
        const QImage& c = d.sprite().cel(0, 0);
        QCOMPARE(c.pixel(2, 2), red);
        QCOMPARE(c.pixel(3, 0), 0u);
        d.undoStack().undo();
        QCOMPARE(d.sprite().cel(0, 0).pixel(0, 0), 0u);
        QCOMPARE(d.sprite().cel(0, 0).pixel(2, 2), 0u);
    }

    void symmetryMirrorsStroke()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.symmetry.horizontal = true;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({2, 3});
        }
        QCOMPARE(d.sprite().cel(0, 0).pixel(2, 3), red);
        QCOMPARE(d.sprite().cel(0, 0).pixel(13, 3), red);
        d.undoStack().undo();
        QCOMPARE(d.sprite().cel(0, 0).pixel(13, 3), 0u);
    }

    void customBrushStampsColors()
    {
        Document d(Sprite::create(16, 16));
        const QRgb A = qRgba(200, 10, 10, 255), C = qRgba(10, 10, 200, 128);
        QImage tip(2, 2, QImage::Format_ARGB32);
        tip.fill(0);
        tip.setPixel(0, 0, A);
        tip.setPixel(1, 1, C);
        StrokeOptions o;
        o.brush.shape = BrushShape::Custom;
        o.brush.image = tip;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({5, 5});
            s.addPoint({7, 5});
        }
        const QImage& cel = d.sprite().cel(0, 0);
        QCOMPARE(cel.pixel(5, 5), A);
        QCOMPARE(cel.pixel(6, 6), C);
        QCOMPARE(cel.pixel(7, 5), A);
        QCOMPARE(cel.pixel(8, 6), C);
        QCOMPARE(cel.pixel(6, 5), A); // ponto do meio da linha
        QCOMPARE(cel.pixel(5, 6), 0u); // transparente do pincel não pinta
        QCOMPARE(d.undoStack().count(), 1);
    }

    void customBrushErasesShape()
    {
        Document d(Sprite::create(16, 16));
        d.sprite().ensureCel(0, 0).fill(red);
        QImage tip(2, 1, QImage::Format_ARGB32);
        tip.fill(0);
        tip.setPixel(1, 0, qRgba(0, 255, 0, 255));
        StrokeOptions o;
        o.brush.shape = BrushShape::Custom;
        o.brush.image = tip;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Erase, o);
            s.addPoint({5, 5});
        }
        QCOMPARE(d.sprite().cel(0, 0).pixel(6, 5), 0u);
        QCOMPARE(d.sprite().cel(0, 0).pixel(5, 5), red);
    }

    void symmetryAppliesToEraser()
    {
        Document d(Sprite::create(16, 16));
        d.sprite().ensureCel(0, 0).fill(red);
        StrokeOptions o;
        o.symmetry.horizontal = true;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Erase, o);
            s.addPoint({2, 3});
        }
        QCOMPARE(d.sprite().cel(0, 0).pixel(2, 3), 0u);
        QCOMPARE(d.sprite().cel(0, 0).pixel(13, 3), 0u);
        QCOMPARE(d.sprite().cel(0, 0).pixel(3, 3), red);
    }

    void pixelPerfectRemovesLCorner()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.brush.pixelPerfect = true;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({1, 1});
            s.addPoint({2, 1});
            s.addPoint({2, 2});
        }
        const QImage& c = d.sprite().cel(0, 0);
        QCOMPARE(c.pixel(1, 1), red);
        QCOMPARE(c.pixel(2, 2), red);
        QCOMPARE(c.pixel(2, 1), 0u);
        QCOMPARE(d.undoStack().count(), 1);
        d.undoStack().undo();
        QCOMPARE(d.sprite().cel(0, 0).pixel(1, 1), 0u);
        QCOMPARE(d.sprite().cel(0, 0).pixel(2, 2), 0u);
    }

    void pixelPerfectRestoresUnderlyingPixel()
    {
        Document d(Sprite::create(16, 16));
        const QRgb blue = qRgba(0, 0, 255, 255);
        d.sprite().ensureCel(0, 0).setPixel(2, 1, blue);
        StrokeOptions o;
        o.brush.pixelPerfect = true;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({1, 1});
            s.addPoint({2, 1});
            s.addPoint({2, 2});
        }
        QCOMPARE(d.sprite().cel(0, 0).pixel(2, 1), blue);
    }

    void pixelPerfectIgnoredForBigBrushAndEraser()
    {
        Document d(Sprite::create(16, 16));
        StrokeOptions o;
        o.brush.pixelPerfect = true;
        o.brush.size = 2;
        {
            StrokeSession s(d, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({1, 1});
            s.addPoint({4, 1});
            s.addPoint({4, 4});
        }
        QCOMPARE(d.sprite().cel(0, 0).pixel(4, 1), red);

        Document e(Sprite::create(16, 16));
        e.sprite().ensureCel(0, 0).fill(red);
        StrokeOptions pe;
        pe.brush.pixelPerfect = true;
        {
            StrokeSession s(e, 0, 0, red, StrokeSession::Mode::Erase, pe);
            s.addPoint({1, 1});
            s.addPoint({2, 1});
            s.addPoint({2, 2});
        }
        QCOMPARE(e.sprite().cel(0, 0).pixel(2, 1), 0u);
    }

    void wrappedStrokeCrossesEdge()
    {
        StrokeOptions o;
        o.wrap = true;
        {
            StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({6, 2});
            s.addPoint({9, 2});
            QVERIFY(s.finish());
        }
        const QImage& cel = doc->sprite().cel(0, 0);
        int painted = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                painted += cel.pixel(x, y) == red ? 1 : 0;
        QCOMPARE(painted, 4);
        for (int x : {6, 7, 0, 1})
            QCOMPARE(cel.pixel(x, 2), red);
        doc->undoStack().undo();
        for (int x : {6, 7, 0, 1})
            QCOMPARE(doc->sprite().cel(0, 0).pixel(x, 2), 0u);
    }

    void wrappedStrokeFromNeighbourCorner()
    {
        StrokeOptions o;
        o.wrap = true;
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
        s.addPoint({-1, -1});
        s.addPoint({0, 0});
        QVERIFY(s.finish());
        QCOMPARE(doc->sprite().cel(0, 0).pixel(7, 7), red);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(0, 0), red);
    }

    void shadeStrokeShiftsOncePerStroke()
    {
        const QRgb A = qRgb(10, 10, 10), B = qRgb(100, 100, 100), C = qRgb(200, 200, 200), X = qRgb(1, 2, 3);
        doc->sprite().palette().setColors({A, B, C});
        QImage& cel = doc->sprite().ensureCel(0, 0);
        cel.setPixel(0, 0, B);
        cel.setPixel(1, 0, B);
        cel.setPixel(2, 0, X);
        StrokeOptions o;
        o.ink = Ink::Shade;
        o.shadeStep = -1;
        {
            StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({0, 0});
            s.addPoint({3, 0});
            s.addPoint({0, 0});
            QVERIFY(s.finish());
        }
        const QImage& after = doc->sprite().cel(0, 0);
        QCOMPARE(after.pixel(0, 0), A);
        QCOMPARE(after.pixel(1, 0), A);
        QCOMPARE(after.pixel(2, 0), X);
        QCOMPARE(after.pixel(3, 0), 0u);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Sombrear"));
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().cel(0, 0).pixel(0, 0), B);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(1, 0), B);
    }

    void shadeOnEmptyCelDoesNothing()
    {
        doc->sprite().palette().setColors({qRgb(10, 10, 10), qRgb(100, 100, 100)});
        StrokeOptions o;
        o.ink = Ink::Shade;
        StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
        s.addPoint({0, 0});
        s.addPoint({5, 5});
        QVERIFY(!s.finish());
        QVERIFY(doc->sprite().cel(0, 0).isNull());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void ditherStrokePaintsCheckerboard()
    {
        StrokeOptions o;
        o.ink = Ink::Dither;
        {
            StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({0, 0});
            s.addPoint({3, 0});
            QVERIFY(s.finish());
        }
        const QImage& cel = doc->sprite().cel(0, 0);
        QCOMPARE(cel.pixel(0, 0), red);
        QCOMPARE(cel.pixel(2, 0), red);
        QCOMPARE(cel.pixel(1, 0), 0u);
        QCOMPARE(cel.pixel(3, 0), 0u);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Pintar"));
    }

    void ditherFollowsImageWithMirror()
    {
        StrokeOptions o;
        o.ink = Ink::Dither;
        o.symmetry.horizontal = true;
        {
            StrokeSession s(*doc, 0, 0, red, StrokeSession::Mode::Paint, o);
            s.addPoint({1, 1});
            QVERIFY(s.finish());
        }
        QCOMPARE(doc->sprite().cel(0, 0).pixel(1, 1), red);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(6, 1), 0u);
    }
};


QTEST_MAIN(TstStroke)
#include "tst_stroke.moc"
