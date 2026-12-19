#include <QtTest>

#include <QSignalSpy>

#include "CanvasOps.h"
#include "Document.h"
#include "FrameOps.h"
#include "LayerOps.h"
#include "PaletteOps.h"
#include "Sprite.h"
#include "StrokeSession.h"
#include "TilemapOps.h"

namespace {

const QRgb kRed = qRgb(255, 0, 0);
const QRgb kBlue = qRgb(0, 0, 255);
const QRgb kGreen = qRgb(0, 200, 0);
const QRgb kYellow = qRgb(255, 255, 0);
const QRgb kWhite = qRgb(255, 255, 255);

QImage solid(QSize size, QRgb color)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(color);
    return img;
}

// Sprite com a camada 0 de tilemap (peça 16×16), peças vermelha (0) e azul (1), e a grade dada.
std::unique_ptr<Document> mapDoc(QSize size, std::vector<int> cells)
{
    auto sprite = Sprite::create(size.width(), size.height());
    sprite->tileset().tileSize = QSize(16, 16);
    sprite->tileset().tiles = {solid(QSize(16, 16), kRed), solid(QSize(16, 16), kBlue)};
    std::vector<LayerData> layers = sprite->layersSnapshot();
    TilemapGrid g;
    g.columns = (size.width() + 15) / 16;
    g.rows = (size.height() + 15) / 16;
    g.cells = std::move(cells);
    layers[0].info.tilemap = g;
    sprite->restoreLayers(layers);
    return std::make_unique<Document>(std::move(sprite));
}

// Como mapDoc, com `frames` quadros e a peça 0 animada em 2 quadros: vermelho e amarelo.
std::unique_ptr<Document> animDoc(QSize size, std::vector<int> cells, int frames)
{
    auto doc = mapDoc(size, std::move(cells));
    Sprite& s = doc->sprite();
    for (int f = 1; f < frames; ++f)
        s.addFrame();
    s.tileset().extraFrames = {{solid(QSize(16, 16), kYellow)}, {}};
    s.restoreStructure(s.structureSnapshot());
    return doc;
}

void paintAt(Document& doc, int frame, QPoint p, QRgb color)
{
    StrokeSession stroke(doc, 0, frame, color, StrokeSession::Mode::Paint);
    QVERIFY(stroke.isActive());
    stroke.addPoint(p);
    stroke.finish();
}

void paintLine(Document& doc, QPoint a, QPoint b, QRgb color)
{
    StrokeSession stroke(doc, 0, 0, color, StrokeSession::Mode::Paint);
    QVERIFY(stroke.isActive());
    stroke.addPoint(a);
    stroke.addPoint(b);
    stroke.finish();
}

bool allPixels(const QImage& img, const QRect& r, QRgb color)
{
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
            if (img.pixel(x, y) != color)
                return false;
    return true;
}

} // namespace

class TstTilemapOps : public QObject
{
    Q_OBJECT
private slots:
    void paintingCopiesUpdatesAllCells()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 0});
        paintLine(*doc, QPoint(2, 2), QPoint(2, 2), kGreen);
        const Sprite& s = doc->sprite();
        QCOMPARE(s.cel(0, 0).pixel(2, 2), kGreen);
        QCOMPARE(s.cel(0, 0).pixel(18, 2), kGreen); // a outra cópia mudou junto
        QCOMPARE(s.tileset().tiles[0].pixel(2, 2), kGreen);
        QCOMPARE(s.tileset().tiles[0].pixel(3, 2), kRed);
    }

    void copiesEmitPixelsChanged()
    {
        auto doc = mapDoc(QSize(64, 16), {0, -1, -1, 0});
        QSignalSpy spy(doc.get(), &Document::pixelsChanged);
        paintLine(*doc, QPoint(2, 2), QPoint(2, 2), kGreen);
        bool farCopy = false;
        for (const QList<QVariant>& args : spy)
            farCopy = farCopy || args.at(2).toRect().contains(QPoint(50, 2));
        QVERIFY(farCopy);
    }

    void undoRestoresTileAndCopies()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 0});
        paintLine(*doc, QPoint(2, 2), QPoint(2, 2), kGreen);
        doc->undoStack().undo();
        const Sprite& s = doc->sprite();
        QCOMPARE(s.tileset().tiles[0].pixel(2, 2), kRed);
        QVERIFY(allPixels(s.cel(0, 0), QRect(0, 0, 32, 16), kRed));
        doc->undoStack().redo();
        QCOMPARE(s.tileset().tiles[0].pixel(2, 2), kGreen);
        QCOMPARE(s.cel(0, 0).pixel(18, 2), kGreen);
    }

    void strokeAcrossFarCopiesUndoes()
    {
        // Duas cópias distantes com células vazias no meio; o traço passa pelas duas.
        auto doc = mapDoc(QSize(64, 16), {0, -1, -1, 0});
        paintLine(*doc, QPoint(14, 14), QPoint(49, 1), kGreen);
        const Sprite& s = doc->sprite();
        QCOMPARE(s.tileset().tiles[0].pixel(14, 14), kGreen); // da primeira cópia
        QCOMPARE(s.tileset().tiles[0].pixel(1, 1), kGreen);   // da segunda
        QCOMPARE(s.cel(0, 0).pixel(1, 1), kGreen);
        QCOMPARE(s.cel(0, 0).pixel(48 + 14, 14), kGreen);
        QCOMPARE(qAlpha(s.cel(0, 0).pixel(32, 8)), 0); // célula vazia continua vazia
        doc->undoStack().undo();
        QVERIFY(allPixels(s.tileset().tiles[0], QRect(0, 0, 16, 16), kRed));
        QVERIFY(allPixels(s.cel(0, 0), QRect(0, 0, 16, 16), kRed));
        QVERIFY(allPixels(s.cel(0, 0), QRect(48, 0, 16, 16), kRed));
    }

    void paintingEmptyCellDiscards()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        QSignalSpy spy(doc.get(), &Document::tilePixelsDiscarded);
        paintLine(*doc, QPoint(20, 3), QPoint(20, 3), kGreen);
        QCOMPARE(qAlpha(doc->sprite().cel(0, 0).pixel(20, 3)), 0);
        QVERIFY(spy.count() >= 1);
        QCOMPARE(doc->sprite().tileset().tiles[0].pixel(4, 3), kRed);
    }

    void otherTilemapLayersFollow()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        const int second = addTilemapLayer(*doc, 0, QSize(16, 16));
        QCOMPARE(second, 1);
        TilemapStroke stamp(*doc, second);
        stamp.stampTile(QPoint(1, 0), 0);
        QVERIFY(stamp.finish(QStringLiteral("Carimbar peça")));
        paintLine(*doc, QPoint(2, 2), QPoint(2, 2), kGreen);
        QCOMPARE(doc->sprite().cel(second, 0).pixel(18, 2), kGreen);
    }

    void addTilemapLayerSizes()
    {
        auto doc = std::make_unique<Document>(Sprite::create(40, 24));
        const int layer = addTilemapLayer(*doc, 0, QSize(16, 16));
        QCOMPARE(layer, 1);
        const Sprite& s = doc->sprite();
        QVERIFY(s.layer(layer).isTilemap());
        QCOMPARE(s.layer(layer).tilemap->columns, 3);
        QCOMPARE(s.layer(layer).tilemap->rows, 2);
        QCOMPARE(s.layer(layer).name, QStringLiteral("Tilemap 1"));
        QCOMPARE(s.tileset().tileSize, QSize(16, 16));
        // Sem peças ainda, o tamanho pode mudar; com peças, não.
        QCOMPARE(addTilemapLayer(*doc, 1, QSize(8, 8)), 2);
        QCOMPARE(s.tileset().tileSize, QSize(8, 8));
        QCOMPARE(s.layer(1).tilemap->columns, 5);
        QVERIFY(addTile(*doc) >= 0);
        QCOMPARE(addTilemapLayer(*doc, 2, QSize(16, 16)), -1);
        QCOMPARE(addTilemapLayer(*doc, 2, QSize(0, 0)), -1);
        QCOMPARE(addTilemapLayer(*doc, 2, QSize(8, 8)), 3);
        QCOMPARE(s.layer(3).name, QStringLiteral("Tilemap 3"));
        doc->undoStack().undo();
        doc->undoStack().undo();
        QVERIFY(s.tileset().tiles.empty());
    }

    void addTileFitsImage()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        const int t = addTile(*doc, solid(QSize(4, 20), kGreen));
        QCOMPARE(t, 2);
        const QImage& tile = doc->sprite().tileset().tiles[2];
        QCOMPARE(tile.size(), QSize(16, 16));
        QCOMPARE(tile.pixel(3, 15), kGreen);
        QCOMPARE(qAlpha(tile.pixel(4, 0)), 0);
        QCOMPARE(addTile(*doc), 3);
        QCOMPARE(qAlpha(doc->sprite().tileset().tiles[3].pixel(0, 0)), 0);
        auto empty = std::make_unique<Document>(Sprite::create(16, 16));
        QCOMPARE(addTile(*empty), -1); // sem tileset
    }

    void deleteTileRemaps()
    {
        auto doc = mapDoc(QSize(48, 16), {0, 1, 2});
        QCOMPARE(addTile(*doc, solid(QSize(16, 16), kGreen)), 2);
        doc->sprite().tileset().terrains.push_back(TerrainInfo{});
        doc->sprite().tileset().terrains[0].tiles[3] = 1;
        doc->sprite().tileset().terrains[0].tiles[4] = 2;
        std::vector<LayerData> layers = doc->sprite().layersSnapshot();
        layers[0].info.tilemap->cells = {0, 1, 2};
        doc->sprite().restoreLayers(layers);
        QVERIFY(deleteTile(*doc, 1));
        const Sprite& s = doc->sprite();
        QCOMPARE(s.layer(0).tilemap->cells, (std::vector<int>{0, -1, 1}));
        QCOMPARE(s.tileset().terrains[0].tiles[3], -1);
        QCOMPARE(s.tileset().terrains[0].tiles[4], 1);
        QCOMPARE(s.cel(0, 0).pixel(40, 4), kGreen);
        QCOMPARE(qAlpha(s.cel(0, 0).pixel(20, 4)), 0);
        QVERIFY(!deleteTile(*doc, 9));
        doc->undoStack().undo();
        QCOMPARE(s.layer(0).tilemap->cells, (std::vector<int>{0, 1, 2}));
    }

    void importTilesSkipsEmpty()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        QImage sheet(48, 20, QImage::Format_ARGB32); // a sobra de baixo é ignorada
        sheet.fill(Qt::transparent);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                sheet.setPixel(x, y, kGreen);
                sheet.setPixel(32 + x, y, kBlue);
            }
        QCOMPARE(importTiles(*doc, sheet), 2);
        QCOMPARE(int(doc->sprite().tileset().tiles.size()), 4);
        QCOMPARE(doc->sprite().tileset().tiles[2].pixel(0, 0), kGreen);
        QCOMPARE(doc->sprite().tileset().tiles[3].pixel(0, 0), kBlue);
        auto fresh = std::make_unique<Document>(Sprite::create(16, 16));
        QCOMPARE(importTiles(*fresh, sheet), 0); // sem tamanho de peça
        QCOMPARE(importTiles(*fresh, sheet, QSize(8, 8)), 8);
        QCOMPARE(fresh->sprite().tileset().tileSize, QSize(8, 8));
    }

    void addTerrainStampsTemplate()
    {
        auto doc = std::make_unique<Document>(Sprite::create(80, 64));
        const int layer = addTilemapLayer(*doc, 0, QSize(16, 16));
        QVERIFY(addTile(*doc, solid(QSize(16, 16), kRed)) == 0);
        TilemapStroke stamp(*doc, layer);
        stamp.stampTile(QPoint(0, 0), 0);
        stamp.finish(QStringLiteral("Carimbar peça"));
        bool stamped = false;
        const int terrain = addTerrain(*doc, layer, QStringLiteral("Grama"), kGreen, &stamped);
        QCOMPARE(terrain, 0);
        QVERIFY(stamped);
        const Sprite& s = doc->sprite();
        QCOMPARE(int(s.tileset().tiles.size()), 16);
        const TerrainInfo& info = s.tileset().terrains[0];
        QCOMPARE(info.name, QStringLiteral("Grama"));
        QCOMPARE(info.tiles[0], -1);
        const TilemapGrid& g = *s.layer(layer).tilemap;
        // (0,0) está ocupada: o molde vai para a coluna 1.
        for (int i = 0; i < 16; ++i) {
            const int mask = kTerrainLayout[size_t(i)];
            QCOMPARE(g.at(1 + i % 4, i / 4), mask == 0 ? -1 : info.tiles[size_t(mask)]);
        }
        QCOMPARE(s.tileset().tiles[size_t(info.tiles[9])].pixel(0, 0), kGreen); // guia: canto TL
        QCOMPARE(qAlpha(s.tileset().tiles[size_t(info.tiles[9])].pixel(15, 0)), 0);
        doc->undoStack().undo();
        QCOMPARE(int(s.tileset().tiles.size()), 1);
        QVERIFY(s.tileset().terrains.empty());
    }

    void addTerrainWithoutRoom()
    {
        auto doc = std::make_unique<Document>(Sprite::create(32, 32));
        const int layer = addTilemapLayer(*doc, 0, QSize(16, 16));
        bool stamped = true;
        QCOMPARE(addTerrain(*doc, layer, QStringLiteral("Água"), kBlue, &stamped), 0);
        QVERIFY(!stamped);
        QCOMPARE(int(doc->sprite().tileset().tiles.size()), 15);
        auto none = std::make_unique<Document>(Sprite::create(32, 32));
        QCOMPARE(addTerrain(*none, 0, QStringLiteral("Água"), kBlue), -1); // sem tileset
    }

    void tileStrokeIsOneUndo()
    {
        auto doc = mapDoc(QSize(48, 16), {-1, -1, -1});
        const int before = doc->undoStack().count();
        TilemapStroke stroke(*doc, 0);
        QVERIFY(stroke.isActive());
        stroke.stampTile(QPoint(0, 0), 1);
        stroke.stampTile(QPoint(1, 0), 1);
        stroke.stampTile(QPoint(2, 0), 0);
        stroke.stampTile(QPoint(7, 0), 0); // fora
        QCOMPARE(doc->sprite().cel(0, 0).pixel(20, 3), kBlue); // aparece durante o traço
        QVERIFY(stroke.finish(QStringLiteral("Carimbar peça")));
        QCOMPARE(doc->undoStack().count(), before + 1);
        QCOMPARE(doc->sprite().layer(0).tilemap->cells, (std::vector<int>{1, 1, 0}));
        doc->undoStack().undo();
        QCOMPARE(doc->sprite().layer(0).tilemap->cells, (std::vector<int>{-1, -1, -1}));
        QCOMPARE(qAlpha(doc->sprite().cel(0, 0).pixel(20, 3)), 0);
    }

    void emptyStrokePushesNothing()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        TilemapStroke stroke(*doc, 0);
        stroke.stampTile(QPoint(0, 0), 0); // igual
        QVERIFY(!stroke.finish(QStringLiteral("Carimbar peça")));
        QCOMPARE(doc->undoStack().count(), 0);
    }

    void strokeRefusesNormalOrLockedLayer()
    {
        auto doc = std::make_unique<Document>(Sprite::create(32, 16));
        QVERIFY(!TilemapStroke(*doc, 0).isActive());
        auto map = mapDoc(QSize(32, 16), {0, -1});
        map->sprite().layer(0).locked = true;
        QVERIFY(!TilemapStroke(*map, 0).isActive());
    }

    void terrainStrokePicksMasks()
    {
        auto doc = std::make_unique<Document>(Sprite::create(48, 48));
        const int layer = addTilemapLayer(*doc, 0, QSize(16, 16));
        const int terrain = addTerrain(*doc, layer, QStringLiteral("Grama"), kGreen);
        const TerrainInfo info = doc->sprite().tileset().terrains[size_t(terrain)];
        TilemapStroke stroke(*doc, layer);
        stroke.paintTerrain(QPoint(1, 1), terrain, false);
        QVERIFY(stroke.finish(QStringLiteral("Pintar terreno")));
        const TilemapGrid& g = *doc->sprite().layer(layer).tilemap;
        QCOMPARE(g.at(1, 1), info.tiles[15]);
        QCOMPARE(g.at(0, 0), info.tiles[8]);
        TilemapStroke erase(*doc, layer);
        erase.paintTerrain(QPoint(1, 1), terrain, true);
        QVERIFY(erase.finish(QStringLiteral("Apagar terreno")));
        for (int c : doc->sprite().layer(layer).tilemap->cells)
            QCOMPARE(c, -1);
    }

    void mergeRefusesTilemap()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        addLayer(*doc, 0);
        QVERIFY(!mergeLayerDown(*doc, 1));
    }

    void unlinkRefusesTilemap()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        addFrame(*doc, 0, false);
        QVERIFY(doc->sprite().sameCel(0, 0, 1));
        const int count = doc->undoStack().count();
        QVERIFY(!unlinkCels(*doc, 0, {0, 1}));
        QCOMPARE(doc->undoStack().count(), count);
    }

    // Review Focus: com camada de tilemap, novo/duplicar/apagar/mover quadro e desfazer mantêm o mapa em todos.
    void frameOpsKeepMap()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        const Sprite& s = doc->sprite();
        auto showsMap = [&](int frame) {
            const QImage& cel = s.cel(0, frame);
            return !cel.isNull() && allPixels(cel, QRect(0, 0, 16, 16), kRed) && allPixels(cel, QRect(16, 0, 16, 16), kBlue);
        };
        QCOMPARE(addFrame(*doc, 0, false), 1);
        QCOMPARE(addFrame(*doc, 1, true), 2);
        QCOMPARE(addLinkedFrame(*doc, 2), 3);
        for (int f = 0; f < s.frameCount(); ++f)
            QVERIFY2(showsMap(f), qPrintable(QString::number(f)));
        QVERIFY(moveFrame(*doc, 0, 3));
        QVERIFY(deleteFrame(*doc, 1));
        QCOMPARE(s.frameCount(), 3);
        for (int f = 0; f < s.frameCount(); ++f) {
            QVERIFY2(showsMap(f), qPrintable(QString::number(f)));
            QVERIFY(s.sameCel(0, 0, f));
        }
        // Pintar num quadro muda o mapa em todos.
        paintLine(*doc, QPoint(0, 0), QPoint(0, 0), kGreen);
        QCOMPARE(s.cel(0, 2).pixel(0, 0), kGreen);
        while (doc->undoStack().canUndo())
            doc->undoStack().undo();
        QCOMPARE(s.frameCount(), 1);
        QVERIFY(showsMap(0));
    }

    void scaleRefusesTilemap()
    {
        auto doc = mapDoc(QSize(32, 16), {0, -1});
        QString error;
        QVERIFY(!scaleSprite(*doc, QSize(64, 32), &error));
        QCOMPARE(error, QStringLiteral("Redimensionar não funciona com camadas de tilemap."));
    }

    void resizeCanvasShiftsGrid()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        QVERIFY(resizeCanvas(*doc, QSize(48, 16), CanvasAnchor{2, 1}));
        const Sprite& s = doc->sprite();
        QCOMPARE(s.layer(0).tilemap->cells, (std::vector<int>{-1, 0, 1}));
        QCOMPARE(s.cel(0, 0).pixel(20, 4), kRed);
        doc->undoStack().undo();
        QCOMPARE(s.layer(0).tilemap->cells, (std::vector<int>{0, 1}));
        QVERIFY(resizeCanvas(*doc, QSize(16, 16), CanvasAnchor{2, 1})); // corta a coluna da esquerda
        QCOMPARE(s.layer(0).tilemap->cells, (std::vector<int>{1}));
    }
    void paintingAnimatedTileEditsItsFrame()
    {
        auto doc = animDoc(QSize(16, 16), {0}, 2);
        paintAt(*doc, 1, QPoint(2, 2), kGreen);
        const Sprite& s = doc->sprite();
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(2, 2), kGreen);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(3, 2), kYellow);
        QCOMPARE(s.tileset().tiles[0].pixel(2, 2), kRed);
        QCOMPARE(s.cel(0, 0).pixel(2, 2), kRed);
        QCOMPARE(s.cel(0, 1).pixel(2, 2), kGreen);
    }

    void animatedCopiesFollowInSameFrame()
    {
        auto doc = animDoc(QSize(32, 16), {0, 0}, 2);
        QSignalSpy spy(doc.get(), &Document::pixelsChanged);
        paintAt(*doc, 1, QPoint(2, 2), kGreen);
        const Sprite& s = doc->sprite();
        QCOMPARE(s.cel(0, 1).pixel(18, 2), kGreen);
        QCOMPARE(s.cel(0, 0).pixel(18, 2), kRed);
        bool copyNotified = false;
        for (const QList<QVariant>& args : spy)
            copyNotified = copyNotified || (args.at(1).toInt() == 1 && args.at(2).toRect().contains(18, 2));
        QVERIFY(copyNotified);
    }

    void undoRestoresTileFrame()
    {
        auto doc = animDoc(QSize(32, 16), {0, 0}, 2);
        paintAt(*doc, 1, QPoint(2, 2), kGreen);
        doc->undoStack().undo();
        const Sprite& s = doc->sprite();
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(2, 2), kYellow);
        QCOMPARE(s.cel(0, 1).pixel(2, 2), kYellow);
        QCOMPARE(s.cel(0, 1).pixel(18, 2), kYellow);
        doc->undoStack().redo();
        QCOMPARE(s.cel(0, 1).pixel(18, 2), kGreen);
    }

    void stampAnimatedTileShowsEveryFrame()
    {
        auto doc = animDoc(QSize(32, 16), {-1, -1}, 3);
        TilemapStroke stroke(*doc, 0);
        stroke.stampTile(QPoint(1, 0), 0);
        const Sprite& s = doc->sprite();
        QCOMPARE(s.cel(0, 1).pixel(20, 2), kYellow); // já durante o traço
        QCOMPARE(s.cel(0, 2).pixel(20, 2), kRed);
        QVERIFY(stroke.finish(QStringLiteral("Pincel de peça")));
        QCOMPARE(s.cel(0, 0).pixel(20, 2), kRed);
        QCOMPARE(s.cel(0, 1).pixel(20, 2), kYellow);
        QCOMPARE(s.cel(0, 2).pixel(20, 2), kRed);
        doc->undoStack().undo();
        QCOMPARE(qAlpha(s.cel(0, 1).pixel(20, 2)), 0);
    }

    void animateTileAddsLinkedFrames()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        Sprite& s = doc->sprite();
        const int normal = s.addLayer(QStringLiteral("Fundo"));
        s.setCel(normal, 0, solid(QSize(32, 16), kGreen));
        QVERIFY(setTileFrameCount(*doc, 0, 4));
        QCOMPARE(s.frameCount(), 4);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Animar peça"));
        QCOMPARE(tileFrameCount(s.tileset(), 0), 4);
        QCOMPARE(tileFrameCount(s.tileset(), 1), 1);
        for (int f = 1; f < 4; ++f) {
            QVERIFY(s.sameCel(normal, 0, f));
            QCOMPARE(s.cel(0, f).pixel(2, 2), kRed); // quadros novos copiam o último
            QCOMPARE(s.tileset().extraFrames[0][size_t(f - 1)].pixel(2, 2), kRed);
        }
        QVERIFY(!s.sameCel(0, 0, 1));
        doc->undoStack().undo();
        QCOMPARE(s.frameCount(), 1);
        QCOMPARE(tileFrameCount(s.tileset(), 0), 1);
        QCOMPARE(s.cel(normal, 0).pixel(0, 0), kGreen);
    }

    void shrinkDropsEndFrames()
    {
        auto doc = animDoc(QSize(16, 16), {0}, 4);
        Sprite& s = doc->sprite();
        s.tileset().extraFrames[0] = {solid(QSize(16, 16), kYellow), solid(QSize(16, 16), kGreen),
                                      solid(QSize(16, 16), kWhite)};
        s.restoreStructure(s.structureSnapshot());
        QVERIFY(setTileFrameCount(*doc, 0, 2));
        QCOMPARE(tileFrameCount(s.tileset(), 0), 2);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(0, 0), kYellow);
        QCOMPARE(s.tileset().tiles[0].pixel(0, 0), kRed);
        QCOMPARE(s.frameCount(), 4); // a linha do tempo fica como está
        QCOMPARE(s.cel(0, 3).pixel(0, 0), kYellow);
        QCOMPARE(s.cel(0, 2).pixel(0, 0), kRed);
    }

    void stopAnimationKeepsFirst()
    {
        auto doc = animDoc(QSize(16, 16), {0}, 2);
        Sprite& s = doc->sprite();
        QVERIFY(!setTileFrameCount(*doc, 1, 1)); // já parada
        QVERIFY(!setTileFrameCount(*doc, 9, 3)); // peça inválida
        QVERIFY(!setTileFrameCount(*doc, 0, 2)); // sem mudança
        QVERIFY(setTileFrameCount(*doc, 0, 1));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Parar animação"));
        QCOMPARE(tileFrameCount(s.tileset(), 0), 1);
        QVERIFY(s.tileset().extraFrames.empty());
        QCOMPARE(s.cel(0, 1).pixel(0, 0), kRed);
        QVERIFY(s.sameCel(0, 0, 1));
        QVERIFY(setTileFrameCount(*doc, 0, 40)); // limitado a 16
        QCOMPARE(tileFrameCount(s.tileset(), 0), kMaxTileFrames);
        QCOMPARE(s.frameCount(), kMaxTileFrames);
    }

    void animateTerrainAnimatesItsTiles()
    {
        auto doc = mapDoc(QSize(64, 64), std::vector<int>(16, -1));
        Sprite& s = doc->sprite();
        QCOMPARE(addTerrain(*doc, 0, QStringLiteral("Grama"), kGreen), 0);
        QVERIFY(setTerrainFrameCount(*doc, 0, 3));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Animar terreno"));
        for (int mask = 1; mask < 16; ++mask)
            QCOMPARE(tileFrameCount(s.tileset(), s.tileset().terrains[0].tiles[size_t(mask)]), 3);
        QCOMPARE(tileFrameCount(s.tileset(), 0), 1);
        QCOMPARE(tileFrameCount(s.tileset(), 1), 1);
        QCOMPARE(s.frameCount(), 3);
        QVERIFY(!setTerrainFrameCount(*doc, 3, 3));
    }

    void deleteAnimatedTileRemovesFrames()
    {
        auto doc = mapDoc(QSize(32, 16), {0, 1});
        Sprite& s = doc->sprite();
        s.addFrame();
        s.tileset().extraFrames = {{solid(QSize(16, 16), kYellow)}, {solid(QSize(16, 16), kGreen)}};
        s.restoreStructure(s.structureSnapshot());
        QVERIFY(deleteTile(*doc, 0));
        QCOMPARE(int(s.tileset().extraFrames.size()), 1);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(0, 0), kGreen);
        QCOMPARE(s.cel(0, 1).pixel(20, 2), kGreen);
        doc->undoStack().undo();
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(0, 0), kYellow);
    }

    void deleteFramesKeepsTileFrames()
    {
        auto doc = animDoc(QSize(16, 16), {0}, 4);
        Sprite& s = doc->sprite();
        QVERIFY(setTileFrameCount(*doc, 0, 4));
        s.tileset().extraFrames[0][2].fill(kWhite);
        QVERIFY(deleteFrame(*doc, 3));
        QVERIFY(deleteFrame(*doc, 2));
        QCOMPARE(s.frameCount(), 2);
        paintAt(*doc, 1, QPoint(5, 5), kGreen);
        QCOMPARE(tileFrameCount(s.tileset(), 0), 4);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(5, 5), kGreen);
        QCOMPARE(s.tileset().extraFrames[0][2].pixel(5, 5), kWhite);
        QCOMPARE(s.cel(0, 1).pixel(5, 5), kGreen);
    }

    void linkedPaletteRecolorsAllTileFrames()
    {
        auto doc = animDoc(QSize(16, 16), {0}, 2);
        Sprite& s = doc->sprite();
        QImage second = solid(QSize(16, 16), kRed);
        second.setPixel(0, 0, kYellow);
        s.tileset().extraFrames[0] = {second};
        s.restoreStructure(s.structureSnapshot());
        s.palette().setColors({kRed, kYellow});
        s.setPaletteLinked(true);
        QVERIFY(editPaletteColor(*doc, 0, kBlue));
        QCOMPARE(s.tileset().tiles[0].pixel(5, 5), kBlue);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(5, 5), kBlue);
        QCOMPARE(s.tileset().extraFrames[0][0].pixel(0, 0), kYellow);
        QCOMPARE(s.cel(0, 1).pixel(5, 5), kBlue);
    }

    void emptyCellDiscardsInAnyFrame()
    {
        auto doc = animDoc(QSize(32, 16), {0, -1}, 2);
        QSignalSpy spy(doc.get(), &Document::tilePixelsDiscarded);
        paintAt(*doc, 1, QPoint(20, 2), kGreen);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(qAlpha(doc->sprite().cel(0, 1).pixel(20, 2)), 0);
    }
};

QTEST_MAIN(TstTilemapOps)
#include "tst_tilemapops.moc"
