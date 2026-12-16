#include <QtTest>

#include <QPushButton>
#include <QSpinBox>

#include "AnimationPlayer.h"
#include "Document.h"
#include "FrameOps.h"
#include "PreviewPanel.h"
#include "Sprite.h"

class TstPreviewPanel : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    std::unique_ptr<PreviewPanel> panel;
    QWidget* previewView = nullptr;
    qint64 t = 0;
    const QRgb colors[3] = {qRgb(255, 0, 0), qRgb(0, 255, 0), qRgb(0, 0, 255)};

    // Quantos pixels da prévia têm exatamente a cor `c`.
    int countOnScreen(QRgb c) const
    {
        const QImage img = previewView->grab().toImage();
        int n = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if ((img.pixel(x, y) & 0xffffff) == (c & 0xffffff))
                    ++n;
        return n;
    }

private slots:
    void init()
    {
        t = 0;
        auto sprite = Sprite::create(4, 4);
        sprite->addFrame();
        sprite->addFrame();
        for (int f = 0; f < 3; ++f)
            sprite->ensureCel(0, f).setPixel(0, 0, colors[f]);
        doc = std::make_unique<Document>(std::move(sprite));
        panel = std::make_unique<PreviewPanel>();
        panel->player().clock = [this] { return t; };
        panel->setDocument(doc.get());
        panel->resize(240, 200);
        panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel.get()));
        previewView = panel->findChild<QWidget*>(QStringLiteral("previewView"));
        QVERIFY(previewView);
    }
    void cleanup()
    {
        panel.reset();
        doc.reset();
    }

    void startsPlayingAndLoops()
    {
        QVERIFY(panel->player().isPlaying());
        auto* play = panel->findChild<QPushButton*>(QStringLiteral("previewPlayButton"));
        QVERIFY(play->isChecked());
        QCOMPARE(play->text(), QStringLiteral("Pausar"));
        QCOMPARE(panel->shownFrame(), 0);
        t = 150;
        panel->player().tick();
        QCOMPARE(panel->shownFrame(), 1);
        t = 320;
        panel->player().tick();
        QCOMPARE(panel->shownFrame(), 0);
        play->click();
        QVERIFY(!panel->player().isPlaying());
        QCOMPARE(play->text(), QStringLiteral("Tocar"));
    }

    void independentFromEditor()
    {
        panel->player().pause();
        QCOMPARE(panel->shownFrame(), 0);
        QCOMPARE(addFrame(*doc, 2, false), 3);
        QCOMPARE(panel->shownFrame(), 0);
        doc->sprite().ensureCel(0, 1).setPixel(1, 1, colors[0]);
        doc->notifyPixelsChanged(0, 1, QRect(1, 1, 1, 1));
        QCOMPARE(panel->shownFrame(), 0);
        QCOMPARE(panel->player().durations().size(), 4);
    }

    void scaleResizesImage()
    {
        panel->player().pause();
        auto* spin = panel->findChild<QSpinBox*>(QStringLiteral("previewScaleSpin"));
        QVERIFY(spin);
        QCOMPARE(panel->scale(), 2);
        QCOMPARE(spin->value(), 2);
        QCOMPARE(spin->minimum(), 1);
        QCOMPARE(spin->maximum(), 8);
        QCOMPARE(countOnScreen(colors[0]), 4);
        panel->setScale(3);
        QCOMPARE(spin->value(), 3);
        QCOMPARE(countOnScreen(colors[0]), 9);
        spin->setValue(5);
        QCOMPARE(panel->scale(), 5);
        QCOMPARE(countOnScreen(colors[0]), 25);
        panel->setScale(12);
        QCOMPARE(panel->scale(), 8);
        panel->setScale(0);
        QCOMPARE(panel->scale(), 1);
    }

    void editsInvalidateOnlyThatFrame()
    {
        panel->player().pause();
        panel->player().setFrame(1);
        QCOMPARE(countOnScreen(colors[1]), 4); // quadro 1 em cache
        panel->player().setFrame(0);
        QCOMPARE(countOnScreen(colors[0]), 4);
        const QRgb yellow = qRgb(255, 255, 0);
        doc->sprite().ensureCel(0, 1).setPixel(0, 0, yellow); // sem aviso: o cache do quadro 1 fica
        doc->sprite().ensureCel(0, 0).setPixel(0, 0, yellow);
        doc->notifyPixelsChanged(0, 0, QRect(0, 0, 1, 1));
        QCOMPARE(countOnScreen(yellow), 4);
        panel->player().setFrame(1);
        QCOMPARE(countOnScreen(colors[1]), 4);
    }

    void durationsFollowDocument()
    {
        QVERIFY(setFrameDuration(*doc, {0}, 300));
        t = 250;
        panel->player().tick();
        QCOMPARE(panel->shownFrame(), 0);
        t = 350;
        panel->player().tick();
        QCOMPARE(panel->shownFrame(), 1);
    }

    void deletingFramesClamps()
    {
        panel->player().pause();
        panel->player().setFrame(2);
        QVERIFY(deleteFrame(*doc, 2));
        QCOMPARE(panel->shownFrame(), 1);
        QCOMPARE(countOnScreen(colors[1]), 4);
    }

    void nullDocumentIsSafe()
    {
        panel->setDocument(nullptr);
        t = 500;
        panel->player().tick();
        previewView->grab();
        QCOMPARE(panel->shownFrame(), 0);
        panel->setDocument(doc.get());
        QCOMPARE(panel->shownFrame(), 0);
        QCOMPARE(countOnScreen(colors[0]), 4);
    }
};

QTEST_MAIN(TstPreviewPanel)
#include "tst_previewpanel.moc"
