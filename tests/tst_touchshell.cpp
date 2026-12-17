#include <QtTest>

#include <QAction>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QToolButton>

#include "TouchLayout.h"
#include "TouchShell.h"

class TstTouchShell : public QObject
{
    Q_OBJECT
    std::unique_ptr<TouchShell> shell;
    QList<QAction*> actions;
    QWidget* canvas = nullptr;
    QWidget* palette = nullptr;
    QList<QWidget*> panels;

    QAction* action(const QString& text)
    {
        auto* a = new QAction(text, this);
        actions << a;
        return a;
    }
    void make(int toolCount = 9)
    {
        TouchShellParts parts;
        canvas = new QWidget;
        canvas->setObjectName(QStringLiteral("canvas"));
        parts.canvas = canvas;
        for (int i = 0; i < toolCount; ++i)
            parts.tools << action(QStringLiteral("F%1").arg(i));
        palette = new QWidget;
        palette->setMinimumHeight(32);
        parts.palette = palette;
        panels.clear();
        for (const QString& name : {QStringLiteral("Camadas"), QStringLiteral("Quadros"), QStringLiteral("Prévia"),
                                    QStringLiteral("Pincel")}) {
            auto* panel = new QLabel(name);
            panels << panel;
            parts.panels.append({name, panel});
        }
        parts.menu = action(QStringLiteral("Menu"));
        parts.undo = action(QStringLiteral("Desfazer"));
        parts.redo = action(QStringLiteral("Refazer"));
        parts.play = action(QStringLiteral("Tocar/Pausar"));
        parts.swapColors = action(QStringLiteral("Trocar cores"));
        for (const QString& name : {QStringLiteral("Recortar"), QStringLiteral("Copiar"), QStringLiteral("Colar"),
                                    QStringLiteral("Girar"), QStringLiteral("Espelhar ↔"), QStringLiteral("Espelhar ↕"),
                                    QStringLiteral("Confirmar"), QStringLiteral("Cancelar")})
            parts.context << action(name);
        shell = std::make_unique<TouchShell>(parts);
    }
    void showAt(QSize size)
    {
        shell->resize(size);
        if (!shell->isVisible()) {
            shell->show();
            QVERIFY(QTest::qWaitForWindowExposed(shell.get()));
        }
        QCoreApplication::processEvents();
        QCOMPARE(shell->size(), size);
    }
    QWidget* part(const char* name) const { return shell->findChild<QWidget*>(QLatin1String(name)); }
    QRect rectOf(QWidget* w) const { return QRect(w->mapTo(shell.get(), QPoint(0, 0)), w->size()); }
    QToolButton* tab(const QString& text) const
    {
        for (QToolButton* b : part("touch-tabs")->findChildren<QToolButton*>())
            if (b->text() == text)
                return b;
        return nullptr;
    }

private slots:
    void cleanup()
    {
        shell.reset();
        qDeleteAll(actions);
        actions.clear();
    }

    void layoutRules()
    {
        QCOMPARE(chooseTouchLayout(QSize(360, 740)), TouchLayout::Portrait);
        QCOMPARE(chooseTouchLayout(QSize(740, 360)), TouchLayout::Landscape);
        QCOMPARE(chooseTouchLayout(QSize(1280, 800)), TouchLayout::Tablet);
        QCOMPARE(chooseTouchLayout(QSize(899, 700)), TouchLayout::Portrait);
        QCOMPARE(chooseTouchLayout(QSize(600, 499)), TouchLayout::Landscape);
        QCOMPARE(chooseTouchLayout(QSize(599, 400)), TouchLayout::Portrait);
        QCOMPARE(kTouchTarget, 48);
        QCOMPARE(kTouchSpacing, 8);
    }

    void buttonsAreTouchSized()
    {
        make();
        for (QSize size : {QSize(360, 740), QSize(740, 360), QSize(1280, 800)}) {
            showAt(size);
            shell->setContextVisible(true);
            QCoreApplication::processEvents();
            for (const char* name : {"touch-topbar", "touch-tools", "touch-tabs", "touch-context"}) {
                const QList<QToolButton*> buttons = part(name)->findChildren<QToolButton*>();
                QVERIFY2(!buttons.isEmpty(), name);
                for (QToolButton* b : buttons) {
                    QVERIFY2(b->width() >= kTouchTarget && b->height() >= kTouchTarget,
                             qPrintable(QStringLiteral("%1 %2: %3×%4").arg(QLatin1String(name), b->text())
                                            .arg(b->width()).arg(b->height())));
                }
            }
        }
    }

    void portraitArrangement()
    {
        make();
        showAt(QSize(360, 740));
        QCOMPARE(shell->currentLayout(), TouchLayout::Portrait);
        const QRect top = rectOf(part("touch-topbar")), tools = rectOf(part("touch-tools")),
                    tabs = rectOf(part("touch-tabs")), pal = rectOf(part("touch-palette")), can = rectOf(canvas);
        QCOMPARE(top.top(), 0);
        QCOMPARE(top.width(), 360);
        QVERIFY(can.top() >= top.bottom());
        QVERIFY(pal.top() >= can.bottom());
        QVERIFY(tools.top() >= pal.bottom());
        QVERIFY(tabs.top() >= tools.bottom());
        QCOMPARE(tabs.bottom(), 739);
        QVERIFY(part("touch-palette")->isAncestorOf(palette));
        QVERIFY(!part("touch-side")->isVisible());
        QVERIFY(!part("touch-sheet")->isVisible());
        QCOMPARE(shell->openPanelIndex(), -1);
    }

    void landscapeArrangement()
    {
        make();
        showAt(QSize(740, 360));
        QCOMPARE(shell->currentLayout(), TouchLayout::Landscape);
        const QRect tools = rectOf(part("touch-tools")), pal = rectOf(part("touch-palette")), can = rectOf(canvas);
        QVERIFY(tools.right() < can.left());
        QVERIFY(pal.left() > can.right());
        QVERIFY(can.width() > 740 / 2);
        QVERIFY(!part("touch-side")->isVisible());
    }

    void tabletHasSideColumn()
    {
        make();
        showAt(QSize(1280, 800));
        QCOMPARE(shell->currentLayout(), TouchLayout::Tablet);
        QWidget* side = part("touch-side");
        QVERIFY(side->isVisible());
        QVERIFY(!part("touch-sheet")->isVisible());
        QVERIFY(side->isAncestorOf(palette));
        QVERIFY(side->isAncestorOf(panels.at(0)));
        QVERIFY(panels.at(0)->isVisible());
        QVERIFY(rectOf(side).left() > rectOf(canvas).right());
        QVERIFY(rectOf(part("touch-tools")).right() < rectOf(canvas).left());
        QVERIFY(!shell->handleBack());
    }

    void openPanelSheet()
    {
        make();
        showAt(QSize(360, 740));
        shell->openPanel(0);
        QCoreApplication::processEvents();
        QWidget* sheet = part("touch-sheet");
        QVERIFY(sheet->isVisible());
        QVERIFY(sheet->isAncestorOf(panels.at(0)));
        QVERIFY(panels.at(0)->isVisible());
        QVERIFY(sheet->height() <= 0.6 * 740);
        QVERIFY(rectOf(sheet).bottom() <= rectOf(part("touch-tabs")).top());
        QVERIFY(tab(QStringLiteral("Camadas"))->isChecked());
        QVERIFY(shell->handleBack());
        QVERIFY(!sheet->isVisible());
        QCOMPARE(shell->openPanelIndex(), -1);
        QVERIFY(!shell->handleBack());
        // Tocar na aba abre; tocar de novo fecha.
        tab(QStringLiteral("Quadros"))->click();
        QCOMPARE(shell->openPanelIndex(), 1);
        tab(QStringLiteral("Quadros"))->click();
        QCOMPARE(shell->openPanelIndex(), -1);
    }

    void landscapeSheetOpensAtSide()
    {
        make();
        showAt(QSize(740, 360));
        shell->openPanel(2);
        QCoreApplication::processEvents();
        QWidget* sheet = part("touch-sheet");
        QVERIFY(sheet->isVisible());
        QVERIFY(sheet->width() <= 0.5 * 740);
        QVERIFY(rectOf(sheet).right() < rectOf(part("touch-palette")).left());
        QVERIFY(panels.at(2)->isVisible());
    }

    void rotateKeepsOpenPanel()
    {
        make();
        showAt(QSize(360, 740));
        shell->openPanel(1);
        QCoreApplication::processEvents();
        QWidget* frames = panels.at(1);
        showAt(QSize(740, 360));
        QCOMPARE(shell->currentLayout(), TouchLayout::Landscape);
        QCOMPARE(shell->openPanelIndex(), 1);
        QVERIFY(frames->isVisible());
        showAt(QSize(1280, 800));
        QCOMPARE(shell->currentLayout(), TouchLayout::Tablet);
        QCOMPARE(shell->openPanelIndex(), 1);
        QVERIFY(tab(QStringLiteral("Quadros"))->isChecked());
        QVERIFY(frames->isVisible());
        showAt(QSize(360, 740));
        QCOMPARE(shell->openPanelIndex(), 1);
        QVERIFY(frames->isVisible());
    }

    void contextBarToggles()
    {
        make();
        showAt(QSize(360, 740));
        QWidget* context = part("touch-context");
        QVERIFY(!context->isVisible());
        const int canvasHeight = canvas->height();
        shell->setContextVisible(true);
        QCoreApplication::processEvents();
        QVERIFY(context->isVisible());
        QVERIFY(rectOf(context).bottom() <= rectOf(part("touch-tools")).top());
        QVERIFY(canvas->height() < canvasHeight);
        QCOMPARE(context->findChildren<QToolButton*>().size(), 8);
        shell->setContextVisible(false);
        QCoreApplication::processEvents();
        QVERIFY(!context->isVisible());
        QCOMPARE(canvas->height(), canvasHeight);
    }

    void stripsScrollWithFingerNotMouse()
    {
        // Tela de toque no Windows/Linux: o dedo arrasta as faixas; o mouse segue só clicando.
        make(12);
        showAt(QSize(320, 568));
        auto* tools = qobject_cast<QScrollArea*>(part("touch-tools"));
        QVERIFY(tools);
        QWidget* vp = tools->viewport();
        QVERIFY(tools->horizontalScrollBar()->maximum() > 0);
        QVERIFY(QScroller::hasScroller(vp));

        const QPoint from(vp->width() - 10, vp->height() / 2);
        QTest::mousePress(vp, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 10; ++i)
            QTest::mouseMove(vp, from - QPoint(20 * i, 0), 10);
        QTest::mouseRelease(vp, Qt::LeftButton, {}, from - QPoint(200, 0));
        QTest::qWait(100);
        QCOMPARE(tools->horizontalScrollBar()->value(), 0);

        QPointingDevice* finger = QTest::createTouchDevice();
        QTest::touchEvent(vp, finger).press(0, from);
        for (int i = 1; i <= 10; ++i) {
            QTest::qWait(10);
            QTest::touchEvent(vp, finger).move(0, from - QPoint(20 * i, 0));
        }
        QTest::touchEvent(vp, finger).release(0, from - QPoint(200, 0));
        QTRY_VERIFY(tools->horizontalScrollBar()->value() > 0);
    }

    void smallPhoneToolsScrollAndSheetCapped()
    {
        make(12);
        showAt(QSize(320, 568));
        auto* tools = qobject_cast<QScrollArea*>(part("touch-tools"));
        QVERIFY(tools);
        QVERIFY(tools->horizontalScrollBar()->maximum() > 0);
        const QList<QToolButton*> buttons = tools->widget()->findChildren<QToolButton*>();
        QCOMPARE(buttons.size(), 12);
        QToolButton* last = buttons.last();
        for (QToolButton* b : buttons)
            if (b->x() > last->x())
                last = b;
        tools->ensureWidgetVisible(last);
        QCoreApplication::processEvents();
        const QRect inViewport(last->mapTo(tools->viewport(), QPoint(0, 0)), last->size());
        QVERIFY(tools->viewport()->rect().contains(inViewport));
        shell->openPanel(3);
        QCoreApplication::processEvents();
        QVERIFY(part("touch-sheet")->height() <= 0.6 * 568);
        QVERIFY(canvas->height() > 0);
    }

    void zoomToastShowsAndHides()
    {
        make();
        showAt(QSize(360, 740));
        shell->showZoom(8);
        auto* zoom = qobject_cast<QLabel*>(part("touch-zoom"));
        QVERIFY(zoom);
        QVERIFY(zoom->isVisible());
        QCOMPARE(zoom->text(), QStringLiteral("800%"));
        QTest::qWait(1100);
        QVERIFY(!zoom->isVisible());
    }

    void titleAndActions()
    {
        make();
        showAt(QSize(360, 740));
        shell->setTitle(QStringLiteral("herói.pxa•"));
        QCOMPARE(qobject_cast<QLabel*>(part("touch-title"))->text(), QStringLiteral("herói.pxa•"));
        QSignalSpy undo(actions.at(10), &QAction::triggered); // Desfazer (9 ferramentas + Menu)
        QCOMPARE(actions.at(10)->text(), QStringLiteral("Desfazer"));
        QToolButton* undoButton = nullptr;
        for (QToolButton* b : part("touch-topbar")->findChildren<QToolButton*>())
            if (b->toolTip() == QStringLiteral("Desfazer"))
                undoButton = b;
        QVERIFY(undoButton);
        undoButton->click();
        QCOMPARE(undo.count(), 1);
        actions.at(10)->setEnabled(false);
        QVERIFY(!undoButton->isEnabled());
    }
};

QTEST_MAIN(TstTouchShell)
#include "tst_touchshell.moc"
