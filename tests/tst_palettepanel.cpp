#include <QtTest>

#include <QPushButton>

#include "Document.h"
#include "FrameOps.h"
#include "PalettePanel.h"
#include "Sprite.h"

class TstPalettePanel : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    std::unique_ptr<PalettePanel> panel;
    QWidget* grid = nullptr;
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    QList<QRgb> colors() const { return doc->sprite().palette().colors(); }
    QPushButton* button(const char* name) const { return panel->findChild<QPushButton*>(QLatin1String(name)); }

private slots:
    void init()
    {
        doc = std::make_unique<Document>(Sprite::create(16, 16));
        panel = std::make_unique<PalettePanel>();
        panel->resize(200, 300);
        panel->setDocument(doc.get());
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        grid = panel->findChild<QWidget*>(QStringLiteral("paletteGrid"));
        QVERIFY(grid);
    }
    void cleanup()
    {
        panel.reset();
        doc.reset();
    }

    void showsDocumentPalette()
    {
        const QRect last = panel->cellRect(31);
        QVERIFY(last.isValid());
        QCOMPARE(last.size(), QSize(16, 16));
        QVERIFY(grid->rect().contains(last));
        QVERIFY(panel->cellRect(32).isEmpty());
        QCOMPARE(panel->selectedIndex(), -1);
        QVERIFY(!button("removeColorButton")->isEnabled());
    }

    void clickEmitsColorPerButton()
    {
        QSignalSpy spy(panel.get(), &PalettePanel::colorClicked);
        QTest::mouseClick(grid, Qt::LeftButton, {}, panel->cellRect(13).center());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).value<QRgb>(), qRgba(0xf2, 0xa4, 0x3c, 255));
        QCOMPARE(spy.last().at(1).toBool(), true);
        QTest::mouseClick(grid, Qt::RightButton, {}, panel->cellRect(13).center() + QPoint(1, 0));
        QCOMPARE(spy.last().at(1).toBool(), false);
        QCOMPARE(panel->selectedIndex(), 13);
        QVERIFY(button("removeColorButton")->isEnabled());
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void addAppendsCurrentColor()
    {
        panel->setCurrentColor(R);
        QTest::mouseClick(button("addColorButton"), Qt::LeftButton);
        QCOMPARE(colors().size(), 33);
        QCOMPARE(colors().last(), R);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Adicionar cor"));
        QVERIFY(panel->cellRect(32).isValid());
    }

    void removeDeletesSelected()
    {
        const QRgb second = colors().at(1);
        QTest::mouseClick(grid, Qt::LeftButton, {}, panel->cellRect(0).center());
        QTest::mouseClick(button("removeColorButton"), Qt::LeftButton);
        QCOMPARE(colors().size(), 31);
        QCOMPARE(colors().first(), second);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Remover cor"));
    }

    void dragReorders()
    {
        const QRgb first = colors().at(0);
        const QRgb fourth = colors().at(3);
        QTest::mousePress(grid, Qt::LeftButton, {}, panel->cellRect(0).center() + QPoint(-1, 1));
        QTest::mouseMove(grid, panel->cellRect(3).center() + QPoint(-1, 1));
        QTest::mouseRelease(grid, Qt::LeftButton, {}, panel->cellRect(3).center() + QPoint(-1, 1));
        QCOMPARE(colors().at(3), first);
        QCOMPARE(colors().at(2), fourth);
        QCOMPARE(colors().size(), 32);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Mover cor"));
        QCOMPARE(panel->selectedIndex(), 3);
    }

    void doubleClickEditsViaHook()
    {
        QRgb asked = 0;
        panel->askColor = [&](QRgb current) -> std::optional<QRgb> {
            asked = current;
            return B;
        };
        const QRgb before = colors().at(2);
        QTest::mouseDClick(grid, Qt::LeftButton, {}, panel->cellRect(2).center() + QPoint(1, 1));
        QCOMPARE(asked, before);
        QCOMPARE(colors().at(2), B);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Editar cor"));
    }

    void doubleClickRecolorsWhenLinked()
    {
        const QRgb old = colors().at(2);
        doc->sprite().ensureCel(0, 0).setPixel(4, 4, old);
        QVERIFY(setPaletteLinked(*doc, true));
        panel->askColor = [&](QRgb) -> std::optional<QRgb> { return B; };
        QTest::mouseDClick(grid, Qt::LeftButton, {}, panel->cellRect(2).center() + QPoint(1, 1));
        QCOMPARE(colors().at(2), B);
        QCOMPARE(doc->sprite().cel(0, 0).pixel(4, 4), B);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Editar cor"));
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().cel(0, 0).pixel(4, 4), old);
        QCOMPARE(colors().at(2), old);
    }

    void cancelledEditPushesNothing()
    {
        panel->askColor = [](QRgb) -> std::optional<QRgb> { return std::nullopt; };
        QTest::mouseDClick(grid, Qt::LeftButton, {}, panel->cellRect(2).center() + QPoint(-1, -1));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void followsUndo()
    {
        panel->setCurrentColor(R);
        QTest::mouseClick(button("addColorButton"), Qt::LeftButton);
        QVERIFY(panel->cellRect(32).isValid());
        doc->undoStack().undo();
        QVERIFY(panel->cellRect(32).isEmpty());
    }

    void addDisabledAtLimit()
    {
        doc->sprite().palette().setColors(QList<QRgb>(256, R));
        doc->notifyPaletteChanged();
        QVERIFY(!button("addColorButton")->isEnabled());
    }

    void nullDocumentIsEmpty()
    {
        panel->setDocument(nullptr);
        QVERIFY(panel->cellRect(0).isEmpty());
        QVERIFY(!button("addColorButton")->isEnabled());
    }
    void rampButtonEmits()
    {
        QPushButton* ramp = button("rampButton");
        QVERIFY(ramp);
        QCOMPARE(ramp->text(), QStringLiteral("Rampa…"));
        QSignalSpy spy(panel.get(), &PalettePanel::rampRequested);
        ramp->click();
        QCOMPARE(spy.count(), 1);
    }
};

QTEST_MAIN(TstPalettePanel)
#include "tst_palettepanel.moc"
