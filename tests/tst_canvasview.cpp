#include <QtTest>

#include <QPointingDevice>
#include <QShortcut>

#include <cmath>

#include "CanvasOps.h"
#include "CanvasView.h"
#include "Document.h"
#include "Theme.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "PaletteVariants.h"
#include "Sprite.h"
#include "SpriteSlices.h"
#include "StrokeSession.h"
#include "TilemapOps.h"
#include "ToolOptions.h"

class TstCanvasView : public QObject
{
    Q_OBJECT
    std::unique_ptr<CanvasView> view;
    std::unique_ptr<Document> doc;
    const QRgb primary = qRgba(255, 0, 0, 255);
    const QRgb secondary = qRgba(0, 0, 255, 255);

    QPoint at(QPoint pixel) const
    {
        return view->view().pixelRectToWidget(QRect(pixel, QSize(1, 1))).center().toPoint();
    }
    QRgb px(int x, int y) const
    {
        const QImage& cel = doc->sprite().cel(0, 0);
        return cel.isNull() ? 0u : cel.pixel(x, y);
    }
    QRgb pxl(int layer, int x, int y) const
    {
        const QImage& cel = doc->sprite().cel(layer, 0);
        return cel.isNull() ? 0u : cel.pixel(x, y);
    }
    void setPixel(int x, int y, QRgb c) { doc->sprite().ensureCel(0, 0).setPixel(x, y, c); }
    void fillCel(QRgb c) { doc->sprite().ensureCel(0, 0).fill(c); }
    void sendTablet(QEvent::Type type, QPoint p, Qt::MouseButtons buttons, QPointingDevice::PointerType pointer)
    {
        static QPointingDevice pen(QStringLiteral("caneta"), 4242, QInputDevice::DeviceType::Stylus,
                                   QPointingDevice::PointerType::Pen,
                                   QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
        static QPointingDevice eraser(QStringLiteral("caneta-borracha"), 4243, QInputDevice::DeviceType::Stylus,
                                      QPointingDevice::PointerType::Eraser,
                                      QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
        QTabletEvent ev(type, pointer == QPointingDevice::PointerType::Eraser ? &eraser : &pen, QPointF(p),
                        view->mapToGlobal(QPointF(p)), 0.5, 0, 0, 0, 0, 0, Qt::NoModifier, Qt::LeftButton, buttons);
        QCoreApplication::sendEvent(view.get(), &ev);
    }
    // Lápis com R em (2,2), seleção só nesse pixel e a ferramenta Mover arrastando para (5,5).
    void liftAndMoveTo55()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        doc->setSelection(QRect(2, 2, 1, 1));
        view->setTool(Tool::Move);
        drag(Qt::LeftButton, {2, 2}, {5, 5});
    }
    void drag(Qt::MouseButton button, QPoint from, QPoint to)
    {
        QTest::mousePress(view.get(), button, {}, at(from));
        QTest::mouseMove(view.get(), at(to));
        QTest::mouseRelease(view.get(), button, {}, at(to));
    }
    // Documento com `n` quadros, reaplicado na vista.
    void useFrames(int n)
    {
        while (doc->sprite().frameCount() < n)
            doc->sprite().addFrame();
        view->setDocument(doc.get());
    }
    QRgb screen(QPoint pixel) const { return view->grab().toImage().pixel(at(pixel)); }
    // Arrasto passando por vários pixels, com teclas apertadas desde o clique.
    void dragPath(const QVector<QPoint>& pixels, Qt::KeyboardModifiers mods = {})
    {
        QTest::mousePress(view.get(), Qt::LeftButton, mods, at(pixels.front()));
        for (qsizetype i = 1; i < pixels.size(); ++i)
            QTest::mouseMove(view.get(), at(pixels[i]));
        QTest::mouseRelease(view.get(), Qt::LeftButton, mods, at(pixels.back()));
    }
    void block(QPoint topLeft, QRgb c)
    {
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                setPixel(topLeft.x() + dx, topLeft.y() + dy, c);
    }
    // Documento 32×16 com a camada 1 de tilemap (peça 8×8, grade 4×2) e as peças vermelha (0) e azul (1).
    void useTilemap()
    {
        view->setDocument(nullptr);
        doc = std::make_unique<Document>(Sprite::create(32, 16));
        QCOMPARE(addTilemapLayer(*doc, 0, QSize(8, 8)), 1);
        for (QRgb c : {primary, secondary}) {
            QImage tile(8, 8, QImage::Format_ARGB32);
            tile.fill(c);
            addTile(*doc, tile);
        }
        doc->undoStack().clear();
        view->setDocument(doc.get());
        view->setCurrentLayer(1);
    }
    std::vector<int> cells() const { return doc->sprite().layer(1).tilemap->cells; }
    static bool differsNear(const QImage& a, const QImage& b, QPoint p)
    {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (a.pixel(p + QPoint(dx, dy)) != b.pixel(p + QPoint(dx, dy)))
                    return true;
        return false;
    }
    QRect spriteOnScreen() const
    {
        return view->view().pixelRectToWidget(QRect(0, 0, 16, 16)).toAlignedRect();
    }
    static QPointingDevice* touchScreen()
    {
        static QPointingDevice* device = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        return device;
    }
    static Theme cripta() { return *loadTheme(QStringLiteral(":/themes/cripta"), nullptr); }
    // Guarda a região de cada pintura do canvas.
    struct PaintRecorder : QObject
    {
        QList<QRegion> regions;
        bool eventFilter(QObject*, QEvent* e) override
        {
            if (e->type() == QEvent::Paint)
                regions << static_cast<QPaintEvent*>(e)->region();
            return false;
        }
    };
    // Processa as pinturas pendentes e começa a gravar as próximas.
    void startRecording(PaintRecorder& rec)
    {
        QTest::qWait(30);
        view->installEventFilter(&rec);
    }

    // Modo ladrilho com zoom 8 e o sprite (16×16) no meio: os 3×3 cabem nos 400×400 da vista.
    void tileView(bool on = true)
    {
        view->setTiled(on);
        view->view().setZoom(8);
        view->view().setOffset(QPointF(136, 136));
        view->update();
    }

private slots:
    void init()
    {
        view = std::make_unique<CanvasView>();
        view->resize(400, 400);
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view.get()));
        doc = std::make_unique<Document>(Sprite::create(16, 16));
        view->setDocument(doc.get());
        view->setColors(primary, secondary);
    }
    void cleanup()
    {
        view.reset();
        doc.reset();
    }

    void tileBrushStampsCells()
    {
        useTilemap();
        view->setTool(Tool::TileBrush);
        view->setCurrentTile(1);
        QCOMPARE(view->currentTile(), 1);
        drag(Qt::LeftButton, {2, 2}, {12, 2});
        QCOMPARE(cells(), (std::vector<int>{1, 1, -1, -1, -1, -1, -1, -1}));
        QCOMPARE(pxl(1, 10, 3), secondary);
        QCOMPARE(doc->undoStack().count(), 1);
        drag(Qt::RightButton, {2, 2}, {2, 2}); // botão direito esvazia
        QCOMPARE(cells()[0], -1);
        doc->undoStack().undo();
        QCOMPARE(cells()[0], 1);
    }

    void tileBrushFillsSkippedCells()
    {
        useTilemap();
        view->setTool(Tool::TileBrush);
        view->setCurrentTile(0);
        drag(Qt::LeftButton, {2, 10}, {30, 10}); // um movimento só, atravessando 4 células
        QCOMPARE(cells(), (std::vector<int>{-1, -1, -1, -1, 0, 0, 0, 0}));
    }

    void terrainBrushPaints()
    {
        useTilemap();
        const int terrain = addTerrain(*doc, 1, QStringLiteral("Grama"), qRgb(0, 200, 0));
        QCOMPARE(terrain, 0);
        const TerrainInfo info = doc->sprite().tileset().terrains[0];
        view->setTool(Tool::TerrainBrush);
        view->setCurrentTerrain(terrain);
        QCOMPARE(view->currentTerrain(), 0);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({12, 4}));
        QCOMPARE(cells()[1], info.tiles[15]);
        QCOMPARE(cells()[2], info.tiles[1 | 4]);
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({12, 4}));
        for (int c : cells())
            QCOMPARE(c, -1);
    }

    void tilemapToolsRefuseNormalLayer()
    {
        useTilemap();
        view->setCurrentLayer(0);
        view->setTool(Tool::TileBrush);
        view->setCurrentTile(0);
        QSignalSpy spy(view.get(), &CanvasView::tilemapToolRefused);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        QCOMPARE(spy.count(), 1);
        QVERIFY(doc->sprite().cel(0, 0).isNull());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void tileGridShownOnTilemapLayer()
    {
        useTilemap();
        view->view().setZoom(8);
        view->update();
        const QImage on = view->grab().toImage();
        view->setCurrentLayer(0);
        const QImage off = view->grab().toImage();
        // Borda entre a 1ª e a 2ª coluna de peças.
        const QRectF cell = view->view().pixelRectToWidget(QRect(8, 4, 1, 1));
        const QPoint line(int(std::floor(cell.left())), int(cell.center().y()));
        QVERIFY(on.pixel(line) != off.pixel(line));
    }

    void effectsTickNeverRepaintsSprite()
    {
        view->setTheme(cripta());
        view->setEffectsLevel(EffectsLevel::Full);
        PaintRecorder rec;
        startRecording(rec);
        view->advanceEffects(0.5);
        QTRY_VERIFY(!rec.regions.isEmpty());
        for (const QRegion& r : std::as_const(rec.regions))
            QVERIFY2(!r.intersects(spriteOnScreen()), "um tick repintou a área do sprite");
    }

    void tickWithSpriteCoveringViewIsNoop()
    {
        view->setTheme(cripta());
        view->view().setZoom(64);
        view->view().setOffset(QPointF(-100, -100));
        view->update();
        PaintRecorder rec;
        startRecording(rec);
        view->advanceEffects(0.5);
        QTest::qWait(50);
        QCOMPARE(rec.regions.size(), 0);
    }

    void offLevelIgnoresTicks()
    {
        view->setTheme(cripta());
        view->setEffectsLevel(EffectsLevel::Off);
        PaintRecorder rec;
        startRecording(rec);
        view->advanceEffects(0.5);
        QTest::qWait(50);
        QCOMPARE(rec.regions.size(), 0);
    }

    void themeOutsideSpriteOnly()
    {
        fillCel(qRgb(255, 0, 0));
        view->setGridVisible(false);
        view->setTheme(cripta());
        view->advanceEffects(1.0);
        const QImage img = view->grab().toImage();
        QVERIFY(img.pixel(2, 2) != qRgb(0x20, 0x20, 0x20));
        const QRect r = spriteOnScreen();
        for (int y = r.top(); y <= r.bottom(); ++y)
            for (int x = r.left(); x <= r.right(); ++x)
                if (img.pixel(x, y) != qRgb(255, 0, 0))
                    QFAIL(qPrintable(QStringLiteral("pixel (%1,%2) do desenho mudou de cor").arg(x).arg(y)));
    }

    void strokeWhileEffectsRun()
    {
        view->setTheme(cripta());
        view->setEffectsLevel(EffectsLevel::Full);
        QTimer ticks;
        double t = 0;
        connect(&ticks, &QTimer::timeout, view.get(), [&] { view->advanceEffects(t += 0.033); });
        ticks.start(33);
        QTest::qWait(100);
        drag(Qt::LeftButton, {1, 1}, {10, 1});
        QTest::qWait(100);
        QCOMPARE(px(1, 1), primary);
        QCOMPARE(px(5, 1), primary);
        QCOMPARE(px(10, 1), primary);
    }

    void setDocumentFits()
    {
        QCOMPARE(view->view().zoom(), 16);
        QCOMPARE(view->view().offset(), QPointF(72, 72));
        QCOMPARE(view->tool(), Tool::Pencil);
        QVERIFY(view->gridVisible());
    }

    void resizeRefitsUntilUserMovesView()
    {
        // A janela pode aparecer num tamanho provisório e o sistema esticá-la logo depois.
        view->resize(300, 700);
        ViewTransform expected;
        expected.fit(QSize(16, 16), QSize(300, 700));
        QCOMPARE(view->view().zoom(), expected.zoom());
        QCOMPARE(view->view().offset(), expected.offset());
        // Depois que o usuário mexe na vista, mudar o tamanho não a desfaz.
        view->zoomOut();
        const int zoom = view->view().zoom();
        const QPointF offset = view->view().offset();
        view->resize(500, 400);
        QCOMPARE(view->view().zoom(), zoom);
        QCOMPARE(view->view().offset(), offset);
        // "Ajustar à janela" volta a acompanhar o tamanho.
        view->zoomToFit();
        view->resize(640, 480);
        expected.fit(QSize(16, 16), QSize(640, 480));
        QCOMPARE(view->view().zoom(), expected.zoom());
        QCOMPARE(view->view().offset(), expected.offset());
    }

    void sizeChangeRefitsAndRecomposes()
    {
        view->zoomOut(); // mesmo com a vista mexida, o tamanho novo ajusta de novo
        QVERIFY(resizeCanvas(*doc, QSize(32, 24), CanvasAnchor{0, 0}));
        ViewTransform expected;
        expected.fit(QSize(32, 24), view->size());
        QCOMPARE(view->view().zoom(), expected.zoom());
        QCOMPARE(view->view().offset(), expected.offset());
        // O composto acompanha: pintar no canto novo funciona e aparece.
        drag(Qt::LeftButton, {31, 23}, {31, 23});
        QCOMPARE(doc->sprite().cel(0, 0).pixel(31, 23), primary);
        QVERIFY(!view->grab().isNull());
        doc->undoStack().undo(); // o traço
        doc->undoStack().undo(); // o tamanho
        expected.fit(QSize(16, 16), view->size());
        QCOMPARE(view->view().zoom(), expected.zoom());
        QVERIFY(!view->grab().isNull());
    }

    void leftDragPaintsPrimary()
    {
        drag(Qt::LeftButton, {1, 1}, {4, 1});
        for (int x = 1; x <= 4; ++x)
            QCOMPARE(px(x, 1), primary);
        QCOMPARE(px(5, 1), 0u);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void rightClickPaintsSecondary()
    {
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({2, 2}));
        QCOMPARE(px(2, 2), secondary);
    }

    void eraserClears()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({3, 3}));
        QCOMPARE(px(3, 3), primary);
        view->setTool(Tool::Eraser);
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({3, 3}));
        QCOMPARE(px(3, 3), 0u);
        QCOMPARE(doc->undoStack().count(), 2);
    }

    void wheelZoomsAtCursor()
    {
        QSignalSpy spy(view.get(), &CanvasView::zoomChanged);
        const QPointF pos(203, 197);
        const QPoint before = view->view().widgetToPixel(pos);
        QWheelEvent ev(pos, view->mapToGlobal(pos), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(view.get(), &ev);
        QCOMPARE(view->view().zoom(), 24);
        QCOMPARE(view->view().widgetToPixel(pos), before);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).toInt(), 24);
    }

    void smallWheelDeltasAccumulate()
    {
        // Touchpads mandam deltas pequenos; cada 120 (um "clique" da roda) é um passo de zoom.
        const QPointF pos(200, 200);
        auto wheel = [&](int dy) {
            QWheelEvent ev(pos, view->mapToGlobal(pos), QPoint(), QPoint(0, dy), Qt::NoButton, Qt::NoModifier,
                           Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(view.get(), &ev);
        };
        wheel(40);
        QCOMPARE(view->view().zoom(), 16);
        wheel(40);
        QCOMPARE(view->view().zoom(), 16);
        wheel(40);
        QCOMPARE(view->view().zoom(), 24);
        wheel(-60);
        wheel(-60);
        QCOMPARE(view->view().zoom(), 16);
    }

    void middleDragPansWithoutPainting()
    {
        const QPointF start = view->view().offset();
        QTest::mousePress(view.get(), Qt::MiddleButton, {}, QPoint(100, 100));
        QTest::mouseMove(view.get(), QPoint(130, 100));
        QTest::mouseRelease(view.get(), Qt::MiddleButton, {}, QPoint(130, 100));
        QCOMPARE(view->view().offset(), start + QPointF(30, 0));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void spaceDragPansWithoutPainting()
    {
        const QPointF start = view->view().offset();
        QTest::keyPress(view.get(), Qt::Key_Space);
        drag(Qt::LeftButton, {2, 2}, {2, 4});
        QTest::keyRelease(view.get(), Qt::Key_Space);
        QCOMPARE(view->view().offset(), start + QPointF(0, 32));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void tabletStrokePaints()
    {
        QPointingDevice pen(QStringLiteral("caneta"), 4242, QInputDevice::DeviceType::Stylus,
                            QPointingDevice::PointerType::Pen,
                            QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
        auto send = [&](QEvent::Type type, QPoint p, Qt::MouseButtons buttons) {
            QTabletEvent ev(type, &pen, QPointF(p), view->mapToGlobal(QPointF(p)), 0.5, 0, 0, 0, 0, 0,
                            Qt::NoModifier, Qt::LeftButton, buttons);
            QCoreApplication::sendEvent(view.get(), &ev);
        };
        send(QEvent::TabletPress, at({6, 6}), Qt::LeftButton);
        send(QEvent::TabletMove, at({8, 6}), Qt::LeftButton);
        send(QEvent::TabletRelease, at({8, 6}), Qt::NoButton);
        QCOMPARE(px(6, 6), primary);
        QCOMPARE(px(7, 6), primary);
        QCOMPARE(px(8, 6), primary);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void lockedLayerIgnoresInput()
    {
        doc->sprite().layer(0).locked = true;
        drag(Qt::LeftButton, {1, 1}, {4, 4});
        QVERIFY(doc->sprite().cel(0, 0).isNull());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void hoverSignalReportsPixel()
    {
        QSignalSpy spy(view.get(), &CanvasView::hoverPixelChanged);
        QTest::mouseMove(view.get(), at({5, 6}));
        QVERIFY(spy.count() >= 1);
        QCOMPARE(spy.last().at(0).toPoint(), QPoint(5, 6));
        QCOMPARE(spy.last().at(1).toBool(), true);
        QTest::mouseMove(view.get(), QPoint(5, 5));
        QCOMPARE(spy.last().at(1).toBool(), false);
    }

    void zoomShortcutsSlots()
    {
        view->zoomTo100();
        QCOMPARE(view->view().zoom(), 1);
        view->zoomIn();
        QCOMPARE(view->view().zoom(), 2);
        view->zoomOut();
        QCOMPARE(view->view().zoom(), 1);
        view->zoomToFit();
        QCOMPARE(view->view().zoom(), 16);
    }

    void renderingIsCrispNearestNeighbour()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({0, 0}));
        view->setGridVisible(false);
        // Tira o contorno de hover do pixel. Ponto único: o QTest ignora um movimento
        // para a mesma posição do último movimento, mesmo vindo de outro teste.
        QTest::mouseMove(view.get(), QPoint(2, 390));
        const QImage shot = view->grab().toImage();
        const QRect cell = view->view().pixelRectToWidget(QRect(0, 0, 1, 1)).toRect();
        // Todo o bloco de 16×16 na tela tem exatamente a cor do pixel, sem borrar.
        for (int y = cell.top(); y <= cell.bottom(); ++y)
            for (int x = cell.left(); x <= cell.right(); ++x)
                QCOMPARE(QColor(shot.pixel(x, y)).rgb(), QColor(primary).rgb());
        // O pixel vizinho (vazio) mostra o xadrez, não uma mistura com vermelho.
        const QRgb neighbour = shot.pixel(cell.right() + 2, cell.top() + 2);
        QVERIFY(qRed(neighbour) < 0x50);
    }

    void brushOptionsApply()
    {
        ToolOptions o;
        o.brush.size = 3;
        view->setToolOptions(o);
        QCOMPARE(view->toolOptions().brush.size, 3);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({5, 5}));
        for (int y = 4; y <= 6; ++y)
            for (int x = 4; x <= 6; ++x)
                QCOMPARE(px(x, y), primary);
        QCOMPARE(px(3, 5), 0u);
        QCOMPARE(px(7, 5), 0u);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void customBrushOutlineFollowsImage()
    {
        view->setGridVisible(false);
        auto shotAt = [&](QPoint pixel) {
            QTest::mouseMove(view.get(), QPoint(2, 390)); // sai e volta: o QTest ignora o mesmo ponto
            QTest::mouseMove(view.get(), at(pixel));
            return view->grab().toImage();
        };
        auto cellOf = [&](const QImage& shot, QPoint pixel) {
            return shot.copy(view->view().pixelRectToWidget(QRect(pixel, QSize(1, 1))).toAlignedRect().adjusted(-1, -1, 1, 1));
        };
        const QImage plain = shotAt({6, 6});
        QImage tip(5, 1, QImage::Format_ARGB32);
        tip.fill(qRgba(0, 200, 0, 255));
        ToolOptions o;
        o.brush.shape = BrushShape::Custom;
        o.brush.image = tip;
        view->setToolOptions(o);
        const QImage custom = shotAt({6, 6});
        QVERIFY(cellOf(plain, {8, 6}) != cellOf(custom, {8, 6})); // o contorno chega à ponta do pincel
        QCOMPARE(cellOf(plain, {6, 9}), cellOf(custom, {6, 9}));  // e não passa da altura dele
    }

    void symmetryMirrorsStroke()
    {
        ToolOptions o;
        o.symmetry.horizontal = true;
        view->setToolOptions(o);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 3}));
        QCOMPARE(px(2, 3), primary);
        QCOMPARE(px(13, 3), primary);
    }

    void pixelPerfectStroke()
    {
        ToolOptions o;
        o.brush.pixelPerfect = true;
        view->setToolOptions(o);
        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QTest::mouseMove(view.get(), at({2, 1}));
        QTest::mouseMove(view.get(), at({2, 2}));
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({2, 2}));
        QCOMPARE(px(1, 1), primary);
        QCOMPARE(px(2, 1), 0u);
        QCOMPARE(px(2, 2), primary);
    }

    void bucketFillsRegion()
    {
        view->setTool(Tool::Bucket);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({3, 3}));
        QCOMPARE(px(0, 0), primary);
        QCOMPARE(px(15, 15), primary);
        QCOMPARE(doc->undoStack().count(), 1);
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({3, 4}));
        QCOMPARE(px(9, 9), secondary);
    }

    void lineWithShiftSnaps()
    {
        view->setTool(Tool::Line);
        QTest::mousePress(view.get(), Qt::LeftButton, Qt::ShiftModifier, at({1, 1}));
        QTest::mouseMove(view.get(), at({10, 2}));
        QTest::mouseRelease(view.get(), Qt::LeftButton, Qt::ShiftModifier, at({10, 2}));
        for (int x = 1; x <= 10; ++x)
            QCOMPARE(px(x, 1), primary);
        QCOMPARE(px(10, 2), 0u);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Linha"));
    }

    void escCancelsShapeDrag()
    {
        view->setTool(Tool::Rectangle);
        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QTest::mouseMove(view.get(), at({5, 5}));
        QCOMPARE(px(5, 5), primary); // prévia
        QTest::keyClick(view.get(), Qt::Key_Escape);
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({5, 5}));
        QCOMPARE(px(1, 1), 0u);
        QCOMPARE(px(5, 5), 0u);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void ellipseOutline()
    {
        view->setTool(Tool::Ellipse);
        drag(Qt::LeftButton, {0, 0}, {4, 4});
        QCOMPARE(px(2, 0), primary);
        QCOMPARE(px(0, 2), primary);
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void variantChangesDisplayNotPixels()
    {
        const QRgb red = qRgba(255, 0, 0, 255);
        const QRgb blue = qRgba(0, 0, 255, 255);
        setPixel(3, 3, red);
        doc->sprite().paletteVariants() = {PaletteVariant{QStringLiteral("azul"), {{red, blue}}}};
        view->setDocument(doc.get());
        QCOMPARE(view->paletteVariant(), -1);
        QCOMPARE(screen({3, 3}), red);
        view->setPaletteVariant(0);
        QCOMPARE(view->paletteVariant(), 0);
        QCOMPARE(screen({3, 3}), blue);
        QCOMPARE(px(3, 3), red);
        // pintar com a variação à vista: o pixel novo é real (vermelho) e aparece trocado
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({5, 5}));
        QCOMPARE(px(5, 5), red);
        QCOMPARE(screen({5, 5}), blue);
        view->setTool(Tool::Eyedropper);
        QSignalSpy spy(view.get(), &CanvasView::colorPicked);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({3, 3}));
        QCOMPARE(spy.last().at(0).value<QRgb>(), red);
        view->setPaletteVariant(7); // não existe: original
        QCOMPARE(screen({3, 3}), red);
    }

    void eyedropperButtons()
    {
        setPixel(3, 3, secondary);
        view->setTool(Tool::Eyedropper);
        QSignalSpy spy(view.get(), &CanvasView::colorPicked);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({3, 3}));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<QRgb>(), secondary);
        QCOMPARE(spy.last().at(1).toBool(), true);
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({3, 3}));
        QCOMPARE(spy.last().at(0).value<QRgb>(), secondary);
        QCOMPARE(spy.last().at(1).toBool(), false);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void altPicksWithoutPainting()
    {
        setPixel(3, 3, secondary);
        QSignalSpy spy(view.get(), &CanvasView::colorPicked);
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::AltModifier, at({3, 3}));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<QRgb>(), secondary);
        QCOMPARE(spy.last().at(1).toBool(), true);
        QCOMPARE(px(3, 3), secondary);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void selectDragAndClickDeselect()
    {
        view->setTool(Tool::Select);
        drag(Qt::LeftButton, {2, 2}, {5, 4});
        QCOMPARE(doc->selection(), QRegion(2, 2, 4, 3));
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({10, 10}));
        QVERIFY(doc->selection().isEmpty());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void selectDragInsideLiftsContent()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        doc->setSelection(QRect(2, 2, 1, 1));
        view->setTool(Tool::Select);
        drag(Qt::LeftButton, {2, 2}, {4, 2});
        QVERIFY(view->hasFloating());
        QCOMPARE(px(4, 2), primary);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(doc->selection(), QRegion(4, 2, 1, 1));
    }

    void moveSelectionThenEnterCommits()
    {
        QSignalSpy spy(view.get(), &CanvasView::floatingChanged);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        doc->setSelection(QRect(2, 2, 1, 1));
        view->setTool(Tool::Move);
        drag(Qt::LeftButton, {2, 2}, {4, 4});
        QVERIFY(view->hasFloating());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).toBool(), true);
        drag(Qt::LeftButton, {4, 4}, {5, 5}); // continua movendo o mesmo conteúdo
        QCOMPARE(doc->undoStack().count(), 1); // soltar não confirma
        QTest::keyClick(view.get(), Qt::Key_Return);
        QVERIFY(!view->hasFloating());
        QCOMPARE(spy.count(), 2);
        QCOMPARE(spy.last().at(0).toBool(), false);
        QCOMPARE(px(5, 5), primary);
        QCOMPARE(px(2, 2), 0u);
        QCOMPARE(doc->undoStack().count(), 2);
    }

    void escCancelsFloating()
    {
        liftAndMoveTo55();
        QVERIFY(view->hasFloating());
        QTest::keyClick(view.get(), Qt::Key_Escape);
        QVERIFY(!view->hasFloating());
        QCOMPARE(px(2, 2), primary);
        QCOMPARE(px(5, 5), 0u);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void switchingToPencilCommitsFloating()
    {
        liftAndMoveTo55();
        view->setTool(Tool::Pencil);
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->undoStack().count(), 2);
        QCOMPARE(doc->undoStack().text(1), QStringLiteral("Mover"));
        QCOMPARE(px(5, 5), primary);
    }

    void switchingToSelectKeepsFloating()
    {
        liftAndMoveTo55();
        view->setTool(Tool::Select);
        QVERIFY(view->hasFloating());
    }

    void switchingLayerCommitsFloating()
    {
        doc->sprite().addLayer(QStringLiteral("Cima"));
        liftAndMoveTo55();
        view->setCurrentLayer(1);
        QCOMPARE(view->currentLayer(), 1);
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->undoStack().count(), 2);
        QCOMPARE(pxl(0, 5, 5), primary);
        QCOMPARE(pxl(1, 5, 5), 0u);
    }

    void finishInteractionCommitsFloating()
    {
        liftAndMoveTo55();
        view->finishInteraction();
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->undoStack().count(), 2);
    }

    void moveWithoutSelectionMovesLayer()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({0, 0}));
        view->setTool(Tool::Move);
        drag(Qt::LeftButton, {0, 0}, {2, 0});
        QTest::keyClick(view.get(), Qt::Key_Enter);
        QCOMPARE(px(2, 0), primary);
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(doc->undoStack().count(), 2);
    }

    void pasteImageFloatsAtSelection()
    {
        doc->setSelection(QRect(4, 4, 2, 2));
        QImage img(2, 2, QImage::Format_ARGB32);
        img.fill(primary);
        QSignalSpy tools(view.get(), &CanvasView::toolChanged);
        view->pasteImage(img);
        QVERIFY(view->hasFloating());
        QCOMPARE(view->tool(), Tool::Move);
        QCOMPARE(tools.count(), 1);
        QCOMPARE(px(4, 4), primary);
        QCOMPARE(px(5, 5), primary);
        QTest::keyClick(view.get(), Qt::Key_Return);
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Colar"));
    }

    void pasteWithoutSelectionGoesToOrigin()
    {
        QImage img(1, 1, QImage::Format_ARGB32);
        img.fill(secondary);
        view->pasteImage(img);
        QCOMPARE(px(0, 0), secondary);
        view->cancelFloating();
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void tabletEraserTipErases()
    {
        fillCel(secondary);
        sendTablet(QEvent::TabletPress, at({6, 6}), Qt::LeftButton, QPointingDevice::PointerType::Eraser);
        sendTablet(QEvent::TabletRelease, at({6, 6}), Qt::NoButton, QPointingDevice::PointerType::Eraser);
        QCOMPARE(px(6, 6), 0u);
        QCOMPARE(px(7, 6), secondary);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void hiddenLayerRepaints()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({0, 0}));
        view->setGridVisible(false);
        QTest::mouseMove(view.get(), QPoint(3, 391));
        const QPoint c = at({0, 0});
        QCOMPARE(QColor(view->grab().toImage().pixel(c)).rgb(), QColor(primary).rgb());
        QVERIFY(setLayerVisible(*doc, 0, false));
        QVERIFY(QColor(view->grab().toImage().pixel(c)).rgb() != QColor(primary).rgb());
    }

    void partialRepaintUpdatesComposite()
    {
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({7, 7}));
        view->setGridVisible(false);
        QTest::mouseMove(view.get(), QPoint(4, 392));
        (void)view->grab(); // composto pronto
        doc->sprite().ensureCel(0, 0).setPixel(9, 9, secondary);
        doc->notifyPixelsChanged(0, 0, QRect(9, 9, 1, 1));
        const QImage shot = view->grab().toImage();
        QCOMPARE(QColor(shot.pixel(at({9, 9}))).rgb(), QColor(secondary).rgb());
        QCOMPARE(QColor(shot.pixel(at({7, 7}))).rgb(), QColor(primary).rgb());
    }

    void customGridDraws()
    {
        view->setGridVisible(false);
        QTest::mouseMove(view.get(), QPoint(5, 393));
        QCOMPARE(view->customGrid(), 0);
        view->setCustomGrid(4);
        QCOMPARE(view->customGrid(), 4);
        const QRectF cell = view->view().pixelRectToWidget(QRect(4, 2, 1, 1));
        const QPoint line(int(std::floor(cell.left())), int(cell.center().y()));
        const QRgb c = view->grab().toImage().pixel(line);
        QVERIFY2(qBlue(c) > qRed(c) + 40, qPrintable(QColor(c).name()));
        const QRgb off = view->grab().toImage().pixel(line + QPoint(5, 0));
        QVERIFY(qBlue(off) < qRed(off) + 40);
    }

    void layerOperationCommitsFloatingFirst()
    {
        doc->sprite().addLayer(QStringLiteral("Cima"));
        doc->sprite().ensureCel(1, 0).setPixel(9, 9, secondary);
        liftAndMoveTo55(); // camada 0: (2,2) solto em (5,5)
        QVERIFY(view->hasFloating());
        QVERIFY(deleteLayer(*doc, 0));
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->sprite().layerCount(), 1);
        QCOMPARE(pxl(0, 9, 9), secondary); // a camada que sobrou não foi sobrescrita
        QCOMPARE(pxl(0, 5, 5), 0u);
        QCOMPARE(doc->undoStack().count(), 3); // Pintar, Mover, Apagar camada
        doc->undoStack().undo();
        doc->undoStack().undo();
        QCOMPARE(pxl(0, 2, 2), primary);
        QCOMPARE(pxl(0, 5, 5), 0u);
        QCOMPARE(pxl(1, 9, 9), secondary);
    }

    void hidingLayerCommitsFloatingFirst()
    {
        liftAndMoveTo55();
        QVERIFY(setLayerVisible(*doc, 0, false));
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->undoStack().count(), 3); // Pintar, Mover, Ocultar camada
        doc->undoStack().undo();
        doc->undoStack().undo();
        QCOMPARE(px(2, 2), primary);
        QCOMPARE(px(5, 5), 0u);
        QVERIFY(doc->sprite().layer(0).visible);
    }
    void onionShowsNeighbourTinted()
    {
        useFrames(3);
        doc->sprite().ensureCel(0, 0).setPixel(2, 2, primary);
        view->setCurrentFrame(1);
        const QRgb c = screen({2, 2});
        // 30% de #e0434f sobre o xadrez: o vermelho sobe bem acima do azul.
        QVERIFY2(qRed(c) > qBlue(c) + 25, qPrintable(QColor(c).name()));
        QVERIFY(doc->sprite().cel(0, 1).isNull());
    }

    void onionAfterIsBlue()
    {
        useFrames(3);
        doc->sprite().ensureCel(0, 2).setPixel(3, 3, primary);
        view->setCurrentFrame(1);
        const QRgb c = screen({3, 3});
        QVERIFY2(qBlue(c) > qRed(c) + 25, qPrintable(QColor(c).name()));
    }

    void onionOffDrawsNothing()
    {
        useFrames(3);
        doc->sprite().ensureCel(0, 0).setPixel(2, 2, primary);
        view->setCurrentFrame(1);
        OnionSettings o = doc->sprite().onion();
        o.enabled = false;
        doc->setOnion(o);
        const QRgb c = screen({2, 2});
        QVERIFY2(qRed(c) < 0x50, qPrintable(QColor(c).name()));
    }

    void onionAtEdgesDoesNotCrash()
    {
        useFrames(3);
        for (int f = 0; f < 3; ++f)
            doc->sprite().ensureCel(0, f).setPixel(f, f, primary);
        OnionSettings o = doc->sprite().onion();
        o.before = 3;
        o.after = 3;
        doc->setOnion(o);
        view->setCurrentFrame(0);
        const QRgb first = screen({1, 1}); // quadro 1 depois: azul
        QVERIFY2(qBlue(first) > qRed(first), qPrintable(QColor(first).name()));
        view->setCurrentFrame(2);
        const QRgb last = screen({1, 1}); // quadro 1 antes: vermelho
        QVERIFY2(qRed(last) > qBlue(last), qPrintable(QColor(last).name()));
        QCOMPARE(doc->sprite().cel(0, 2).pixel(1, 1), 0u); // nada mudou no documento
    }

    void onionFollowsEditsInOtherFrame()
    {
        useFrames(2);
        view->setCurrentFrame(1);
        const QRgb before = screen({5, 5});
        {
            StrokeSession s(*doc, 0, 0, primary, StrokeSession::Mode::Paint);
            s.addPoint({5, 5});
            QVERIFY(s.finish());
        }
        const QRgb after = screen({5, 5});
        QVERIFY2(after != before, qPrintable(QColor(after).name()));
        QVERIFY(qRed(after) > qBlue(after));
    }

    void deletingCurrentFrameClamps()
    {
        useFrames(2);
        view->setCurrentFrame(1);
        QVERIFY(deleteFrame(*doc, 1));
        QCOMPARE(view->currentFrame(), 0);
        view->grab();
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({4, 4}));
        QCOMPARE(px(4, 4), primary);
    }

    void frameOpCommitsFloating()
    {
        liftAndMoveTo55();
        QVERIFY(view->hasFloating());
        QCOMPARE(addFrame(*doc, 0, false), 1);
        QVERIFY(!view->hasFloating());
        QCOMPARE(px(5, 5), primary);
        QCOMPARE(doc->undoStack().count(), 3); // Pintar, Mover, Novo quadro
        QCOMPARE(doc->undoStack().text(2), QStringLiteral("Novo quadro"));
    }

    void enterWithFloatingIsCanvasOnly()
    {
        int fired = 0;
        QShortcut shortcut(QKeySequence(Qt::Key_Return), view.get());
        connect(&shortcut, &QShortcut::activated, this, [&] { ++fired; });
        view->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(view.get()));
        liftAndMoveTo55();
        QVERIFY(view->hasFloating());
        QTest::keyClick(view.get(), Qt::Key_Return);
        QVERIFY(!view->hasFloating());
        QCOMPARE(fired, 0);
        QTest::keyClick(view.get(), Qt::Key_Return);
        QCOMPARE(fired, 1);
    }

    void touchDrawsPixel()
    {
        QTest::touchEvent(view.get(), touchScreen()).press(0, at({2, 2}));
        QTest::touchEvent(view.get(), touchScreen()).move(0, at({4, 2}));
        QTest::touchEvent(view.get(), touchScreen()).release(0, at({4, 2}));
        QCOMPARE(px(2, 2), primary);
        QCOMPARE(px(3, 2), primary);
        QCOMPARE(px(4, 2), primary);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void pinchZoomsAroundMidpoint()
    {
        view->view().setZoom(8);
        view->view().setOffset(QPointF(40, 40));
        QSignalSpy zooms(view.get(), &CanvasView::zoomGesture);
        const QPoint a(100, 150), b(200, 150), mid(150, 150);
        const QPointF spriteUnderMid = (QPointF(mid) - view->view().offset()) / view->view().zoom();
        QTest::touchEvent(view.get(), touchScreen()).press(0, a).press(1, b);
        QTest::touchEvent(view.get(), touchScreen()).move(0, QPoint(50, 150)).move(1, QPoint(250, 150));
        QTest::touchEvent(view.get(), touchScreen()).release(0, QPoint(50, 150)).release(1, QPoint(250, 150));
        QCOMPARE(view->view().zoom(), 16);
        QVERIFY(!zooms.isEmpty());
        QCOMPARE(zooms.last().at(0).toInt(), 16);
        const QPointF nowUnderMid = (QPointF(mid) - view->view().offset()) / view->view().zoom();
        QVERIFY(std::abs(nowUnderMid.x() - spriteUnderMid.x()) < 1e-6);
        QVERIFY(std::abs(nowUnderMid.y() - spriteUnderMid.y()) < 1e-6);
        QCOMPARE(doc->undoStack().count(), 0);
        QVERIFY(doc->sprite().cel(0, 0).isNull() || px(0, 0) == 0u);
    }

    void secondFingerLeavesNoPixelAndNoUndo()
    {
        setPixel(9, 9, secondary);
        doc->undoStack().clear();
        const QImage before = doc->sprite().cel(0, 0).copy();
        QTest::touchEvent(view.get(), touchScreen()).press(0, at({2, 2}));
        QTest::touchEvent(view.get(), touchScreen()).move(0, at({5, 2}));
        QCOMPARE(px(4, 2), primary); // o traço aparece enquanto um dedo só desenha
        QTest::touchEvent(view.get(), touchScreen()).stationary(0).press(1, at({10, 10}));
        QCOMPARE(doc->sprite().cel(0, 0), before);
        QTest::touchEvent(view.get(), touchScreen()).release(0, at({5, 2})).release(1, at({10, 10}));
        QCOMPARE(doc->sprite().cel(0, 0), before);
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void touchBucketFillsOnLiftAndSecondFingerCancels()
    {
        view->setTool(Tool::Bucket);
        // O primeiro dedo de uma pinça (ou de um toque de Desfazer) não pode preencher nada.
        QTest::touchEvent(view.get(), touchScreen()).press(0, at({2, 2}));
        QTest::touchEvent(view.get(), touchScreen()).stationary(0).press(1, at({10, 10}));
        QTest::touchEvent(view.get(), touchScreen()).release(0, at({2, 2})).release(1, at({10, 10}));
        QVERIFY(doc->sprite().cel(0, 0).isNull() || px(2, 2) == 0u);
        QCOMPARE(doc->undoStack().count(), 0);
        // Um dedo só: preenche ao soltar, onde encostou.
        QTest::touchEvent(view.get(), touchScreen()).press(0, at({2, 2}));
        QVERIFY(doc->sprite().cel(0, 0).isNull() || px(2, 2) == 0u);
        QTest::touchEvent(view.get(), touchScreen()).release(0, at({2, 2}));
        QCOMPARE(px(2, 2), primary);
        QCOMPARE(px(15, 15), primary);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void twoFingerTapEmitsUndo()
    {
        QSignalSpy undo(view.get(), &CanvasView::undoRequested);
        QSignalSpy redo(view.get(), &CanvasView::redoRequested);
        QTest::touchEvent(view.get(), touchScreen()).press(0, QPoint(100, 100)).press(1, QPoint(200, 100));
        QTest::touchEvent(view.get(), touchScreen()).release(0, QPoint(100, 100)).release(1, QPoint(200, 100));
        QCOMPARE(undo.count(), 1);
        QCOMPARE(redo.count(), 0);
        QTest::touchEvent(view.get(), touchScreen())
            .press(0, QPoint(100, 100)).press(1, QPoint(150, 100)).press(2, QPoint(200, 100));
        QTest::touchEvent(view.get(), touchScreen())
            .release(0, QPoint(100, 100)).release(1, QPoint(150, 100)).release(2, QPoint(200, 100));
        QCOMPARE(undo.count(), 1);
        QCOMPARE(redo.count(), 1);
    }

    void penOnlyFingerPansWithoutPainting()
    {
        view->setPenOnly(true);
        const QPointF offset = view->view().offset();
        QTest::touchEvent(view.get(), touchScreen()).press(0, at({2, 2}));
        QTest::touchEvent(view.get(), touchScreen()).move(0, at({6, 5}));
        QTest::touchEvent(view.get(), touchScreen()).release(0, at({6, 5}));
        QVERIFY(view->view().offset() != offset);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                QCOMPARE(px(x, y), 0u);
        QCOMPARE(doc->undoStack().count(), 0);
        // A caneta ainda desenha.
        sendTablet(QEvent::TabletPress, at({1, 1}), Qt::LeftButton, QPointingDevice::PointerType::Pen);
        sendTablet(QEvent::TabletRelease, at({1, 1}), Qt::NoButton, QPointingDevice::PointerType::Pen);
        QCOMPARE(px(1, 1), primary);
    }

    void cancelInteractionRestoresSelectionAndFloating()
    {
        view->setTool(Tool::Select);
        doc->setSelection(QRect(1, 1, 2, 2));
        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({6, 6}));
        QTest::mouseMove(view.get(), at({9, 9}));
        QCOMPARE(doc->selection(), QRegion(6, 6, 4, 4));
        view->cancelInteraction();
        QCOMPARE(doc->selection(), QRegion(1, 1, 2, 2));
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({9, 9}));
        QCOMPARE(doc->selection(), QRegion(1, 1, 2, 2));

        view->setTool(Tool::Pencil);
        doc->setSelection(QRect());
        liftAndMoveTo55();
        QVERIFY(view->hasFloating());
        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({5, 5}));
        QTest::mouseMove(view.get(), at({8, 8}));
        view->cancelInteraction();
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({8, 8}));
        view->commitFloating();
        QCOMPARE(px(5, 5), primary);
        QCOMPARE(px(8, 8), 0u);
    }

    void interactionStartedOnPress()
    {
        QSignalSpy spy(view.get(), &CanvasView::interactionStarted);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QCOMPARE(spy.count(), 1);
        drag(Qt::MiddleButton, {3, 3}, {6, 6});
        QCOMPARE(spy.count(), 1);
    }

    void tiledDrawsNeighbours()
    {
        setPixel(0, 0, primary);
        tileView();
        QVERIFY(view->isTiled());
        QCOMPARE(screen({16, 0}), primary);   // vizinho da direita
        QCOMPARE(screen({0, -16}), primary);  // vizinho de cima
        QCOMPARE(screen({-16, -16}), primary); // canto
        tileView(false);
        QVERIFY(!view->isTiled());
        QVERIFY(screen({16, 0}) != primary);
    }

    void tiledStrokeFromNeighbourWraps()
    {
        tileView();
        view->setTool(Tool::Pencil);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({-1, 0}));
        QCOMPARE(px(15, 0), primary);
        drag(Qt::LeftButton, {14, 3}, {17, 3});
        for (int x : {14, 15, 0, 1})
            QCOMPARE(px(x, 3), primary);
        QCOMPARE(px(2, 3), 0u);
        QCOMPARE(screen({17, 3}), primary); // o vizinho foi repintado
    }

    void tiledPickAndFillUseWrappedPixel()
    {
        setPixel(0, 0, secondary);
        tileView();
        QSignalSpy picked(view.get(), &CanvasView::colorPicked);
        view->setTool(Tool::Eyedropper);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({16, 0}));
        QCOMPARE(picked.size(), 1);
        QCOMPARE(picked.at(0).at(0).value<QRgb>(), secondary);
        view->setTool(Tool::Bucket);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({-1, -1}));
        QCOMPARE(px(15, 15), primary);
        QCOMPARE(px(0, 0), secondary);
    }

    void tiledHoverReportsWrappedPixel()
    {
        tileView();
        QSignalSpy spy(view.get(), &CanvasView::hoverPixelChanged);
        QTest::mouseMove(view.get(), at({18, 1}));
        QVERIFY(!spy.isEmpty());
        QCOMPARE(spy.last().at(0).toPoint(), QPoint(2, 1));
        QCOMPARE(spy.last().at(1).toBool(), true);
    }

    void tiledOffDiscardsOutside()
    {
        tileView(false);
        view->setTool(Tool::Pencil);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({-1, 0}));
        QCOMPARE(px(15, 0), 0u);
        view->setTool(Tool::Bucket);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({-1, -1}));
        QCOMPARE(px(15, 15), 0u);
    }

    void pencilShadeUsesButtonDirection()
    {
        const QRgb A = qRgb(10, 10, 10), B = qRgb(100, 100, 100), C = qRgb(200, 200, 200);
        doc->sprite().palette().setColors({A, B, C});
        setPixel(2, 2, B);
        setPixel(4, 4, B);
        ToolOptions o;
        o.ink = Ink::Shade;
        view->setToolOptions(o);
        view->setTool(Tool::Pencil);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        QCOMPARE(px(2, 2), A);
        QTest::mouseClick(view.get(), Qt::RightButton, {}, at({4, 4}));
        QCOMPARE(px(4, 4), C);
    }

    void pencilDitherPaintsCheckerboard()
    {
        ToolOptions o;
        o.ink = Ink::Dither;
        view->setToolOptions(o);
        view->setTool(Tool::Pencil);
        drag(Qt::LeftButton, {0, 0}, {3, 0});
        QCOMPARE(px(0, 0), primary);
        QCOMPARE(px(2, 0), primary);
        QCOMPARE(px(1, 0), 0u);
        QCOMPARE(px(3, 0), 0u);
    }

    void eraserAndShapesIgnoreInk()
    {
        const QRgb A = qRgb(10, 10, 10), B = qRgb(100, 100, 100);
        doc->sprite().palette().setColors({A, B});
        setPixel(2, 2, B);
        ToolOptions o;
        o.ink = Ink::Shade;
        view->setToolOptions(o);
        view->setTool(Tool::Eraser);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({2, 2}));
        QCOMPARE(px(2, 2), 0u);
        o.ink = Ink::Dither;
        view->setToolOptions(o);
        view->setTool(Tool::Line);
        drag(Qt::LeftButton, {0, 5}, {3, 5});
        for (int x = 0; x <= 3; ++x)
            QCOMPARE(px(x, 5), primary);
    }
    void wandClickSelectsColor()
    {
        block({1, 1}, primary);
        view->setTool(Tool::MagicWand);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QCOMPARE(doc->selection(), QRegion(1, 1, 2, 2));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void wandShiftAddsAltSubtracts()
    {
        block({1, 1}, primary);
        block({6, 6}, primary);
        view->setTool(Tool::MagicWand);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::ShiftModifier, at({6, 6}));
        QCOMPARE(doc->selection(), QRegion(1, 1, 2, 2) + QRegion(6, 6, 2, 2));
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::AltModifier, at({1, 1}));
        QCOMPARE(doc->selection(), QRegion(6, 6, 2, 2));
    }

    void lassoDragSelectsInside()
    {
        view->setTool(Tool::Lasso);
        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({1, 1}));
        for (const QPoint& p : {QPoint(8, 1), QPoint(8, 8), QPoint(1, 8)})
            QTest::mouseMove(view.get(), at(p));
        QVERIFY(view->lassoPreview().size() >= 2);
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({1, 8}));
        QVERIFY(view->lassoPreview().isEmpty());
        QVERIFY(doc->selection().contains(QPoint(4, 4)));
        QVERIFY(doc->selection().contains(QPoint(1, 1)));
        QVERIFY(!doc->selection().contains(QPoint(9, 9)));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void lassoClickDeselects()
    {
        doc->setSelection(QRect(0, 0, 4, 4));
        view->setTool(Tool::Lasso);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({10, 10}));
        QVERIFY(doc->selection().isEmpty());
    }

    void rectSelectShiftAddsAltSubtracts()
    {
        setPixel(1, 1, secondary);
        QSignalSpy picked(view.get(), &CanvasView::colorPicked);
        view->setTool(Tool::Select);
        dragPath({{1, 1}, {4, 4}});
        dragPath({{3, 3}, {6, 6}}, Qt::ShiftModifier); // começa dentro da seleção: soma, não levanta
        QVERIFY(!view->hasFloating());
        QCOMPARE(doc->selection(), QRegion(1, 1, 4, 4) + QRegion(3, 3, 4, 4));
        dragPath({{1, 1}, {2, 2}}, Qt::AltModifier);
        QCOMPARE(doc->selection(), QRegion(1, 1, 4, 4).united(QRegion(3, 3, 4, 4)).subtracted(QRegion(1, 1, 2, 2)));
        QCOMPARE(picked.count(), 0); // Alt na seleção não é conta-gotas
    }

    void slicesAreDrawn()
    {
        const QImage plain = view->grab().toImage();
        SpriteSlice slice;
        slice.name = QStringLiteral("a");
        slice.color = qRgb(255, 0, 0);
        slice.bounds = QRect(4, 4, 6, 6);
        QVERIFY(setSlices(*doc, {slice}, QStringLiteral("Editar slices")));
        QVERIFY(view->slicesVisible());
        const QImage marked = view->grab().toImage();
        const QRectF cell = view->view().pixelRectToWidget(QRect(4, 6, 1, 1));
        const QPoint edge(int(std::floor(cell.left())), int(cell.center().y()));
        QVERIFY(differsNear(plain, marked, edge));
        view->setSlicesVisible(false);
        QVERIFY(!view->slicesVisible());
        QVERIFY(!differsNear(plain, view->grab().toImage(), edge));
    }

    void sliceCenterAndPivotDrawn()
    {
        SpriteSlice slice;
        slice.name = QStringLiteral("a");
        slice.color = qRgb(255, 0, 0);
        slice.bounds = QRect(2, 2, 10, 10);
        QVERIFY(setSlices(*doc, {slice}, QStringLiteral("Editar slices")));
        const QImage bare = view->grab().toImage();
        slice.center = QRect(2, 2, 6, 6); // linhas em x = 4 e 10, y = 4 e 10 do sprite
        slice.pivot = QPoint(5, 6);       // canto (7, 8) do sprite
        QVERIFY(setSlices(*doc, {slice}, QStringLiteral("Editar slices")));
        const QImage full = view->grab().toImage();
        const QRectF column = view->view().pixelRectToWidget(QRect(4, 5, 1, 4));
        const int x = int(std::floor(column.left()));
        bool line = false;
        for (int y = int(column.top()); y < int(column.bottom()); ++y)
            line = line || bare.pixel(x, y) != full.pixel(x, y);
        QVERIFY(line);
        const QPoint pivot = view->view().pixelRectToWidget(QRect(7, 8, 1, 1)).topLeft().toPoint();
        QVERIFY(differsNear(bare, full, pivot + QPoint(2, 0)));
    }

    void selectionOutlineFollowsShape()
    {
        const QImage plain = view->grab().toImage();
        // L: barra x 2–3, y 2–7, e pé x 4–7, y 6–7.
        doc->setSelection(QRegion(2, 2, 2, 6) + QRegion(4, 6, 4, 2));
        const QImage marked = view->grab().toImage();
        const QRectF inner = view->view().pixelRectToWidget(QRect(5, 6, 1, 1)); // quina de dentro do L
        const QRectF corner = view->view().pixelRectToWidget(QRect(7, 2, 1, 1)); // canto que ficou de fora
        QVERIFY(differsNear(plain, marked, QPoint(int(inner.center().x()), int(inner.top()))));
        QVERIFY(!differsNear(plain, marked, QPoint(int(corner.center().x()), int(corner.top()))));
    }
    void referenceIsDrawnAndPicked()
    {
        const QRgb green = qRgba(0, 200, 0, 255);
        QImage ref(2, 2, QImage::Format_ARGB32);
        ref.fill(green);
        QCOMPARE(addReferenceLayer(*doc, ref, QStringLiteral("ref")), 0);
        QVERIFY(setLayerOpacity(*doc, 0, 100));
        view->setCurrentLayer(1);
        QCOMPARE(screen({1, 1}), green);
        view->setTool(Tool::Eyedropper);
        QSignalSpy spy(view.get(), &CanvasView::colorPicked);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<QRgb>(), green);
        doc->sprite().ensureCel(1, 0).setPixel(1, 1, secondary);
        QTest::mouseClick(view.get(), Qt::LeftButton, {}, at({1, 1}));
        QCOMPARE(spy.last().at(0).value<QRgb>(), secondary);
    }

    void referenceInFrontCoversDrawing()
    {
        const QRgb green = qRgba(0, 200, 0, 255);
        fillCel(secondary);
        QImage ref(2, 2, QImage::Format_ARGB32);
        ref.fill(green);
        QCOMPARE(addReferenceLayer(*doc, ref, QStringLiteral("ref")), 0);
        QVERIFY(setLayerOpacity(*doc, 0, 100));
        QCOMPARE(screen({1, 1}), secondary); // por trás do desenho
        QVERIFY(moveLayer(*doc, 0, 1));
        QCOMPARE(screen({1, 1}), green); // acima da camada normal: por cima
    }
    void gradientDragPaints()
    {
        view->setTool(Tool::Gradient);
        drag(Qt::LeftButton, {0, 0}, {7, 0});
        QCOMPARE(px(0, 0), primary);
        QCOMPARE(px(7, 0), secondary);
        QCOMPARE(px(15, 15), secondary); // camada vazia: a cel inteira, além do fim fica a cor final
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Degradê"));

        doc->undoStack().undo();
        drag(Qt::RightButton, {0, 0}, {7, 0});
        QCOMPARE(px(0, 0), secondary);
        QCOMPARE(px(7, 0), primary);
        doc->undoStack().undo();

        QTest::mousePress(view.get(), Qt::LeftButton, {}, at({0, 0}));
        QTest::mouseMove(view.get(), at({7, 0}));
        QCOMPARE(px(7, 0), secondary); // prévia na cel
        QTest::keyClick(view.get(), Qt::Key_Escape);
        QTest::mouseRelease(view.get(), Qt::LeftButton, {}, at({7, 0}));
        QCOMPARE(px(7, 0), 0u); // a prévia saiu (desfazer deixou a cel transparente, não nula)
        QCOMPARE(px(0, 0), 0u);
        QCOMPARE(doc->undoStack().count(), 1); // o degradê com o botão direito, desfeito; nada novo
        QCOMPARE(doc->undoStack().index(), 0);
    }

    void gradientUsesOptions()
    {
        view->setTool(Tool::Gradient);
        ToolOptions o = view->toolOptions();
        o.gradientShape = GradientShape::Radial;
        o.gradientDither = GradientDither::Smooth;
        view->setToolOptions(o);
        drag(Qt::LeftButton, {8, 8}, {12, 8});
        QCOMPARE(px(8, 8), primary);
        QCOMPARE(px(8, 12), secondary); // radial: mesma distância em qualquer direção
        const QRgb mid = px(10, 8);
        QVERIFY(mid != primary && mid != secondary); // suave: cor intermediária
    }
};

QTEST_MAIN(TstCanvasView)
#include "tst_canvasview.moc"
