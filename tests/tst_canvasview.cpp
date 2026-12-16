#include <QtTest>

#include <QPointingDevice>

#include "CanvasView.h"
#include "Document.h"
#include "Sprite.h"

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
    void drag(Qt::MouseButton button, QPoint from, QPoint to)
    {
        QTest::mousePress(view.get(), button, {}, at(from));
        QTest::mouseMove(view.get(), at(to));
        QTest::mouseRelease(view.get(), button, {}, at(to));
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

    void setDocumentFits()
    {
        QCOMPARE(view->view().zoom(), 16);
        QCOMPARE(view->view().offset(), QPointF(72, 72));
        QCOMPARE(view->tool(), Tool::Pencil);
        QVERIFY(view->gridVisible());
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
};

QTEST_MAIN(TstCanvasView)
#include "tst_canvasview.moc"
