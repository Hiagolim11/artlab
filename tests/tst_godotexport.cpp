#include <QtTest>

#include <QTemporaryDir>

#include "GodotExport.h"
#include "Sprite.h"

namespace {

QImage solid(QRgb color)
{
    QImage img(16, 16, QImage::Format_ARGB32);
    img.fill(color);
    return img;
}

// Terreno "Grama" com as peças 0..14 (máscara m → peça m − 1) e duas peças soltas (15 e 16).
Tileset sampleTileset()
{
    Tileset t;
    t.tileSize = QSize(16, 16);
    for (int i = 0; i < 17; ++i)
        t.tiles.push_back(solid(qRgb(i * 10, 100, 0)));
    TerrainInfo terrain;
    terrain.name = QStringLiteral("Grama");
    terrain.color = qRgb(0, 200, 0);
    for (int mask = 1; mask < 16; ++mask)
        terrain.tiles[size_t(mask)] = mask - 1;
    t.terrains.push_back(terrain);
    return t;
}

std::unique_ptr<Sprite> sampleSprite()
{
    auto s = Sprite::create(32, 16);
    s->tileset() = sampleTileset();
    s->addLayer(QStringLiteral("Chão: 1/2"));
    s->addLayer(QStringLiteral("Chão: 1/2"));
    auto layers = s->layersSnapshot();
    TilemapGrid g;
    g.columns = 2;
    g.rows = 1;
    g.cells = {-1, 14}; // máscara 15
    layers[1].info.tilemap = g;
    g.cells = {15, -1};
    layers[2].info.tilemap = g;
    layers[2].info.visible = false;
    s->restoreLayers(layers);
    return s;
}

QString readText(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

} // namespace

class TstGodotExport : public QObject
{
    Q_OBJECT
private slots:
    void atlasPutsTerrainBlocks()
    {
        const Tileset t = sampleTileset();
        const QList<QPoint> coords = godotAtlasCoords(t);
        QCOMPARE(coords.size(), 17);
        QCOMPARE(coords[14], QPoint(1, 1)); // máscara 15 no meio do bloco 4×4
        QCOMPARE(coords[7], QPoint(0, 0));  // máscara 8 no canto
        QCOMPARE(coords[15], QPoint(0, 4)); // soltas embaixo
        QCOMPARE(coords[16], QPoint(1, 4));
        const QImage atlas = godotAtlasImage(t);
        QCOMPARE(atlas.size(), QSize(8 * 16, 5 * 16));
        QCOMPARE(atlas.pixel(16 + 3, 16 + 3), t.tiles[14].pixel(0, 0));
        QCOMPARE(atlas.pixel(16 + 3, 64 + 3), t.tiles[16].pixel(0, 0));
        QCOMPARE(qAlpha(atlas.pixel(0, 48)), 0); // máscara 0: vazio
    }

    void atlasWithoutTerrains()
    {
        Tileset t;
        t.tileSize = QSize(8, 8);
        for (int i = 0; i < 10; ++i)
            t.tiles.push_back(QImage(8, 8, QImage::Format_ARGB32));
        const QList<QPoint> coords = godotAtlasCoords(t);
        QCOMPARE(coords[0], QPoint(0, 0));
        QCOMPARE(coords[9], QPoint(1, 1));
        QCOMPARE(godotAtlasImage(t).size(), QSize(64, 16));
    }

    void tileMapDataBytes()
    {
        TilemapGrid g;
        g.columns = 2;
        g.rows = 2;
        g.cells = {-1, 1, -1, 0};
        const QByteArray data = godotTileMapData(g, {QPoint(3, 0), QPoint(1, 300)});
        QCOMPARE(data.size(), 2 + 12 * 2);
        const QByteArray expected = QByteArray::fromHex("0000"
                                                        "0100" "0000" "0000" "0100" "2c01" "0000"
                                                        "0100" "0100" "0000" "0300" "0000" "0000");
        QCOMPARE(data.toHex(), expected.toHex());
    }

    void pathsFromBase()
    {
        QCOMPARE(godotExportPaths(QStringLiteral("/tmp/x/mapa.tscn")),
                 (QStringList{QStringLiteral("/tmp/x/mapa_tileset.png"), QStringLiteral("/tmp/x/mapa_tileset.tres"),
                              QStringLiteral("/tmp/x/mapa.tscn")}));
        QCOMPARE(godotExportPaths(QStringLiteral("/tmp/x/mapa")).last(), QStringLiteral("/tmp/x/mapa.tscn"));
    }

    void hasTilemapLayerChecks()
    {
        auto plain = Sprite::create(8, 8);
        QVERIFY(!hasTilemapLayer(*plain));
        QVERIFY(hasTilemapLayer(*sampleSprite()));
    }

    void exportWritesThreeFiles()
    {
        QTemporaryDir dir;
        auto s = sampleSprite();
        QString error;
        const QString base = dir.filePath(QStringLiteral("mapa.tscn"));
        QVERIFY2(exportGodotTilemap(*s, base, &error), qPrintable(error));
        const QStringList paths = godotExportPaths(base);
        for (const QString& p : paths)
            QVERIFY2(QFile::exists(p), qPrintable(p));
        QCOMPARE(QImage(paths[0]).size(), QSize(128, 80));

        const QString tres = readText(paths[1]);
        QVERIFY(tres.startsWith(QStringLiteral("[gd_resource type=\"TileSet\" load_steps=3 format=3]")));
        QVERIFY(tres.contains(QStringLiteral("[ext_resource type=\"Texture2D\" path=\"mapa_tileset.png\" id=\"1_tex\"]")));
        QVERIFY(tres.contains(QStringLiteral("texture_region_size = Vector2i(16, 16)")));
        QVERIFY(tres.contains(QStringLiteral("tile_size = Vector2i(16, 16)")));
        QVERIFY(tres.contains(QStringLiteral("terrain_set_0/mode = 1")));
        QVERIFY(tres.contains(QStringLiteral("terrain_set_0/terrain_0/name = \"Grama\"")));
        QVERIFY(tres.contains(QStringLiteral("terrain_set_0/terrain_0/color = Color(0, 0.784, 0, 1)")));
        QVERIFY(tres.contains(QStringLiteral("sources/0 = SubResource(\"TileSetAtlasSource_1\")")));
        QVERIFY(tres.contains(QStringLiteral("1:1/0 = 0\n1:1/0/terrain_set = 0\n1:1/0/terrain = 0\n")));
        QVERIFY(tres.contains(QStringLiteral("1:1/0/terrains_peering_bit/top_left_corner = 0")));
        QVERIFY(tres.contains(QStringLiteral("1:1/0/terrains_peering_bit/bottom_right_corner = 0")));
        // Máscara 1 (posição 3,0): só um canto, centro sem terreno.
        QVERIFY(tres.contains(QStringLiteral("3:0/0/terrain = -1\n3:0/0/terrains_peering_bit/top_left_corner = 0\n")));
        QVERIFY(!tres.contains(QStringLiteral("3:0/0/terrains_peering_bit/top_right_corner")));
        // Peça solta: só existe.
        QVERIFY(tres.contains(QStringLiteral("0:4/0 = 0\n")));
        QVERIFY(!tres.contains(QStringLiteral("0:4/0/terrain")));

        const QString tscn = readText(paths[2]);
        QVERIFY(tscn.startsWith(QStringLiteral("[gd_scene load_steps=2 format=3]")));
        QVERIFY(tscn.contains(QStringLiteral("[ext_resource type=\"TileSet\" path=\"mapa_tileset.tres\" id=\"1_ts\"]")));
        QVERIFY(tscn.contains(QStringLiteral("[node name=\"mapa\" type=\"Node2D\"]")));
        QCOMPARE(tscn.count(QStringLiteral("type=\"TileMapLayer\" parent=\".\"")), 2);
        QVERIFY(tscn.contains(QStringLiteral("[node name=\"Chão_1_2\" type=\"TileMapLayer\" parent=\".\"]")));
        QVERIFY(tscn.contains(QStringLiteral("[node name=\"Chão_1_2_2\" type=\"TileMapLayer\" parent=\".\"]")));
        QCOMPARE(tscn.count(QStringLiteral("visible = false")), 1);
        QCOMPARE(tscn.count(QStringLiteral("tile_set = ExtResource(\"1_ts\")")), 2);
        // Célula (1,0) com a peça de máscara 15 em atlas (1,1).
        QVERIFY(tscn.contains(QStringLiteral("tile_map_data = PackedByteArray(0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0)")));
    }

    void exportRefusesWithoutTiles()
    {
        QTemporaryDir dir;
        auto s = Sprite::create(16, 16);
        QString error;
        QVERIFY(!exportGodotTilemap(*s, dir.filePath(QStringLiteral("a.tscn")), &error));
        QCOMPARE(error, QStringLiteral("O sprite não tem camada de tilemap com peças."));
    }
};

QTEST_MAIN(TstGodotExport)
#include "tst_godotexport.moc"
