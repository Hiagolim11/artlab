#include <QtTest>

#include <QListWidget>
#include <QPushButton>
#include <QSlider>

#include "Document.h"
#include "LayerOps.h"
#include "LayersPanel.h"
#include "Sprite.h"

class TstLayersPanel : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    std::unique_ptr<LayersPanel> panel;
    QListWidget* list = nullptr;

    Sprite& s() { return doc->sprite(); }
    QPushButton* button(const char* name) const { return panel->findChild<QPushButton*>(QLatin1String(name)); }
    QStringList names()
    {
        QStringList n;
        for (int i = 0; i < s().layerCount(); ++i)
            n << s().layer(i).name;
        return n;
    }
    QStringList rows() const
    {
        QStringList r;
        for (int i = 0; i < list->count(); ++i)
            r << list->item(i)->text();
        return r;
    }

private slots:
    void init()
    {
        auto sprite = Sprite::create(8, 8);
        sprite->layer(0).name = QStringLiteral("A");
        sprite->addLayer(QStringLiteral("B"));
        sprite->addLayer(QStringLiteral("C"));
        doc = std::make_unique<Document>(std::move(sprite));
        panel = std::make_unique<LayersPanel>();
        panel->setDocument(doc.get());
        panel->resize(240, 360);
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        list = panel->findChild<QListWidget*>(QStringLiteral("layerList"));
        QVERIFY(list);
    }
    void cleanup()
    {
        panel.reset();
        doc.reset();
    }

    void listsTopFirst()
    {
        QCOMPARE(rows(), (QStringList{"C", "B", "A"}));
        QCOMPARE(panel->currentLayer(), 0);
        QCOMPARE(list->currentRow(), 2);
        QCOMPARE(list->dragDropMode(), QAbstractItemView::InternalMove);
    }

    void clickingRowSelectsLayer()
    {
        QSignalSpy spy(panel.get(), &LayersPanel::currentLayerChanged);
        list->setCurrentItem(list->item(0));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).toInt(), 2);
        list->setCurrentItem(list->item(2));
        QCOMPARE(spy.last().at(0).toInt(), 0);
        QCOMPARE(panel->currentLayer(), 0);
    }

    void setCurrentLayerSelectsRow()
    {
        QSignalSpy spy(panel.get(), &LayersPanel::currentLayerChanged);
        panel->setCurrentLayer(1);
        QCOMPARE(list->currentRow(), 1);
        QCOMPARE(spy.count(), 1);
        panel->setCurrentLayer(1);
        QCOMPARE(spy.count(), 1);
    }

    void addAndDuplicateSelectNewLayer()
    {
        QTest::mouseClick(button("addLayerButton"), Qt::LeftButton);
        QCOMPARE(s().layerCount(), 4);
        QCOMPARE(panel->currentLayer(), 1);
        QCOMPARE(list->currentRow(), 2);
        QTest::mouseClick(button("duplicateLayerButton"), Qt::LeftButton);
        QCOMPARE(s().layerCount(), 5);
        QCOMPARE(panel->currentLayer(), 2);
        QCOMPARE(rows().size(), 5);
    }

    void deleteDisabledWithOneLayer()
    {
        QVERIFY(button("deleteLayerButton")->isEnabled());
        auto single = std::make_unique<Document>(Sprite::create(4, 4));
        panel->setDocument(single.get());
        QVERIFY(!button("deleteLayerButton")->isEnabled());
        panel->setDocument(doc.get());
    }

    void deleteRemovesCurrent()
    {
        panel->setCurrentLayer(1);
        QTest::mouseClick(button("deleteLayerButton"), Qt::LeftButton);
        QCOMPARE(names(), (QStringList{"A", "C"}));
        QCOMPARE(rows(), (QStringList{"C", "A"}));
    }

    void checkboxTogglesVisibility()
    {
        list->item(1)->setCheckState(Qt::Unchecked);
        QVERIFY(!s().layer(1).visible);
        QCOMPARE(doc->undoStack().count(), 1);
        doc->undoStack().undo();
        QCOMPARE(list->item(1)->checkState(), Qt::Checked);
    }

    void lockButtonLocksCurrent()
    {
        panel->setCurrentLayer(2);
        auto* lock = button("lockButton");
        QVERIFY(lock->isCheckable());
        QVERIFY(list->item(0)->icon().isNull());
        QTest::mouseClick(lock, Qt::LeftButton);
        QVERIFY(s().layer(2).locked);
        QVERIFY(!list->item(0)->icon().isNull());
        panel->setCurrentLayer(0);
        QVERIFY(!lock->isChecked());
        panel->setCurrentLayer(2);
        QVERIFY(lock->isChecked());
    }

    void opacitySliderIsOneStep()
    {
        auto* slider = panel->findChild<QSlider*>(QStringLiteral("opacitySlider"));
        QVERIFY(slider);
        QCOMPARE(slider->maximum(), 100);
        QCOMPARE(slider->value(), 100);
        slider->setValue(80);
        slider->setValue(50);
        QCOMPARE(s().layer(0).opacityPercent, 50);
        QCOMPARE(doc->undoStack().count(), 1);
        doc->undoStack().undo();
        QCOMPARE(slider->value(), 100);
    }

    void editingNameRenames()
    {
        list->item(0)->setText(QStringLiteral("Corpo"));
        QCOMPARE(s().layer(2).name, QStringLiteral("Corpo"));
        list->item(0)->setText(QStringLiteral("  "));
        QCOMPARE(s().layer(2).name, QStringLiteral("Corpo"));
        QCOMPARE(list->item(0)->text(), QStringLiteral("Corpo"));
    }

    void moveButtonsFollowLayer()
    {
        QVERIFY(!button("moveLayerDownButton")->isEnabled());
        QTest::mouseClick(button("moveLayerUpButton"), Qt::LeftButton);
        QCOMPARE(names(), (QStringList{"B", "A", "C"}));
        QCOMPARE(panel->currentLayer(), 1);
        QTest::mouseClick(button("moveLayerDownButton"), Qt::LeftButton);
        QCOMPARE(names(), (QStringList{"A", "B", "C"}));
        QCOMPARE(panel->currentLayer(), 0);
        panel->setCurrentLayer(2);
        QVERIFY(!button("moveLayerUpButton")->isEnabled());
    }

    void dragReorders()
    {
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 3));
        QCOMPARE(names(), (QStringList{"C", "A", "B"}));
        QCOMPARE(doc->undoStack().count(), 1);
        QTRY_COMPARE(rows(), (QStringList{"B", "A", "C"}));
    }

    void mergeDownButton()
    {
        QVERIFY(!button("mergeDownButton")->isEnabled());
        panel->setCurrentLayer(2);
        QVERIFY(button("mergeDownButton")->isEnabled());
        QTest::mouseClick(button("mergeDownButton"), Qt::LeftButton);
        QCOMPARE(s().layerCount(), 2);
        QCOMPARE(panel->currentLayer(), 1);
    }

    void followsUndoAndClamps()
    {
        panel->setCurrentLayer(2);
        QTest::mouseClick(button("addLayerButton"), Qt::LeftButton);
        QCOMPARE(panel->currentLayer(), 3);
        QSignalSpy spy(panel.get(), &LayersPanel::currentLayerChanged);
        doc->undoStack().undo();
        QCOMPARE(s().layerCount(), 3);
        QCOMPARE(panel->currentLayer(), 2);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(rows(), (QStringList{"C", "B", "A"}));
    }

    void referenceRowIsMarked()
    {
        QImage ref(4, 4, QImage::Format_ARGB32);
        ref.fill(Qt::green);
        QCOMPARE(addReferenceLayer(*doc, ref, QStringLiteral("foto")), 0);
        QCOMPARE(rows(), (QStringList{"C", "B", "A", "foto"}));
        QVERIFY(list->item(3)->font().italic());
        QVERIFY(!list->item(0)->font().italic());
        QCOMPARE(list->item(3)->toolTip(), QStringLiteral("Camada de referência: aparece só no editor; não é exportada"));
        panel->setCurrentLayer(1); // "A", logo acima da referência
        QVERIFY(!button("mergeDownButton")->isEnabled());
        panel->setCurrentLayer(2);
        QVERIFY(button("mergeDownButton")->isEnabled());
    }

    void nullDocumentDisablesEverything()
    {
        panel->setDocument(nullptr);
        QCOMPARE(list->count(), 0);
        QVERIFY(!button("addLayerButton")->isEnabled());
    }
};

QTEST_MAIN(TstLayersPanel)
#include "tst_layerspanel.moc"
