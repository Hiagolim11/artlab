#include <QtTest>

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>

#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "Sprite.h"
#include "Tags.h"
#include "TimelinePanel.h"

class TstTimelinePanel : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    std::unique_ptr<TimelinePanel> panel;
    QWidget* grid = nullptr;
    const QRgb R = qRgba(255, 0, 0, 255);

    Sprite& s() { return doc->sprite(); }
    template <class T>
    T* child(const char* name) const { return panel->findChild<T*>(QLatin1String(name)); }
    QPushButton* button(const char* name) const { return child<QPushButton>(name); }
    void clickHeader(int frame, Qt::KeyboardModifiers mods = {})
    {
        QTest::mouseClick(grid, Qt::LeftButton, mods, panel->headerRect(frame).center());
    }
    QRgb celPx(int layer, int frame)
    {
        const QImage& c = s().cel(layer, frame);
        return c.isNull() ? 0u : c.pixel(1, 1);
    }

private slots:
    void init()
    {
        auto sprite = Sprite::create(8, 8);
        sprite->layer(0).name = QStringLiteral("A");
        sprite->addLayer(QStringLiteral("B"));
        sprite->addFrame();
        sprite->addFrame();
        sprite->ensureCel(0, 1).setPixel(1, 1, R);
        doc = std::make_unique<Document>(std::move(sprite));
        panel = std::make_unique<TimelinePanel>();
        panel->setDocument(doc.get());
        panel->resize(520, 260);
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        grid = panel->findChild<QWidget*>(QStringLiteral("timelineGrid"));
        QVERIFY(grid);
    }
    void cleanup()
    {
        panel.reset();
        doc.reset();
    }

    void gridShowsLayersAndFrames()
    {
        const QRect header = panel->headerRect(2);
        const QRect cell = panel->cellRect(1, 2);
        QVERIFY(header.isValid());
        QVERIFY(cell.isValid());
        QCOMPARE(cell.left(), header.left());
        QVERIFY(cell.top() > header.top());
        QVERIFY(panel->cellRect(1, 2).top() < panel->cellRect(0, 2).top()); // a camada de cima primeiro
        QVERIFY(panel->cellRect(0, 3).isEmpty());
        QVERIFY(panel->headerRect(3).isEmpty());
        QVERIFY(grid->rect().contains(panel->cellRect(0, 2)));
        QCOMPARE(panel->currentFrame(), 0);
        QCOMPARE(panel->selectedFrames(), QList<int>{0});
    }

    void clickingCellSetsLayerAndFrame()
    {
        QSignalSpy frames(panel.get(), &TimelinePanel::currentFrameChanged);
        QSignalSpy layers(panel.get(), &TimelinePanel::currentLayerChanged);
        QTest::mouseClick(grid, Qt::LeftButton, {}, panel->cellRect(1, 2).center());
        QCOMPARE(frames.count(), 1);
        QCOMPARE(frames.last().at(0).toInt(), 2);
        QCOMPARE(layers.count(), 1);
        QCOMPARE(layers.last().at(0).toInt(), 1);
        QCOMPARE(panel->currentLayer(), 1);
        QCOMPARE(panel->currentFrame(), 2);
        QTest::mouseClick(grid, Qt::LeftButton, {}, panel->cellRect(1, 2).center() + QPoint(1, 1));
        QCOMPARE(frames.count(), 1);
        QCOMPARE(layers.count(), 1);
    }

    void shiftAndCtrlSelectFrames()
    {
        clickHeader(0);
        clickHeader(2, Qt::ShiftModifier);
        QCOMPARE(panel->selectedFrames(), (QList<int>{0, 1, 2}));
        QCOMPARE(panel->currentFrame(), 2);
        clickHeader(1, Qt::ControlModifier);
        QCOMPARE(panel->selectedFrames(), (QList<int>{0, 2}));
        QCOMPARE(panel->currentFrame(), 2);
        panel->setCurrentFrame(1);
        QCOMPARE(panel->selectedFrames(), QList<int>{1});
    }

    void durationAppliesToSelection()
    {
        clickHeader(0);
        clickHeader(2, Qt::ControlModifier);
        QCOMPARE(panel->selectedFrames(), (QList<int>{0, 2}));
        QCOMPARE(panel->currentFrame(), 2);
        auto* spin = child<QSpinBox>("durationSpin");
        QVERIFY(spin);
        QCOMPARE(spin->minimum(), 1);
        QCOMPARE(spin->maximum(), 60000);
        QCOMPARE(spin->value(), 100);
        spin->setValue(250);
        QCOMPARE(s().frame(0).durationMs, 250);
        QCOMPARE(s().frame(1).durationMs, 100);
        QCOMPARE(s().frame(2).durationMs, 250);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(child<QLabel>("fpsLabel")->text(), QLocale().toString(4.0, 'f', 1) + QStringLiteral(" fps"));
        QCOMPARE(panel->selectedFrames(), (QList<int>{0, 2})); // a seleção sobrevive à mudança
        spin->setValue(500);
        QCOMPARE(s().frame(0).durationMs, 500);
        QCOMPARE(s().frame(2).durationMs, 500);
        QCOMPARE(doc->undoStack().count(), 1);
    }

    void addAndDuplicateFollowNewFrame()
    {
        panel->setCurrentFrame(1);
        QSignalSpy frames(panel.get(), &TimelinePanel::currentFrameChanged);
        button("addFrameButton")->click();
        QCOMPARE(s().frameCount(), 4);
        QCOMPARE(panel->currentFrame(), 2);
        QCOMPARE(frames.last().at(0).toInt(), 2);
        QVERIFY(s().cel(0, 2).isNull());
        panel->setCurrentFrame(1);
        button("duplicateFrameButton")->click();
        QCOMPARE(s().frameCount(), 5);
        QCOMPARE(panel->currentFrame(), 2);
        QCOMPARE(celPx(0, 2), R);
    }

    void deleteDisabledWithOneFrame()
    {
        QVERIFY(button("deleteFrameButton")->isEnabled());
        auto one = std::make_unique<Document>(Sprite::create(4, 4));
        panel->setDocument(one.get());
        QVERIFY(!button("deleteFrameButton")->isEnabled());
        QVERIFY(button("addFrameButton")->isEnabled());
        panel->setDocument(nullptr);
        QVERIFY(!button("addFrameButton")->isEnabled());
        grid->repaint();
        panel->setDocument(doc.get());
        QVERIFY(button("deleteFrameButton")->isEnabled());
    }

    void moveButtonsFollowFrame()
    {
        panel->setCurrentFrame(1);
        button("moveFrameRightButton")->click();
        QCOMPARE(celPx(0, 2), R);
        QCOMPARE(panel->currentFrame(), 2);
        QVERIFY(!button("moveFrameRightButton")->isEnabled());
        panel->setCurrentFrame(0);
        QVERIFY(!button("moveFrameLeftButton")->isEnabled());
        QVERIFY(button("moveFrameRightButton")->isEnabled());
    }

    void dragHeaderReorders()
    {
        QTest::mousePress(grid, Qt::LeftButton, {}, panel->headerRect(1).center());
        QTest::mouseMove(grid, panel->headerRect(0).center());
        QTest::mouseRelease(grid, Qt::LeftButton, {}, panel->headerRect(0).center());
        QCOMPARE(celPx(0, 0), R);
        QCOMPARE(panel->currentFrame(), 0);
        QCOMPARE(doc->undoStack().count(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Mover quadro"));
    }

    void onionControlsUpdateDocument()
    {
        auto* check = child<QCheckBox>("onionCheck");
        QVERIFY(check->isChecked());
        child<QSpinBox>("onionBeforeSpin")->setValue(3);
        QCOMPARE(s().onion().before, 3);
        child<QSpinBox>("onionAfterSpin")->setValue(2);
        QCOMPARE(s().onion().after, 2);
        child<QSpinBox>("onionOpacitySpin")->setValue(55);
        QCOMPARE(s().onion().opacityPercent, 55);
        check->setChecked(false);
        QVERIFY(!s().onion().enabled);
        QCOMPARE(doc->undoStack().count(), 0);
        OnionSettings o = s().onion();
        o.before = 7;
        doc->setOnion(o);
        QCOMPARE(child<QSpinBox>("onionBeforeSpin")->value(), 7);
    }

    void followsUndoAndClamps()
    {
        panel->setCurrentFrame(2);
        button("deleteFrameButton")->click();
        QCOMPARE(s().frameCount(), 2);
        QCOMPARE(panel->currentFrame(), 1);
        doc->undoStack().undo();
        QCOMPARE(s().frameCount(), 3);
        QVERIFY(panel->currentFrame() >= 0 && panel->currentFrame() < 3);

        panel->setCurrentFrame(2);
        button("addFrameButton")->click();
        QCOMPARE(panel->currentFrame(), 3);
        QSignalSpy frames(panel.get(), &TimelinePanel::currentFrameChanged);
        doc->undoStack().undo(); // desfaz "Novo quadro": o atual sai da faixa
        QCOMPARE(s().frameCount(), 3);
        QCOMPARE(panel->currentFrame(), 2);
        QCOMPARE(frames.count(), 1);
        QCOMPARE(panel->selectedFrames(), QList<int>{2});
    }

    void playButtonEmits()
    {
        QSignalSpy spy(panel.get(), &TimelinePanel::playToggled);
        auto* play = button("playButton");
        QVERIFY(play->isCheckable());
        QCOMPARE(play->text(), QStringLiteral("Tocar"));
        play->click();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.last().at(0).toBool(), true);
        QCOMPARE(play->text(), QStringLiteral("Pausar"));
        panel->setPlaying(false);
        QVERIFY(!play->isChecked());
        QCOMPARE(play->text(), QStringLiteral("Tocar"));
        QCOMPARE(spy.count(), 1);
    }

    void addAtLimitKeepsCurrent()
    {
        while (s().frameCount() < Sprite::kMaxFrames)
            s().addFrame(100);
        doc->notifyFramesChanged();
        panel->setCurrentFrame(5);
        button("addFrameButton")->click();
        button("duplicateFrameButton")->click();
        QCOMPARE(panel->currentFrame(), 5);
        QCOMPARE(s().frameCount(), Sprite::kMaxFrames);
    }

    void linkedCelsDrawConnector()
    {
        QVERIFY(linkCels(*doc, 0, {1, 2}));
        const QImage img = grid->grab().toImage();
        const QColor text = panel->palette().color(QPalette::Text);
        auto between = [&](int layer, int a) {
            const QRect ca = panel->cellRect(layer, a), cb = panel->cellRect(layer, a + 1);
            return QColor(img.pixel((ca.center().x() + cb.center().x()) / 2, ca.center().y()));
        };
        QCOMPARE(between(0, 1), text); // camada A, quadros 2 e 3 ligados
        QVERIFY(between(0, 0) != text);
        QVERIFY(between(1, 1) != text);
    }

    void groupRowHasNoDots()
    {
        QCOMPARE(addGroup(*doc, 0), 1); // A (no grupo), Grupo 1, B
        const QImage img = grid->grab().toImage();
        auto marked = [&](int layer) {
            const QRect c = panel->cellRect(layer, 2);
            const QRgb fill = img.pixel(c.left() + 2, c.top() + 2);
            for (int y = c.top() + 4; y < c.bottom() - 3; ++y)
                for (int x = c.left() + 4; x < c.right() - 3; ++x)
                    if (img.pixel(x, y) != fill)
                        return true;
            return false;
        };
        QVERIFY(marked(0));
        QVERIFY(marked(2));
        QVERIFY(!marked(1));
    }

    void currentFrameUsesHighlight()
    {
        QPalette pal = panel->palette();
        pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#e0434f")));
        panel->setPalette(pal);
        panel->setPulse(1.0);
        const QImage img = grid->grab().toImage();
        const QRect h = panel->headerRect(0);
        QCOMPARE(QColor(img.pixel(h.left() + 2, h.top() + 2)), QColor(QStringLiteral("#e0434f")));
        const QRect other = panel->headerRect(1);
        QVERIFY(QColor(img.pixel(other.left() + 2, other.top() + 2)) != QColor(QStringLiteral("#e0434f")));
    }
    void tagBarAboveHeader()
    {
        QCOMPARE(addTag(*doc, FrameTag{QStringLiteral("walk"), 1, 2, qRgb(10, 20, 30), TagDirection::Forward}), 0);
        const int bar = panel->headerRect(0).top();
        QVERIFY(bar > 0);
        const QRect tag = panel->tagRect(0);
        QVERIFY(tag.isValid());
        QCOMPARE(tag.left(), panel->headerRect(1).left());
        QVERIFY(tag.right() <= panel->headerRect(2).right() && tag.right() > panel->headerRect(2).left());
        QVERIFY(tag.bottom() < bar);
        QVERIFY(!panel->tagRect(1).isValid());
        QVERIFY(panel->cellRect(1, 0).top() >= panel->headerRect(0).bottom());
    }

    void clickingTagEmits()
    {
        addTag(*doc, FrameTag{QStringLiteral("idle"), 0, 0, qRgb(10, 20, 30), TagDirection::Forward});
        addTag(*doc, FrameTag{QStringLiteral("walk"), 1, 2, qRgb(10, 20, 30), TagDirection::Forward});
        const int steps = doc->undoStack().count();
        QSignalSpy spy(panel.get(), &TimelinePanel::tagClicked);
        QTest::mousePress(grid, Qt::LeftButton, {}, panel->tagRect(1).center());
        QTest::mouseMove(grid, panel->headerRect(0).center());
        QTest::mouseRelease(grid, Qt::LeftButton, {}, panel->headerRect(0).center());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 1);
        QCOMPARE(panel->currentFrame(), 0);
        QCOMPARE(doc->undoStack().count(), steps);
    }

    void clickingEmptyTagBarDoesNothing()
    {
        addTag(*doc, FrameTag{QStringLiteral("walk"), 1, 1, qRgb(10, 20, 30), TagDirection::Forward});
        QSignalSpy spy(panel.get(), &TimelinePanel::tagClicked);
        panel->setCurrentFrame(1);
        const QPoint empty(panel->headerRect(2).center().x(), panel->tagRect(0).center().y());
        QTest::mouseClick(grid, Qt::LeftButton, {}, empty);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(panel->currentFrame(), 1);
    }

    void tagsRepaintOnChange()
    {
        QVERIFY(!panel->tagRect(0).isValid());
        addTag(*doc, FrameTag{QStringLiteral("walk"), 0, 2, qRgb(10, 20, 30), TagDirection::Forward});
        QVERIFY(panel->tagRect(0).isValid());
        QVERIFY(!grid->grab().isNull());
        doc->undoStack().undo();
        QVERIFY(!panel->tagRect(0).isValid());
    }
};

QTEST_MAIN(TstTimelinePanel)
#include "tst_timelinepanel.moc"
