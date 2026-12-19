#include <QtTest>

#include "NewSprite.h"
#include "Sprite.h"
#include "PaletteVariants.h"
#include "SpriteSlices.h"

class TstSprite : public QObject
{
    Q_OBJECT
    // Sprite 4×4 com três quadros e os quadros 1 e 2 ligados.
    static std::unique_ptr<Sprite> linked()
    {
        auto s = Sprite::create(4, 4);
        s->addFrame();
        s->addFrame();
        auto layers = s->layersSnapshot();
        layers[0].links = {0, 1, 1};
        s->restoreLayers(layers);
        return s;
    }

    // Camadas de baixo para cima; cada par = (é grupo, groupId).
    static std::unique_ptr<Sprite> withGroups(const std::vector<std::pair<bool, int>>& layers)
    {
        auto s = Sprite::create(2, 2);
        while (s->layerCount() < int(layers.size()))
            s->addLayer(QStringLiteral("L%1").arg(s->layerCount()));
        auto snap = s->layersSnapshot();
        for (size_t i = 0; i < layers.size(); ++i) {
            snap[i].info.group = layers[i].first;
            snap[i].info.groupId = layers[i].second;
        }
        s->restoreLayers(snap);
        return s;
    }

private slots:
    void variantsTravelWithStructure()
    {
        auto s = Sprite::create(4, 4);
        const PaletteVariant v{QStringLiteral("azul"), {ColorSwap{qRgb(255, 0, 0), qRgb(0, 0, 255)}}};
        s->paletteVariants().push_back(v);
        s->setPaletteLinked(true);
        SpriteStructure snap = s->structureSnapshot();
        QCOMPARE(snap.paletteVariants.size(), size_t(1));
        QVERIFY(snap.paletteLinked);
        s->paletteVariants().clear();
        s->setPaletteLinked(false);
        s->restoreStructure(snap);
        QCOMPARE(s->paletteVariants().front(), v);
        QVERIFY(s->paletteLinked());
        const Sprite copy(*s);
        QCOMPARE(copy.paletteVariants().front(), v);
        QVERIFY(copy.paletteLinked());
    }

    void slicesTravelWithStructure()
    {
        auto s = Sprite::create(8, 8);
        SpriteSlice a;
        a.name = QStringLiteral("botao");
        a.bounds = QRect(1, 1, 4, 4);
        a.center = QRect(1, 1, 2, 2);
        a.pivot = QPoint(2, 4);
        s->slices().push_back(a);
        SpriteStructure snap = s->structureSnapshot();
        QCOMPARE(snap.slices.size(), size_t(1));
        QCOMPARE(snap.slices.front(), a);
        s->slices().clear();
        s->restoreStructure(snap);
        QCOMPARE(s->slices().size(), size_t(1));
        QCOMPARE(s->slices().front(), a);
        const Sprite copy(*s);
        QCOMPARE(copy.slices().size(), size_t(1));
        QCOMPARE(copy.slices().front(), a);
    }

    void groupHelpers()
    {
        auto s = withGroups({{false, 7}, {false, 7}, {true, 7}, {false, 0}});
        QVERIFY(s->isGroup(2));
        QVERIFY(!s->isGroup(1));
        QVERIFY(!s->isGroup(9));
        QCOMPARE(s->groupOf(0), 2);
        QCOMPARE(s->groupOf(1), 2);
        QCOMPARE(s->groupOf(2), -1);
        QCOMPARE(s->groupOf(3), -1);
        QCOMPARE(s->groupBottom(2), 0);
        QVERIFY(s->layerShown(0));
        s->layer(2).visible = false;
        QVERIFY(!s->layerShown(0));
        QVERIFY(!s->layerShown(2));
        QVERIFY(s->layerShown(3));
        auto empty = withGroups({{false, 0}, {true, 3}});
        QCOMPARE(empty->groupBottom(1), 1);
    }

    void orphanGroupMembersBecomeLoose()
    {
        // 0: id 5 separado por 1 (solta); 2: membro de 5; 3: grupo 5; 4: id 9 sem grupo; 5: grupo 5 repetido.
        auto s = withGroups({{false, 5}, {false, 0}, {false, 5}, {true, 5}, {false, 9}, {true, 5}});
        QCOMPARE(s->layer(0).groupId, 0);
        QCOMPARE(s->layer(2).groupId, s->layer(3).groupId);
        QCOMPARE(s->groupOf(2), 3);
        QCOMPARE(s->layer(4).groupId, 0);
        QVERIFY(s->isGroup(5));
        QCOMPARE(s->layer(5).groupId, 5); // o de cima fica com o 5; o de baixo ganha outro e leva a camada 2
        QVERIFY(s->layer(3).groupId != 5);
        auto bad = withGroups({{false, 0}, {true, 0}, {true, -4}});
        QVERIFY(bad->layer(1).groupId > 0);
        QVERIFY(bad->layer(2).groupId > 0);
        QVERIFY(bad->layer(1).groupId != bad->layer(2).groupId);
    }

    void groupMakesMembersUneditable()
    {
        auto s = withGroups({{false, 0}, {false, 4}, {true, 4}});
        QVERIFY(s->isEditable(0, 0));
        QVERIFY(s->isEditable(1, 0));
        QVERIFY(!s->isEditable(2, 0)); // a linha do grupo não tem pixels
        s->layer(2).locked = true;
        QVERIFY(!s->isEditable(1, 0));
        QVERIFY(s->isEditable(0, 0));
        s->layer(2).locked = false;
        s->layer(2).visible = false;
        QVERIFY(!s->isEditable(1, 0));
    }

    void linkedCelsShareImage()
    {
        const QRgb red = qRgba(255, 0, 0, 255);
        auto s = linked();
        s->ensureCel(0, 1).setPixel(0, 0, red);
        QCOMPARE(s->cel(0, 2).pixel(0, 0), red);
        QVERIFY(s->cel(0, 0).isNull());
        QCOMPARE(s->linkedFrames(0, 1), (QList<int>{1, 2}));
        QCOMPARE(s->linkedFrames(0, 0), (QList<int>{0}));
        QVERIFY(s->sameCel(0, 1, 2));
        QVERIFY(!s->sameCel(0, 0, 1));
        const auto snap = s->layersSnapshot();
        QCOMPARE(snap[0].links.size(), size_t(3));
        QCOMPARE(snap[0].links[0], 0);
        QVERIFY(snap[0].links[1] > 0);
        QCOMPARE(snap[0].links[1], snap[0].links[2]);
        QVERIFY(s->setCel(0, 2, QImage())); // vale para as duas
        QVERIFY(s->cel(0, 1).isNull());
        // Sem ligação o retrato não precisa de números.
        auto plain = Sprite::create(2, 2);
        plain->addFrame();
        const auto p = plain->layersSnapshot();
        QVERIFY(p[0].links.empty() || p[0].links == std::vector<int>({0, 0}));
    }

    void copyIsDeep()
    {
        const QRgb blue = qRgba(0, 0, 255, 255);
        auto s = linked();
        Sprite copy(*s);
        copy.ensureCel(0, 1).setPixel(1, 1, blue);
        QVERIFY(s->cel(0, 1).isNull());
        QCOMPARE(copy.cel(0, 2).pixel(1, 1), blue);
        QVERIFY(copy.sameCel(0, 1, 2));
        auto other = Sprite::create(2, 2);
        *other = *s;
        other->ensureCel(0, 2).setPixel(0, 0, blue);
        QVERIFY(s->cel(0, 2).isNull());
        QCOMPARE(other->cel(0, 1).pixel(0, 0), blue);
    }

    void invalidLinksAreIgnored()
    {
        auto s = Sprite::create(4, 4);
        s->addFrame();
        s->addFrame();
        auto layers = s->layersSnapshot();
        layers[0].links = {1, 1}; // tamanho errado
        s->restoreLayers(layers);
        QVERIFY(!s->sameCel(0, 0, 1));
        layers[0].links = {-1, -1, 0};
        s->restoreLayers(layers);
        QVERIFY(!s->sameCel(0, 0, 1));
    }

    void createRejectsInvalidSizes()
    {
        QVERIFY(!Sprite::create(0, 10));
        QVERIFY(!Sprite::create(10, -1));
        QVERIFY(!Sprite::create(2049, 10));
        QVERIFY(!Sprite::create(10, 2049));
        QVERIFY(Sprite::create(2048, 1));
        QVERIFY(Sprite::create(1, 2048));
    }

    void newSpriteHasOneLayerOneFrame()
    {
        auto s = Sprite::create(16, 8);
        QVERIFY(s);
        QCOMPARE(s->size(), QSize(16, 8));
        QCOMPARE(s->width(), 16);
        QCOMPARE(s->height(), 8);
        QCOMPARE(s->layerCount(), 1);
        QCOMPARE(s->frameCount(), 1);
        QCOMPARE(s->layer(0).name, QStringLiteral("Camada 1"));
        QVERIFY(s->layer(0).visible);
        QVERIFY(!s->layer(0).locked);
        QCOMPARE(s->layer(0).opacityPercent, 100);
        QCOMPARE(s->frame(0).durationMs, 100);
        QVERIFY(s->cel(0, 0).isNull());
        QCOMPARE(s->palette().colors().size(), 32);
        QCOMPARE(s->palette().colors().at(0), qRgba(0, 0, 0, 255));
        QCOMPARE(s->palette().colors().at(13), qRgba(0xf2, 0xa4, 0x3c, 255));
        QCOMPARE(s->palette().colors().at(31), qRgba(0x8f, 0x7a, 0xa8, 255));
        QCOMPARE(s->onion().before, 1);
        QCOMPARE(s->onion().after, 1);
        QCOMPARE(s->onion().opacityPercent, 30);
        QVERIFY(s->onion().enabled);
    }

    void ensureCelCreatesTransparentArgb32()
    {
        auto s = Sprite::create(4, 4);
        QImage& c = s->ensureCel(0, 0);
        QCOMPARE(c.format(), QImage::Format_ARGB32);
        QCOMPARE(c.size(), QSize(4, 4));
        QCOMPARE(c.pixel(3, 3), 0u);
        c.setPixel(1, 1, qRgba(9, 8, 7, 255));
        QCOMPARE(s->cel(0, 0).pixel(1, 1), qRgba(9, 8, 7, 255));
    }

    void addLayerAndFrameGrowCelGrid()
    {
        auto s = Sprite::create(4, 4);
        QCOMPARE(s->addLayer(QStringLiteral("Topo")), 1);
        QCOMPARE(s->addFrame(250), 1);
        QCOMPARE(s->layerCount(), 2);
        QCOMPARE(s->frameCount(), 2);
        QCOMPARE(s->layer(1).name, QStringLiteral("Topo"));
        QVERIFY(s->cel(1, 1).isNull());
        QVERIFY(s->cel(0, 1).isNull());
        QCOMPARE(s->frame(1).durationMs, 250);
        s->ensureCel(1, 1);
        QVERIFY(!s->cel(1, 1).isNull());
    }

    void setCelRejectsWrongSize()
    {
        auto s = Sprite::create(4, 4);
        QVERIFY(!s->setCel(0, 0, QImage(5, 4, QImage::Format_ARGB32)));
        QVERIFY(s->cel(0, 0).isNull());
    }

    void setCelConvertsToArgb32AndAcceptsNull()
    {
        auto s = Sprite::create(2, 2);
        QImage rgb(2, 2, QImage::Format_RGB32);
        rgb.fill(qRgb(1, 2, 3));
        QVERIFY(s->setCel(0, 0, rgb));
        QCOMPARE(s->cel(0, 0).format(), QImage::Format_ARGB32);
        QCOMPARE(s->cel(0, 0).pixel(1, 1), qRgba(1, 2, 3, 255));
        QVERIFY(s->setCel(0, 0, QImage()));
        QVERIFY(s->cel(0, 0).isNull());
    }

    void createSpriteFillsBackground()
    {
        auto s = createSprite({8, 8, qRgba(10, 20, 30, 255)});
        QVERIFY(s);
        QCOMPARE(s->cel(0, 0).pixel(7, 7), qRgba(10, 20, 30, 255));
        auto t = createSprite({8, 8, std::nullopt});
        QVERIFY(t);
        QVERIFY(t->cel(0, 0).isNull());
        QVERIFY(!createSprite({0, 8, std::nullopt}));
    }
};

QTEST_GUILESS_MAIN(TstSprite)
#include "tst_sprite.moc"
