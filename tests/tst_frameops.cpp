#include <QtTest>

#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "Sprite.h"

class TstFrameOps : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb G = qRgba(0, 255, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    Sprite& s() { return doc->sprite(); }
    int steps() const { return doc->undoStack().count(); }
    QList<int> durations()
    {
        QList<int> d;
        for (int f = 0; f < s().frameCount(); ++f)
            d << s().frame(f).durationMs;
        return d;
    }
    QRgb px(int frame) const
    {
        const QImage& cel = doc->sprite().cel(0, frame);
        return cel.isNull() ? 0u : cel.pixel(0, 0);
    }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(8, 8)); }

    void addEmptyAfterCurrent()
    {
        s().addFrame();
        s().addFrame();
        s().frame(1).durationMs = 250;
        QCOMPARE(addFrame(*doc, 1, false), 2);
        QCOMPARE(s().frameCount(), 4);
        QCOMPARE(s().frame(2).durationMs, 250);
        QVERIFY(s().cel(0, 2).isNull());
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Novo quadro"));
        QCOMPARE(addFrame(*doc, 7, false), -1);
        QCOMPARE(steps(), 1);
    }

    void duplicateCopiesCels()
    {
        s().ensureCel(0, 0).setPixel(0, 0, R);
        QCOMPARE(addFrame(*doc, 0, true), 1);
        QCOMPARE(px(1), R);
        s().ensureCel(0, 1).setPixel(0, 0, B);
        QCOMPARE(px(0), R);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Duplicar quadro"));
    }

    void duplicateCopiesEveryLayer()
    {
        s().addLayer(QStringLiteral("Cima"));
        s().ensureCel(1, 0).setPixel(3, 3, G);
        QCOMPARE(addFrame(*doc, 0, true), 1);
        QCOMPARE(s().cel(1, 1).pixel(3, 3), G);
        QCOMPARE(s().layerCount(), 2);
    }

    void deleteRefusesLastFrame()
    {
        QVERIFY(!deleteFrame(*doc, 0));
        QCOMPARE(steps(), 0);
    }

    void deleteAndUndoRestoresCels()
    {
        s().addFrame();
        s().addFrame();
        s().ensureCel(0, 0).setPixel(0, 0, R);
        s().ensureCel(0, 1).setPixel(0, 0, G);
        s().ensureCel(0, 2).setPixel(0, 0, B);
        QVERIFY(deleteFrame(*doc, 1));
        QCOMPARE(s().frameCount(), 2);
        QCOMPARE(px(1), B);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Apagar quadro"));
        doc->undoStack().undo();
        QCOMPARE(s().frameCount(), 3);
        QCOMPARE(px(0), R);
        QCOMPARE(px(1), G);
        QCOMPARE(px(2), B);
    }

    void moveReorders()
    {
        s().addFrame(20);
        s().addFrame(30);
        s().frame(0).durationMs = 10;
        QVERIFY(moveFrame(*doc, 0, 2));
        QCOMPARE(durations(), (QList<int>{20, 30, 10}));
        QVERIFY(!moveFrame(*doc, 0, 9));
        QVERIFY(!moveFrame(*doc, 1, 1));
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Mover quadro"));
        doc->undoStack().undo();
        QCOMPARE(durations(), (QList<int>{10, 20, 30}));
    }

    void durationsOnManyFramesIsOneStep()
    {
        s().addFrame();
        s().addFrame();
        QVERIFY(setFrameDuration(*doc, {0, 2}, 80));
        QCOMPARE(durations(), (QList<int>{80, 100, 80}));
        QVERIFY(setFrameDuration(*doc, {0, 2}, 60));
        QCOMPARE(durations(), (QList<int>{60, 100, 60}));
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Duração do quadro"));
        QVERIFY(setFrameDuration(*doc, {1}, 70));
        QCOMPARE(steps(), 2);
        doc->undoStack().undo();
        doc->undoStack().undo();
        QCOMPARE(durations(), (QList<int>{100, 100, 100}));
    }

    void durationClampsAndRefuses()
    {
        QVERIFY(setFrameDuration(*doc, {0}, 0));
        QCOMPARE(s().frame(0).durationMs, kMinFrameMs);
        QVERIFY(setFrameDuration(*doc, {0}, 999999));
        QCOMPARE(s().frame(0).durationMs, kMaxFrameMs);
        QVERIFY(!setFrameDuration(*doc, {0}, kMaxFrameMs));
        QVERIFY(!setFrameDuration(*doc, {5}, 50));
        QVERIFY(!setFrameDuration(*doc, {}, 50));
    }

    void operationsEmitSignals()
    {
        QSignalSpy about(doc.get(), &Document::structureAboutToChange);
        QSignalSpy frames(doc.get(), &Document::framesChanged);
        addFrame(*doc, 0, false);
        QCOMPARE(about.count(), 1);
        QCOMPARE(frames.count(), 1);
        doc->undoStack().undo();
        QCOMPARE(frames.count(), 2);
    }

    void layerOpsAnnounceStructure()
    {
        QSignalSpy about(doc.get(), &Document::structureAboutToChange);
        addLayer(*doc, 0);
        QCOMPARE(about.count(), 1);
    }

    void onionSettingsClampAndNotify()
    {
        QSignalSpy spy(doc.get(), &Document::onionChanged);
        OnionSettings o;
        o.before = 20;
        o.after = -1;
        o.opacityPercent = 150;
        doc->setOnion(o);
        QCOMPARE(s().onion().before, 10);
        QCOMPARE(s().onion().after, 0);
        QCOMPARE(s().onion().opacityPercent, 100);
        QCOMPARE(spy.count(), 1);
        doc->setOnion(s().onion());
        QCOMPARE(spy.count(), 1);
        QCOMPARE(steps(), 0);
    }

    void addFrameStopsAtLimit()
    {
        while (doc->sprite().frameCount() < Sprite::kMaxFrames)
            doc->sprite().addFrame(100);
        QCOMPARE(addFrame(*doc, 0, false), -1);
        QCOMPARE(addFrame(*doc, 5, true), -1);
        QCOMPARE(doc->undoStack().count(), 0);
        QCOMPARE(doc->sprite().frameCount(), Sprite::kMaxFrames);
    }
};

QTEST_MAIN(TstFrameOps)
#include "tst_frameops.moc"
