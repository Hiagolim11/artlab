#include <QtTest>

#include <algorithm>

#include "Sprite.h"
#include "Tilemap.h"

namespace {

QImage solidTile(QSize size, QRgb color)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(color);
    return img;
}

const QRgb kRed = qRgb(255, 0, 0);
const QRgb kBlue = qRgb(0, 0, 255);
const QRgb kGreen = qRgb(0, 200, 0);

// Tileset 16×16 com um terreno cujas peças são 1..15 (peça = máscara); a peça 0 é solta.
Tileset terrainTileset()
{
    Tileset t;
    t.tileSize = QSize(16, 16);
    for (int i = 0; i < 16; ++i)
        t.tiles.push_back(solidTile(t.tileSize, qRgb(i * 10, 0, 0)));
    TerrainInfo terrain;
    terrain.name = QStringLiteral("Grama");
    terrain.color = kGreen;
    terrain.tiles.fill(-1);
    for (int mask = 1; mask < 16; ++mask)
        terrain.tiles[size_t(mask)] = mask;
    t.terrains.push_back(terrain);
    return t;
}

TilemapGrid emptyGrid(int columns, int rows)
{
    TilemapGrid g;
    g.columns = columns;
    g.rows = rows;
    g.cells.assign(size_t(columns * rows), -1);
    return g;
}

// Sprite 16×16 com uma camada de tilemap cuja célula única é a peça 0, de 2 quadros (vermelho, azul).
void makeAnimatedSprite(Sprite& s)
{
    s.tileset().tileSize = QSize(16, 16);
    s.tileset().tiles = {solidTile(QSize(16, 16), kRed)};
    s.tileset().extraFrames = {{solidTile(QSize(16, 16), kBlue)}};
    std::vector<LayerData> layers = s.layersSnapshot();
    layers[0].info.tilemap = emptyGrid(1, 1);
    layers[0].info.tilemap->cells = {0};
    s.restoreLayers(layers);
}

} // namespace

class TstTilemap : public QObject
{
    Q_OBJECT
private slots:
    void gridSizeRoundsUp()
    {
        QCOMPARE(tilemapGridSize(QSize(40, 20), QSize(16, 16)), QSize(3, 2));
        QCOMPARE(tilemapGridSize(QSize(32, 32), QSize(16, 16)), QSize(2, 2));
        QCOMPARE(tilemapGridSize(QSize(32, 32), QSize()), QSize(0, 0));
    }

    void renderPlacesTiles()
    {
        Tileset t;
        t.tileSize = QSize(16, 16);
        t.tiles = {solidTile(t.tileSize, kRed), solidTile(t.tileSize, kBlue)};
        TilemapGrid g = emptyGrid(3, 2);
        g.cells = {0, -1, 1, 7, 1, 0}; // 7 não existe: célula vazia
        const QImage img = renderTilemap(g, t, QSize(40, 20));
        QCOMPARE(img.size(), QSize(40, 20));
        QCOMPARE(img.format(), QImage::Format_ARGB32);
        QCOMPARE(img.pixel(0, 0), kRed);
        QCOMPARE(qAlpha(img.pixel(20, 5)), 0);
        QCOMPARE(img.pixel(39, 15), kBlue); // terceira coluna, recortada na borda
        QCOMPARE(qAlpha(img.pixel(2, 17)), 0);
        QCOMPARE(img.pixel(20, 19), kBlue);
        QCOMPARE(img.pixel(39, 19), kRed);
    }

    void layoutHasEveryMask()
    {
        std::array<int, 16> sorted = kTerrainLayout;
        std::sort(sorted.begin(), sorted.end());
        for (int i = 0; i < 16; ++i)
            QCOMPARE(sorted[size_t(i)], i);
        QCOMPARE(kTerrainLayout[5], 15); // máscara cheia perto do centro
        QCOMPARE(kTerrainLayout[12], 0); // vazia num canto
    }

    void layoutIsSeamless()
    {
        // Cantos vizinhos no bloco 4×4 batem: o canto direito de uma peça é o esquerdo da seguinte.
        auto mask = [](int c, int r) { return kTerrainLayout[size_t(r * 4 + c)]; };
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 3; ++c) {
                QCOMPARE(bool(mask(c, r) & 2), bool(mask(c + 1, r) & 1));
                QCOMPARE(bool(mask(c, r) & 8), bool(mask(c + 1, r) & 4));
            }
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c) {
                QCOMPARE(bool(mask(c, r) & 4), bool(mask(c, r + 1) & 1));
                QCOMPARE(bool(mask(c, r) & 8), bool(mask(c, r + 1) & 2));
            }
    }

    void guideTileFillsCorners()
    {
        const QImage img = terrainGuideTile(QSize(16, 16), kGreen, 1 | 8);
        QCOMPARE(img.size(), QSize(16, 16));
        QCOMPARE(img.pixel(0, 0), kGreen);
        QCOMPARE(img.pixel(7, 7), kGreen);
        QCOMPARE(qAlpha(img.pixel(8, 0)), 0);
        QCOMPARE(qAlpha(img.pixel(0, 8)), 0);
        QCOMPARE(img.pixel(15, 15), kGreen);
        QCOMPARE(img.pixel(8, 8), kGreen);
    }

    void terrainCellLookup()
    {
        const Tileset t = terrainTileset();
        QCOMPARE(terrainCellOf(t, 5).terrain, 0);
        QCOMPARE(terrainCellOf(t, 5).mask, 5);
        QCOMPARE(terrainCellOf(t, 0).terrain, -1); // peça solta
        QCOMPARE(terrainCellOf(t, -1).terrain, -1);
    }

    void paintTerrainSetsNeighbours()
    {
        const Tileset t = terrainTileset();
        TilemapGrid g = emptyGrid(3, 3);
        QVERIFY(paintTerrain(g, t, 0, QPoint(1, 1), false));
        QCOMPARE(g.at(1, 1), 15);
        QCOMPARE(g.at(2, 1), 1 | 4); // TL e BL da vizinha da direita
        QCOMPARE(g.at(0, 1), 2 | 8);
        QCOMPARE(g.at(1, 0), 4 | 8);
        QCOMPARE(g.at(1, 2), 1 | 2);
        QCOMPARE(g.at(2, 2), 1);
        QCOMPARE(g.at(0, 0), 8);
        QVERIFY(!paintTerrain(g, t, 0, QPoint(1, 1), false)); // nada novo
        QVERIFY(paintTerrain(g, t, 0, QPoint(2, 1), false));
        QCOMPARE(g.at(2, 1), 15);
        QCOMPARE(g.at(1, 1), 15);
        QCOMPARE(g.at(2, 2), 1 | 2);
    }

    void paintTerrainAtEdge()
    {
        const Tileset t = terrainTileset();
        TilemapGrid g = emptyGrid(2, 2);
        QVERIFY(paintTerrain(g, t, 0, QPoint(0, 0), false));
        QCOMPARE(g.at(0, 0), 15);
        QCOMPARE(g.at(1, 1), 1);
        QVERIFY(!paintTerrain(g, t, 0, QPoint(5, 5), false)); // fora da grade
        QVERIFY(!paintTerrain(g, t, 3, QPoint(0, 0), false)); // terreno inexistente
    }

    void eraseTerrainClears()
    {
        const Tileset t = terrainTileset();
        TilemapGrid g = emptyGrid(3, 3);
        paintTerrain(g, t, 0, QPoint(1, 1), false);
        QVERIFY(paintTerrain(g, t, 0, QPoint(1, 1), true));
        for (int cell : g.cells)
            QCOMPARE(cell, -1);
    }

    void paintTerrainKeepsOtherTiles()
    {
        const Tileset t = terrainTileset();
        TilemapGrid g = emptyGrid(3, 3);
        g.cells[size_t(1 * 3 + 2)] = 0; // peça solta à direita do centro
        paintTerrain(g, t, 0, QPoint(1, 1), false);
        QCOMPARE(g.at(2, 1), 0);
        QCOMPARE(g.at(2, 2), 1);
        QVERIFY(paintTerrain(g, t, 0, QPoint(2, 1), false)); // pintar por cima troca a peça
        QCOMPARE(g.at(2, 1), 15);
    }

    void missingTerrainTileLeavesEmpty()
    {
        Tileset t = terrainTileset();
        t.terrains[0].tiles[1] = -1;
        TilemapGrid g = emptyGrid(3, 3);
        paintTerrain(g, t, 0, QPoint(1, 1), false);
        QCOMPARE(g.at(2, 2), -1);
        QCOMPARE(g.at(1, 1), 15);
    }

    void tilemapLayerSharesOneCel()
    {
        auto s = Sprite::create(32, 16);
        s->tileset().tileSize = QSize(16, 16);
        s->tileset().tiles = {solidTile(QSize(16, 16), kRed)};
        s->addFrame();
        s->addFrame();
        std::vector<LayerData> layers = s->layersSnapshot();
        TilemapGrid g = emptyGrid(2, 1);
        g.cells = {-1, 0};
        layers[0].info.tilemap = g;
        s->restoreLayers(layers);
        QVERIFY(s->layer(0).isTilemap());
        QCOMPARE(s->linkedFrames(0, 0), (QList<int>{0, 1, 2}));
        QCOMPARE(s->cel(0, 2).pixel(20, 3), kRed);
        QCOMPARE(qAlpha(s->cel(0, 1).pixel(3, 3)), 0);
        s->addFrame();
        QCOMPARE(s->cel(0, 3).pixel(20, 3), kRed);
        QVERIFY(s->sameCel(0, 0, 3));
    }

    void restoreRepairsGrid()
    {
        auto s = Sprite::create(48, 16);
        s->tileset().tileSize = QSize(16, 16);
        s->tileset().tiles = {solidTile(QSize(16, 16), kRed)};
        std::vector<LayerData> layers = s->layersSnapshot();
        TilemapGrid g = emptyGrid(1, 1);
        g.cells = {0};
        layers[0].info.tilemap = g; // pequena demais
        s->restoreLayers(layers);
        const TilemapGrid& fixed = *s->layer(0).tilemap;
        QCOMPARE(fixed.columns, 3);
        QCOMPARE(fixed.rows, 1);
        QCOMPARE(fixed.cells, (std::vector<int>{0, -1, -1}));
        layers = s->layersSnapshot();
        layers[0].info.tilemap->cells = {9, 0, -5}; // índices inválidos
        s->restoreLayers(layers);
        QCOMPARE(s->layer(0).tilemap->cells, (std::vector<int>{-1, 0, -1}));
    }

    void addFrameKeepsTilemap()
    {
        auto s = Sprite::create(16, 16);
        s->tileset().tileSize = QSize(16, 16);
        s->tileset().tiles = {solidTile(QSize(16, 16), kBlue)};
        std::vector<LayerData> layers = s->layersSnapshot();
        layers[0].info.tilemap = emptyGrid(1, 1);
        layers[0].info.tilemap->cells = {0};
        s->restoreLayers(layers);
        SpriteStructure st = s->structureSnapshot();
        st.frames.push_back(FrameInfo{});
        st.layers[0].cels.push_back(QImage()); // quadro novo sem cel, como FrameOps faz
        st.layers[0].links.clear();
        s->restoreStructure(st);
        QCOMPARE(s->frameCount(), 2);
        QCOMPARE(s->cel(0, 1).pixel(0, 0), kBlue);
        QVERIFY(s->sameCel(0, 0, 1));
    }

    void snapshotKeepsTileset()
    {
        auto s = Sprite::create(16, 16);
        s->tileset().tileSize = QSize(16, 16);
        s->tileset().tiles = {solidTile(QSize(16, 16), kBlue)};
        const SpriteStructure st = s->structureSnapshot();
        s->tileset().tiles.push_back(solidTile(QSize(16, 16), kRed));
        s->tileset().tiles[0].fill(kRed);
        s->restoreStructure(st);
        QCOMPARE(int(s->tileset().tiles.size()), 1);
        QCOMPARE(s->tileset().tiles[0].pixel(0, 0), kBlue);
        Sprite copy(*s);
        QCOMPARE(copy.tileset().tileSize, QSize(16, 16));
        QCOMPARE(int(copy.tileset().tiles.size()), 1);
    }

    void tilemapWithoutTilesetBecomesNormal()
    {
        auto s = Sprite::create(16, 16);
        std::vector<LayerData> layers = s->layersSnapshot();
        layers[0].info.tilemap = emptyGrid(1, 1);
        s->restoreLayers(layers);
        QVERIFY(!s->layer(0).isTilemap());
    }

    void refreshRerendersInPlace()
    {
        auto s = Sprite::create(16, 16);
        s->tileset().tileSize = QSize(16, 16);
        s->tileset().tiles = {solidTile(QSize(16, 16), kBlue)};
        s->addFrame();
        std::vector<LayerData> layers = s->layersSnapshot();
        layers[0].info.tilemap = emptyGrid(1, 1);
        layers[0].info.tilemap->cells = {0};
        s->restoreLayers(layers);
        s->tileset().tiles[0].fill(kRed);
        s->refreshTilemap(0);
        QCOMPARE(s->cel(0, 1).pixel(4, 4), kRed);
        QVERIFY(s->sameCel(0, 0, 1));
    }
    void tileFrameHelpers()
    {
        Tileset t;
        t.tileSize = QSize(16, 16);
        t.tiles = {solidTile(t.tileSize, kRed), solidTile(t.tileSize, kBlue)};
        QCOMPARE(tileFrameCount(t, 0), 1);
        QCOMPARE(tilesetCycle(t), qint64(1));
        t.extraFrames = {{solidTile(t.tileSize, kGreen), solidTile(t.tileSize, kBlue)}, {solidTile(t.tileSize, kRed)}};
        QCOMPARE(tileFrameCount(t, 0), 3);
        QCOMPARE(tileFrameCount(t, 1), 2);
        QCOMPARE(tileFrameCount(t, 5), 1);
        QCOMPARE(tileFrameImage(t, 0, 0).pixel(0, 0), kRed);
        QCOMPARE(tileFrameImage(t, 0, 4).pixel(0, 0), kGreen); // 4 mod 3 = 1
        QCOMPARE(tileFrameImage(t, 0, 2).pixel(0, 0), kBlue);
        QVERIFY(tileFrameImage(t, 7, 0).isNull());
        QVERIFY(tileFrameImage(t, -1, 0).isNull());
        QVERIFY(tileFrameImageRef(t, 7, 0) == nullptr);
        tileFrameImageRef(t, 1, 3)->fill(kGreen); // 3 mod 2 = 1
        QCOMPARE(t.extraFrames[1][0].pixel(0, 0), kGreen);
        QCOMPARE(tilesetCycle(t), qint64(6));
    }

    void renderUsesTimelineFrame()
    {
        Tileset t;
        t.tileSize = QSize(16, 16);
        t.tiles = {solidTile(t.tileSize, kRed)};
        t.extraFrames = {{solidTile(t.tileSize, kBlue)}};
        TilemapGrid g = emptyGrid(1, 1);
        g.cells = {0};
        QCOMPARE(renderTilemap(g, t, QSize(16, 16)).pixel(3, 3), kRed);
        QCOMPARE(renderTilemap(g, t, QSize(16, 16), 0).pixel(3, 3), kRed);
        QCOMPARE(renderTilemap(g, t, QSize(16, 16), 1).pixel(3, 3), kBlue);
        QCOMPARE(renderTilemap(g, t, QSize(16, 16), 2).pixel(3, 3), kRed);
    }

    void animatedLayerHasCelPerPhase()
    {
        auto s = Sprite::create(16, 16);
        s->addFrame();
        s->addFrame();
        makeAnimatedSprite(*s);
        QVERIFY(s->sameCel(0, 0, 2));
        QVERIFY(!s->sameCel(0, 0, 1));
        QCOMPARE(s->cel(0, 0).pixel(4, 4), kRed);
        QCOMPARE(s->cel(0, 1).pixel(4, 4), kBlue);
        QCOMPARE(s->cel(0, 2).pixel(4, 4), kRed);
        s->tileset().extraFrames[0][0].fill(kGreen);
        s->refreshTilemap(0);
        QCOMPARE(s->cel(0, 1).pixel(4, 4), kGreen);
        QCOMPARE(s->cel(0, 2).pixel(4, 4), kRed);
        QVERIFY(s->sameCel(0, 0, 2));
    }

    void normalizeFitsAndTrimsFrames()
    {
        auto s = Sprite::create(16, 16);
        SpriteStructure st = s->structureSnapshot();
        st.tileset.tileSize = QSize(16, 16);
        st.tileset.tiles = {solidTile(QSize(16, 16), kRed), solidTile(QSize(16, 16), kBlue)};
        std::vector<QImage> many;
        many.push_back(QImage(8, 8, QImage::Format_RGB32));
        many.back().fill(kGreen);
        for (int i = 1; i < 17; ++i)
            many.push_back(solidTile(QSize(16, 16), kBlue));
        st.tileset.extraFrames = {many}; // uma lista só para duas peças
        s->restoreStructure(st);
        const Tileset& t = s->tileset();
        QCOMPARE(int(t.extraFrames.size()), 2);
        QCOMPARE(int(t.extraFrames[0].size()), kMaxTileFrames - 1);
        QVERIFY(t.extraFrames[1].empty());
        QCOMPARE(t.extraFrames[0][0].size(), QSize(16, 16));
        QCOMPARE(t.extraFrames[0][0].format(), QImage::Format_ARGB32);
        QCOMPARE(t.extraFrames[0][0].pixel(2, 2), kGreen);
        QCOMPARE(qAlpha(t.extraFrames[0][0].pixel(12, 12)), 0);
        QCOMPARE(tileFrameCount(t, 0), kMaxTileFrames);
        st.tileset.extraFrames = {{}, {}, {}}; // nenhuma peça anima
        s->restoreStructure(st);
        QVERIFY(s->tileset().extraFrames.empty());
    }

    void addFrameFollowsPhase()
    {
        auto s = Sprite::create(16, 16);
        makeAnimatedSprite(*s);
        s->addFrame();
        s->addFrame();
        QCOMPARE(s->frameCount(), 3);
        QVERIFY(s->sameCel(0, 0, 2));
        QVERIFY(!s->sameCel(0, 0, 1));
        QCOMPARE(s->cel(0, 1).pixel(4, 4), kBlue);
        QCOMPARE(s->cel(0, 2).pixel(4, 4), kRed);
    }
};

QTEST_MAIN(TstTilemap)
#include "tst_tilemap.moc"
