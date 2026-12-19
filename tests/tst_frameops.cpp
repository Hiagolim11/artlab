#include <QtTest>

#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "PaintCommand.h"
#include "Sprite.h"
#include "PaletteVariants.h"
#include "SpriteSlices.h"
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
    void setPaletteVariantsIsUndoable()
    {
        const PaletteVariant a{QStringLiteral("azul"), {ColorSwap{R, B}}};
        const PaletteVariant unnamed{QString(), {ColorSwap{R, G}, ColorSwap{G, G}}};
        QVERIFY(setPaletteVariants(*doc, {a, unnamed}, QStringLiteral("Variações de paleta")));
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Variações de paleta"));
        QCOMPARE(s().paletteVariants().size(), size_t(2));
        QCOMPARE(s().paletteVariants()[1].name, QStringLiteral("Variação 2"));
        QCOMPARE(s().paletteVariants()[1].swaps.size(), size_t(1)); // G→G saiu
        QVERIFY(!setPaletteVariants(*doc, s().paletteVariants(), QStringLiteral("Variações de paleta")));
        QVERIFY(setPaletteVariants(*doc, std::vector<PaletteVariant>(70, a), QStringLiteral("Variações de paleta")));
        QCOMPARE(int(s().paletteVariants().size()), kMaxPaletteVariants);
        doc->undoStack().undo();
        doc->undoStack().undo();
        QVERIFY(s().paletteVariants().empty());
    }

    void setPaletteLinkedIsUndoable()
    {
        QVERIFY(!s().paletteLinked());
        QVERIFY(!setPaletteLinked(*doc, false));
        QVERIFY(setPaletteLinked(*doc, true));
        QVERIFY(s().paletteLinked());
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Paleta ligada ao desenho"));
        doc->undoStack().undo();
        QVERIFY(!s().paletteLinked());
    }

    void setSlicesIsUndoable()
    {
        SpriteSlice a;
        a.name = QStringLiteral("pe");
        a.bounds = QRect(0, 0, 4, 8);
        a.pivot = QPoint(2, 8);
        QVERIFY(setSlices(*doc, {a}, QStringLiteral("Nova slice")));
        QCOMPARE(steps(), 1);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Nova slice"));
        QCOMPARE(s().slices().size(), size_t(1));
        QCOMPARE(s().slices().front(), a);
        SpriteSlice b = a;
        b.bounds = QRect(1, 1, 2, 2);
        b.pivot.reset();
        QVERIFY(setSlices(*doc, {b}, QStringLiteral("Editar slices")));
        QCOMPARE(s().slices().front(), b);
        doc->undoStack().undo();
        QCOMPARE(s().slices().front(), a);
        doc->undoStack().undo();
        QVERIFY(s().slices().empty());
    }

    void setSlicesClampsAndNames()
    {
        SpriteSlice a;
        a.name = QStringLiteral("um");
        a.bounds = QRect(0, 0, 2, 2);
        SpriteSlice b;
        b.bounds = QRect(6, 6, 5, 5); // 8×8: corta para 2×2
        SpriteSlice gone;
        gone.name = QStringLiteral("fora");
        gone.bounds = QRect(20, 20, 2, 2);
        QVERIFY(setSlices(*doc, {a, gone, b}, QStringLiteral("Editar slices")));
        QCOMPARE(s().slices().size(), size_t(2));
        QCOMPARE(s().slices()[1].name, QStringLiteral("Slice 2"));
        QCOMPARE(s().slices()[1].bounds, QRect(6, 6, 2, 2));
        std::vector<SpriteSlice> many(300, a);
        QVERIFY(setSlices(*doc, many, QStringLiteral("Editar slices")));
        QCOMPARE(int(s().slices().size()), kMaxSlices);
    }

    void setSlicesNoChangeIsFalse()
    {
        QVERIFY(!setSlices(*doc, {}, QStringLiteral("Editar slices")));
        SpriteSlice a;
        a.name = QStringLiteral("um");
        a.bounds = QRect(0, 0, 2, 2);
        QVERIFY(setSlices(*doc, {a}, QStringLiteral("Editar slices")));
        QVERIFY(!setSlices(*doc, {a}, QStringLiteral("Editar slices")));
        QCOMPARE(steps(), 1);
    }

    void init() { doc = std::make_unique<Document>(Sprite::create(8, 8)); }

    void linkCelsUsesFirstImage()
    {
        frames(3);
        s().ensureCel(0, 0).setPixel(0, 0, R);
        s().ensureCel(0, 2).setPixel(0, 0, B);
        QVERIFY(!linkCels(*doc, 0, {1}));      // um quadro só
        QVERIFY(!linkCels(*doc, 0, {0, 9}));   // quadro inválido
        QVERIFY(!linkCels(*doc, 3, {0, 1}));   // camada inválida
        QCOMPARE(steps(), 0);
        QVERIFY(linkCels(*doc, 0, {2, 0}));
        QCOMPARE(px(2), R);
        QVERIFY(s().sameCel(0, 0, 2));
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Ligar cels"));
        QVERIFY(!linkCels(*doc, 0, {0, 2})); // já ligadas
        s().ensureCel(0, 2).setPixel(1, 1, G);
        QCOMPARE(s().cel(0, 0).pixel(1, 1), G);
        doc->undoStack().undo();
        QVERIFY(!s().sameCel(0, 0, 2));
        QCOMPARE(px(2), B);
    }

    void unlinkCelsCopies()
    {
        frames(2);
        s().ensureCel(0, 0).setPixel(0, 0, R);
        QVERIFY(linkCels(*doc, 0, {0, 1}));
        QVERIFY(unlinkCels(*doc, 0, {1}));
        QCOMPARE(doc->undoStack().text(1), QStringLiteral("Desligar cels"));
        QVERIFY(!s().sameCel(0, 0, 1));
        QCOMPARE(px(1), R);
        s().ensureCel(0, 1).setPixel(0, 0, G);
        QCOMPARE(px(0), R);
        QVERIFY(!unlinkCels(*doc, 0, {0, 1})); // nada ligado
    }

    void linkOnLockedLayerRefused()
    {
        frames(2);
        s().layer(0).locked = true;
        QVERIFY(!linkCels(*doc, 0, {0, 1}));
        s().layer(0).locked = false;
        QVERIFY(linkCels(*doc, 0, {0, 1}));
        s().layer(0).visible = false;
        QVERIFY(!unlinkCels(*doc, 0, {0, 1}));
        QCOMPARE(steps(), 1);
    }

    void addLinkedFrameLinksEveryLayer()
    {
        s().addLayer(QStringLiteral("B"));
        s().ensureCel(0, 0).setPixel(0, 0, R);
        s().ensureCel(1, 0).setPixel(0, 0, B);
        s().frame(0).durationMs = 250;
        QCOMPARE(addLinkedFrame(*doc, 0), 1);
        QCOMPARE(s().frameCount(), 2);
        QVERIFY(s().sameCel(0, 0, 1));
        QVERIFY(s().sameCel(1, 0, 1));
        QCOMPARE(s().frame(1).durationMs, 250);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Duplicar quadro ligado"));
        QCOMPARE(addLinkedFrame(*doc, 1), 2); // entra no mesmo grupo
        QCOMPARE(s().linkedFrames(0, 0), (QList<int>{0, 1, 2}));
        QCOMPARE(addLinkedFrame(*doc, 7), -1);
        doc->undoStack().undo();
        doc->undoStack().undo();
        QCOMPARE(s().frameCount(), 1);
    }

    void deleteAndMoveKeepLinks()
    {
        frames(3);
        s().ensureCel(0, 0).setPixel(0, 0, R);
        s().ensureCel(0, 1).setPixel(0, 0, G);
        QVERIFY(linkCels(*doc, 0, {0, 1}));
        QCOMPARE(addFrame(*doc, 0, false), 1); // quadro vazio entre os ligados
        QVERIFY(s().sameCel(0, 0, 2));
        QVERIFY(s().cel(0, 1).isNull());
        QVERIFY(moveFrame(*doc, 2, 3));        // [0, vazio, 2, ligado]
        QVERIFY(s().sameCel(0, 0, 3));
        QVERIFY(deleteFrame(*doc, 0));
        QCOMPARE(s().linkedFrames(0, 2), (QList<int>{2}));
        QCOMPARE(px(2), R);
        QVERIFY(addFrame(*doc, 2, true) == 3); // duplicar não liga
        QVERIFY(!s().sameCel(0, 2, 3));
    }

    void paintUndoOnLinkedCel()
    {
        frames(2);
        s().ensureCel(0, 0).setPixel(0, 0, R);
        QVERIFY(linkCels(*doc, 0, {0, 1}));
        QImage before(1, 1, QImage::Format_ARGB32);
        before.fill(R);
        QImage after(1, 1, QImage::Format_ARGB32);
        after.fill(G);
        doc->undoStack().push(new PaintCommand(doc.get(), 0, 1, QRect(0, 0, 1, 1), before, after, QStringLiteral("x")));
        QCOMPARE(px(0), G);
        doc->undoStack().undo();
        QCOMPARE(px(0), R);
        QCOMPARE(px(1), R);
    }

    void notifyReachesLinkedFrames()
    {
        frames(3);
        QVERIFY(linkCels(*doc, 0, {0, 2}));
        QSignalSpy spy(doc.get(), &Document::pixelsChanged);
        doc->notifyPixelsChanged(0, 0, QRect(0, 0, 1, 1));
        QList<int> reported;
        for (const QList<QVariant>& args : spy)
            reported << args.at(1).toInt();
        std::sort(reported.begin(), reported.end());
        QCOMPARE(reported, (QList<int>{0, 2}));
    }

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
