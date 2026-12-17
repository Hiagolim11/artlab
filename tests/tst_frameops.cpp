#include <QtTest>

#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "Sprite.h"
#include "Tags.h"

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

    QList<QPair<int, int>> tagRanges()
    {
        QList<QPair<int, int>> out;
        for (const FrameTag& t : s().tags())
            out.append({t.from, t.to});
        return out;
    }
    static FrameTag tag(const QString& name, int from, int to)
    {
        FrameTag t;
        t.name = name;
        t.from = from;
        t.to = to;
        return t;
    }
    void frames(int n)
    {
        while (s().frameCount() < n)
            s().addFrame();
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
    void addTagSortsAndUndoes()
    {
        frames(6);
        QCOMPARE(addTag(*doc, tag("b", 3, 4)), 0);
        QCOMPARE(addTag(*doc, tag("a", 0, 1)), 0);
        QCOMPARE(s().tags().size(), size_t(2));
        QCOMPARE(s().tags()[1].name, QStringLiteral("b"));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Nova tag"));
        doc->undoStack().undo();
        QCOMPARE(s().tags().size(), size_t(1));
        QCOMPARE(s().tags()[0].name, QStringLiteral("b"));
    }

    void addTagRejectsBadRanges()
    {
        frames(6);
        QString error;
        QCOMPARE(addTag(*doc, tag("x", 3, 2), &error), -1);
        QVERIFY(!error.isEmpty());
        QCOMPARE(addTag(*doc, tag("x", 4, 6)), -1);
        QCOMPARE(addTag(*doc, tag("x", -1, 2)), -1);
        QCOMPARE(addTag(*doc, tag("b", 2, 3)), 0);
        error.clear();
        QCOMPARE(addTag(*doc, tag("c", 3, 5), &error), -1);
        QCOMPARE(error, QStringLiteral("Esses quadros já têm a tag \"b\"."));
        QCOMPARE(addTag(*doc, tag(QString(), 4, 5)), 1);
        QCOMPARE(s().tags()[1].name, QStringLiteral("Tag 2"));
        QCOMPARE(steps(), 2);
    }

    void setAndRemoveTag()
    {
        frames(6);
        addTag(*doc, tag("a", 0, 1));
        addTag(*doc, tag("b", 3, 4));
        FrameTag edited = s().tags()[0];
        edited.name = QStringLiteral("idle");
        edited.color = qRgb(1, 2, 3);
        edited.direction = TagDirection::PingPong;
        QVERIFY(setTag(*doc, 0, edited));
        QCOMPARE(s().tags()[0], edited);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Editar tag"));
        const int before = steps();
        QVERIFY(!setTag(*doc, 0, edited));
        QCOMPARE(steps(), before);
        FrameTag clash = edited;
        clash.to = 3;
        QString error;
        QVERIFY(!setTag(*doc, 0, clash, &error));
        QVERIFY(error.contains(QStringLiteral("\"b\"")));
        QVERIFY(!setTag(*doc, 5, edited));
        QVERIFY(removeTag(*doc, 0));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Apagar tag"));
        QCOMPARE(s().tags()[0].name, QStringLiteral("b"));
        QVERIFY(!removeTag(*doc, 3));
    }

    void frameOpsAdjustTags()
    {
        frames(6);
        addTag(*doc, tag("a", 1, 2));
        addTag(*doc, tag("z", 5, 5));
        QCOMPARE(addFrame(*doc, 2, false), 3);
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{1, 3}, {6, 6}}));
        QVERIFY(deleteFrame(*doc, 0));
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{0, 2}, {5, 5}}));
        doc->undoStack().undo();
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{1, 3}, {6, 6}}));
        QVERIFY(deleteFrame(*doc, 6));
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{1, 3}}));
        doc->undoStack().undo();
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{1, 3}, {6, 6}}));
    }

    void moveFrameKeepsTags()
    {
        frames(6);
        addTag(*doc, tag("a", 1, 2));
        QVERIFY(moveFrame(*doc, 0, 3));
        QCOMPARE(tagRanges(), (QList<QPair<int, int>>{{1, 2}}));
    }
};

QTEST_MAIN(TstFrameOps)
#include "tst_frameops.moc"
