#include <QtTest>
#include <algorithm>
#include <limits>
#include <memory>
#include <QBuffer>
#include <QElapsedTimer>
#include <QLibraryInfo>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>

#include <miniz.h>

#include "PaletteVariants.h"
#include "PxaFormat.h"
#include "Skeleton.h"
#include "Sprite.h"
#include "SpriteSlices.h"
#include "Tags.h"
#include "Tilemap.h"

namespace {

const QString kCorrupt = QStringLiteral("O arquivo está corrompido ou não é um projeto do ArtLab.");

void writeBytes(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray readBytes(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

// Zip em memória com os arquivos dados (nome → conteúdo).
QByteArray makeZip(const QList<QPair<QByteArray, QByteArray>>& entries)
{
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0))
        return {};
    for (const auto& [name, data] : entries)
        mz_zip_writer_add_mem(&zip, name.constData(), data.constData(), size_t(data.size()), MZ_DEFAULT_COMPRESSION);
    void* buf = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&zip, &buf, &size);
    QByteArray out(static_cast<const char*>(buf), qsizetype(size));
    mz_free(buf);
    mz_zip_writer_end(&zip);
    return out;
}

QByteArray minimalJson(int version, int width)
{
    return QStringLiteral(R"({"format":"artlab-pxa","version":%1,"width":%2,"height":4,"palette":[],)"
                          R"("layers":[{"name":"Camada 1","visible":true,"locked":false,"opacity":100}],)"
                          R"("frames":[{"duration":100}],"onion":{"enabled":true,"before":1,"after":1,"opacity":30},"cels":[]})")
        .arg(version)
        .arg(width)
        .toUtf8();
}

QByteArray pngOf(const QImage& image)
{
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

QJsonObject projectJson(const QString& path, bool* hasFramesSheet)
{
    const QByteArray bytes = readBytes(path);
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0))
        return {};
    *hasFramesSheet = mz_zip_reader_locate_file(&zip, "tileset-frames.png", nullptr, 0) >= 0;
    size_t size = 0;
    void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
    const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
    mz_free(json);
    mz_zip_reader_end(&zip);
    return o;
}

// Projeto 32×4 com 2 peças 16×16 e o trecho dado no fim do JSON do tileset.
QByteArray framesJson(const char* extra)
{
    QByteArray json = minimalJson(1, 32);
    json.replace(R"("cels":[])", QByteArray(R"("cels":[],"tileset":{"tileWidth":16,"tileHeight":16,"count":2,)"
                                            R"("file":"tileset.png")") + extra + "}");
    return json;
}

QByteArray solidPng(QSize size, QRgb color)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(color);
    return pngOf(img);
}

bool zipHas(const QString& path, const char* name)
{
    const QByteArray bytes = readBytes(path);
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0))
        return false;
    const bool found = mz_zip_reader_locate_file(&zip, name, nullptr, 0) >= 0;
    mz_zip_reader_end(&zip);
    return found;
}

QByteArray grayPng(QSize size)
{
    QImage img(size, QImage::Format_Grayscale8);
    img.fill(1);
    return pngOf(img);
}

} // namespace

class TstPxa : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    QString path;

private slots:
    void init() { path = dir.filePath(QStringLiteral("t.pxa")); QFile::remove(path); }

    void roundTripPreservesEverything()
    {
        auto s = Sprite::create(5, 3);
        s->addLayer(QStringLiteral("Brilho"));
        s->addFrame(250);
        s->layer(1).visible = false;
        s->layer(1).locked = true;
        s->layer(1).opacityPercent = 40;
        s->ensureCel(1, 1).setPixel(4, 2, qRgba(1, 2, 3, 77));
        s->onion() = {2, 0, 55, false};
        QList<QRgb> pal = s->palette().colors();
        pal[0] = qRgba(10, 20, 30, 40);
        s->palette().setColors(pal);

        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QCOMPARE(r->size(), QSize(5, 3));
        QCOMPARE(r->layerCount(), 2);
        QCOMPARE(r->frameCount(), 2);
        QCOMPARE(r->layer(0).name, QStringLiteral("Camada 1"));
        QCOMPARE(r->layer(1).name, QStringLiteral("Brilho"));
        QVERIFY(!r->layer(1).visible);
        QVERIFY(r->layer(1).locked);
        QCOMPARE(r->layer(1).opacityPercent, 40);
        QCOMPARE(r->frame(0).durationMs, 100);
        QCOMPARE(r->frame(1).durationMs, 250);
        QCOMPARE(r->cel(1, 1).pixel(4, 2), qRgba(1, 2, 3, 77));
        QCOMPARE(r->cel(1, 1).pixel(0, 0), 0u);
        QVERIFY(r->cel(0, 0).isNull());
        QVERIFY(r->cel(1, 0).isNull());
        QCOMPARE(r->palette().colors(), s->palette().colors());
        QCOMPARE(r->onion().before, 2);
        QCOMPARE(r->onion().after, 0);
        QCOMPARE(r->onion().opacityPercent, 55);
        QVERIFY(!r->onion().enabled);
    }

    void tagsRoundTrip()
    {
        auto sprite = Sprite::create(4, 4);
        for (int f = 1; f < 6; ++f)
            sprite->addFrame();
        FrameTag idle{QStringLiteral("idle"), 0, 1, qRgb(0x4F, 0xA3, 0x4F), TagDirection::Forward};
        FrameTag walk{QStringLiteral("walk"), 2, 5, qRgb(0x3A, 0x8F, 0xC0), TagDirection::PingPong};
        sprite->tags() = {idle, walk};
        QString error;
        QVERIFY2(savePxa(*sprite, path, &error), qPrintable(error));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->tags().size(), size_t(2));
        QCOMPARE(loaded->tags()[0], idle);
        QCOMPARE(loaded->tags()[1], walk);
    }

    void badTagsSkipped()
    {
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("frames":[{"duration":100}])",
                     R"("frames":[{"duration":100},{"duration":100},{"duration":100},{"duration":100}])");
        json.replace(R"("cels":[])",
                     R"("cels":[],"tags":[{"name":"a","from":0,"to":1,"color":"#c03a3aff","direction":"forward"},)"
                     R"({"name":"b","from":1,"to":2},{"name":"c","from":3,"to":9},)"
                     R"({"name":"d","from":3,"to":3,"direction":"x","color":"lixo"},7])");
        writeBytes(path, makeZip({{"project.json", json}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->tags().size(), size_t(2));
        QCOMPARE(loaded->tags()[0].name, QStringLiteral("a"));
        QCOMPARE(loaded->tags()[1].name, QStringLiteral("d"));
        QCOMPARE(loaded->tags()[1].direction, TagDirection::Forward);
        QCOMPARE(loaded->tags()[1].color, FrameTag{}.color);
    }

    void skeletonRoundTrip()
    {
        auto sprite = Sprite::create(32, 32);
        sprite->addFrame();
        sprite->addFrame();
        SpriteSkeleton s = defaultSkeleton(QRect(4, 2, 20, 28), SkeletonView::Side, true);
        s.baseFrame = 2;
        s.itemLeftHand = true;
        s.itemInFront = false;
        paintManualParts(s, QSize(32, 32), QPoint(10, 12), 3, BodyPart::Item);
        sprite->skeleton() = s;
        QString error;
        QVERIFY2(savePxa(*sprite, path, &error), qPrintable(error));
        QVERIFY(zipHas(path, "skeleton-parts.png"));
        bool frames = false;
        const QJsonObject root = projectJson(path, &frames);
        QCOMPARE(root.value("version").toInt(), 1);
        QVERIFY(root.value("skeleton").isObject());
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(loaded->skeleton().has_value());
        QCOMPARE(loaded->skeleton()->manualParts.format(), QImage::Format_Grayscale8);
        QVERIFY(*loaded->skeleton() == s);
    }

    void noSkeletonUnchanged()
    {
        auto sprite = Sprite::create(8, 8);
        QString error;
        QVERIFY2(savePxa(*sprite, path, &error), qPrintable(error));
        bool frames = false;
        const QJsonObject root = projectJson(path, &frames);
        QVERIFY(!root.contains("skeleton"));
        QVERIFY(!zipHas(path, "skeleton-parts.png"));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(!loaded->skeleton().has_value());

        auto noParts = Sprite::create(8, 8);
        noParts->skeleton() = defaultSkeleton(QRect(0, 0, 8, 8), SkeletonView::Front, false);
        QVERIFY2(savePxa(*noParts, path, &error), qPrintable(error));
        QVERIFY(!zipHas(path, "skeleton-parts.png"));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(loaded->skeleton().has_value());
        QVERIFY(loaded->skeleton()->manualParts.isNull());
    }

    void badSkeletonIgnored()
    {
        QJsonObject skeleton = skeletonToJson(defaultSkeleton(QRect(0, 0, 4, 4), SkeletonView::Side, false));
        QJsonArray joints = skeleton.value("joints").toArray();
        joints.removeLast();
        skeleton.insert("joints", joints);
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])", QByteArray(R"("cels":[],"skeleton":)")
                                         + QJsonDocument(skeleton).toJson(QJsonDocument::Compact));
        writeBytes(path, makeZip({{"project.json", json}, {"skeleton-parts.png", grayPng(QSize(4, 4))}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(!loaded->skeleton().has_value());

        QByteArray notObject = minimalJson(1, 4);
        notObject.replace(R"("cels":[])", R"("cels":[],"skeleton":7)");
        writeBytes(path, makeZip({{"project.json", notObject}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(!loaded->skeleton().has_value());
    }

    void partsWrongSizeDropped()
    {
        const QJsonObject skeleton = skeletonToJson(defaultSkeleton(QRect(0, 0, 32, 4), SkeletonView::Side, false));
        QByteArray json = minimalJson(1, 32);
        json.replace(R"("cels":[])", QByteArray(R"("cels":[],"skeleton":)")
                                         + QJsonDocument(skeleton).toJson(QJsonDocument::Compact));
        writeBytes(path, makeZip({{"project.json", json}, {"skeleton-parts.png", grayPng(QSize(8, 8))}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(loaded->skeleton().has_value());
        QVERIFY(loaded->skeleton()->manualParts.isNull());

        writeBytes(path, makeZip({{"project.json", json}, {"skeleton-parts.png", grayPng(QSize(32, 4))}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->skeleton()->manualParts.size(), QSize(32, 4));
        QCOMPARE(int(loaded->skeleton()->manualParts.constScanLine(0)[0]), 1);
    }

    void slicesRoundTrip()
    {
        auto sprite = Sprite::create(8, 8);
        SpriteSlice button;
        button.name = QStringLiteral("botão");
        button.color = qRgb(0x4C, 0xAF, 0x50);
        button.bounds = QRect(1, 2, 6, 5);
        button.center = QRect(2, 1, 2, 3);
        button.pivot = QPoint(3, 5);
        SpriteSlice plain;
        plain.name = QStringLiteral("area");
        plain.bounds = QRect(0, 0, 8, 8);
        sprite->slices() = {button, plain};
        QString error;
        QVERIFY2(savePxa(*sprite, path, &error), qPrintable(error));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->slices().size(), size_t(2));
        QCOMPARE(loaded->slices()[0], button);
        QCOMPARE(loaded->slices()[1], plain);
    }

    void badSlicesSkipped()
    {
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])",
                     R"("cels":[],"slices":[{"name":"zero","x":0,"y":0,"w":0,"h":2},)"
                     R"({"name":"fora","x":9,"y":9,"w":2,"h":2},7,)"
                     R"({"name":"meio","x":2,"y":-1,"w":4,"h":3,"pivot":{"x":1,"y":3}},)"
                     R"({"x":0,"y":0,"w":1,"h":1,"center":"lixo"}])");
        writeBytes(path, makeZip({{"project.json", json}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->slices().size(), size_t(2));
        const SpriteSlice& meio = loaded->slices()[0];
        QCOMPARE(meio.name, QStringLiteral("meio"));
        QCOMPARE(meio.bounds, QRect(2, 0, 2, 2));
        QVERIFY(meio.pivot);
        QCOMPARE(*meio.pivot, QPoint(1, 2));
        QCOMPARE(loaded->slices()[1].name, QStringLiteral("Slice 2"));
        QVERIFY(!loaded->slices()[1].center);
    }

    void variantsRoundTrip()
    {
        auto sprite = Sprite::create(4, 4);
        const PaletteVariant fire{QStringLiteral("Fogo"),
                                  {{qRgba(0, 255, 0, 255), qRgba(255, 80, 0, 255)},
                                   {qRgba(0, 0, 255, 128), qRgba(255, 255, 0, 64)}}};
        const PaletteVariant empty{QStringLiteral("Vazia"), {}};
        sprite->paletteVariants() = {fire, empty};
        sprite->setPaletteLinked(true);
        QString error;
        QVERIFY2(savePxa(*sprite, path, &error), qPrintable(error));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->paletteVariants().size(), size_t(2));
        QVERIFY(loaded->paletteVariants()[0] == fire);
        QVERIFY(loaded->paletteVariants()[1] == empty);
        QVERIFY(loaded->paletteLinked());
    }

    void badVariantsSkipped()
    {
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])",
                     R"("cels":[],"paletteLinked":"sim","paletteVariants":[7,)"
                     R"({"name":"Gelo","swaps":[{"from":"#ff0000ff","to":"#0000ffff"},)"
                     R"({"from":"lixo","to":"#00ff00ff"},3,{"from":"#00ff00ff","to":"#00ff00ff"}]},)"
                     R"({"swaps":"lixo"}])");
        writeBytes(path, makeZip({{"project.json", json}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->paletteVariants().size(), size_t(2));
        const PaletteVariant& gelo = loaded->paletteVariants()[0];
        QCOMPARE(gelo.name, QStringLiteral("Gelo"));
        QVERIFY(gelo.swaps == (std::vector<ColorSwap>{{qRgba(255, 0, 0, 255), qRgba(0, 0, 255, 255)}}));
        QCOMPARE(loaded->paletteVariants()[1].name, QStringLiteral("Variação 2"));
        QVERIFY(loaded->paletteVariants()[1].swaps.empty());
        QVERIFY(!loaded->paletteLinked());
    }

    void tilemapRoundTrip()
    {
        const QRgb R = qRgba(255, 0, 0, 255);
        const QRgb G = qRgba(0, 200, 0, 255);
        auto s = Sprite::create(40, 16);
        s->addFrame();
        s->addLayer(QStringLiteral("Mapa"));
        Tileset& ts = s->tileset();
        ts.tileSize = QSize(16, 16);
        for (QRgb c : {R, G}) {
            QImage t(16, 16, QImage::Format_ARGB32);
            t.fill(Qt::transparent);
            t.setPixel(3, 5, c);
            ts.tiles.push_back(t);
        }
        TerrainInfo terrain;
        terrain.name = QStringLiteral("Grama");
        terrain.color = G;
        terrain.tiles[15] = 1;
        ts.terrains.push_back(terrain);
        auto layers = s->layersSnapshot();
        TilemapGrid g;
        g.columns = 3;
        g.rows = 1;
        g.cells = {1, -1, 0};
        layers[1].info.tilemap = g;
        s->restoreLayers(layers);
        s->ensureCel(0, 1).setPixel(0, 0, R);

        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QCOMPARE(r->tileset().tileSize, QSize(16, 16));
        QCOMPARE(int(r->tileset().tiles.size()), 2);
        QCOMPARE(r->tileset().tiles[0], ts.tiles[0]);
        QCOMPARE(r->tileset().tiles[1], ts.tiles[1]);
        QCOMPARE(int(r->tileset().terrains.size()), 1);
        QVERIFY(r->tileset().terrains[0] == terrain);
        QVERIFY(r->layer(1).isTilemap());
        QCOMPARE(r->layer(1).tilemap->cells, (std::vector<int>{1, -1, 0}));
        QCOMPARE(r->cel(1, 1).pixel(3, 5), G); // quadro 1 mostra o mapa
        QCOMPARE(r->cel(1, 0).pixel(32 + 3, 5), R);
        QVERIFY(r->sameCel(1, 0, 1));
        QCOMPARE(r->cel(0, 1).pixel(0, 0), R);

        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        QVERIFY(mz_zip_reader_locate_file(&zip, "tileset.png", nullptr, 0) >= 0);
        QVERIFY(mz_zip_reader_locate_file(&zip, "cels/1_0.png", nullptr, 0) < 0); // cels do tilemap não vão
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        const QJsonObject jt = o.value("tileset").toObject();
        QCOMPARE(jt.value("tileWidth").toInt(), 16);
        QCOMPARE(jt.value("count").toInt(), 2);
        const QJsonObject jm = o.value("layers").toArray().at(1).toObject().value("tilemap").toObject();
        QCOMPARE(jm.value("columns").toInt(), 3);
        QCOMPARE(jm.value("cells").toArray(), (QJsonArray{1, -1, 0}));
        QVERIFY(!o.value("layers").toArray().at(1).toObject().contains("links"));
    }

    void emptyTilesetRoundTrip()
    {
        auto s = Sprite::create(32, 32);
        s->tileset().tileSize = QSize(8, 8);
        auto layers = s->layersSnapshot();
        layers[0].info.tilemap = TilemapGrid{};
        s->restoreLayers(layers);
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QCOMPARE(r->tileset().tileSize, QSize(8, 8));
        QVERIFY(r->tileset().tiles.empty());
        QVERIFY(r->layer(0).isTilemap());
        QCOMPARE(r->layer(0).tilemap->columns, 4);
    }

    void badTilesetTolerated()
    {
        QImage sheet(16 * 16, 16, QImage::Format_ARGB32);
        sheet.fill(qRgba(9, 9, 9, 255));
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        sheet.save(&buffer, "PNG");
        QByteArray json = minimalJson(1, 32);
        json.replace(R"("opacity":100})", R"("opacity":100,"tilemap":{"columns":2,"rows":1,"cells":[99,"x"]}})");
        json.replace(R"("cels":[])",
                     R"("cels":[],"tileset":{"tileWidth":16,"tileHeight":16,"count":2,"file":"tileset.png",)"
                     R"("terrains":[{"name":"A","color":"#00ff00ff","tiles":[5,0,0,1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,7]},)"
                     R"(3,{"name":"","tiles":"lixo"}]})");
        writeBytes(path, makeZip({{"project.json", json}, {"tileset.png", png}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(int(loaded->tileset().tiles.size()), 2);
        QVERIFY(loaded->layer(0).isTilemap());
        QCOMPARE(loaded->layer(0).tilemap->cells, (std::vector<int>{-1, -1}));
        QCOMPARE(int(loaded->tileset().terrains.size()), 2);
        const TerrainInfo& a = loaded->tileset().terrains[0];
        QCOMPARE(a.tiles[0], -1); // máscara 0 nunca tem peça
        QCOMPARE(a.tiles[1], 0);
        QCOMPARE(a.tiles[2], -1); // repetida
        QCOMPARE(a.tiles[3], 1);
        QCOMPARE(a.tiles[15], -1); // fora do intervalo
        QCOMPARE(loaded->tileset().terrains[1].name, QStringLiteral("Terreno 2"));

        // Tamanho de peça inválido: sem tileset e a camada vira comum.
        QByteArray zero = json;
        zero.replace(R"("tileWidth":16)", R"("tileWidth":0)");
        writeBytes(path, makeZip({{"project.json", zero}, {"tileset.png", png}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(!loaded->tileset().hasTileSize());
        QVERIFY(!loaded->layer(0).isTilemap());

        // Folha que falta: arquivo corrompido.
        writeBytes(path, makeZip({{"project.json", json}}));
        QVERIFY(!loadPxa(path, &error));
        QCOMPARE(error, kCorrupt);
    }

    void hugeTilesetRefused()
    {
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])",
                     R"("cels":[],"tileset":{"tileWidth":256,"tileHeight":256,"count":1024,"file":"tileset.png"})");
        writeBytes(path, makeZip({{"project.json", json}}));
        QString error;
        bool tooLarge = false;
        QVERIFY(!loadPxa(path, &error, qint64(1) << 24, &tooLarge));
        QVERIFY(tooLarge);
    }

    void animatedTilesetRoundTrip()
    {
        auto tile = [](QRgb c) {
            QImage t(16, 16, QImage::Format_ARGB32);
            t.fill(Qt::transparent);
            t.setPixel(3, 5, c);
            return t;
        };
        auto s = Sprite::create(32, 16);
        Tileset& ts = s->tileset();
        ts.tileSize = QSize(16, 16);
        ts.tiles = {tile(qRgb(255, 0, 0)), tile(qRgb(0, 200, 0))};
        ts.extraFrames = {{tile(qRgb(0, 0, 255)), tile(qRgb(255, 255, 0))}, {}};
        auto layers = s->layersSnapshot();
        TilemapGrid g;
        g.columns = 2;
        g.rows = 1;
        g.cells = {0, 1};
        layers[0].info.tilemap = g;
        s->restoreLayers(layers);
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        const Tileset& rt = r->tileset();
        QCOMPARE(tileFrameCount(rt, 0), 3);
        QCOMPARE(tileFrameCount(rt, 1), 1);
        QCOMPARE(rt.tiles[0], ts.tiles[0]);
        QCOMPARE(rt.tiles[1], ts.tiles[1]);
        QCOMPARE(rt.extraFrames[0][0], ts.extraFrames[0][0]);
        QCOMPARE(rt.extraFrames[0][1], ts.extraFrames[0][1]);
        bool sheet = false;
        const QJsonObject jt = projectJson(path, &sheet).value("tileset").toObject();
        QVERIFY(sheet);
        QCOMPARE(jt.value("frames").toArray(), (QJsonArray{3, 1}));
        QCOMPARE(jt.value("framesFile").toString(), QStringLiteral("tileset-frames.png"));
    }

    void staticTilesetWritesNoFrames()
    {
        auto s = Sprite::create(16, 16);
        s->tileset().tileSize = QSize(16, 16);
        QImage t(16, 16, QImage::Format_ARGB32);
        t.fill(qRgb(9, 9, 9));
        s->tileset().tiles = {t};
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        bool sheet = true;
        const QJsonObject jt = projectJson(path, &sheet).value("tileset").toObject();
        QVERIFY(!sheet);
        QVERIFY(!jt.contains("frames"));
        QVERIFY(!jt.contains("framesFile"));
        QCOMPARE(jt.value("count").toInt(), 1);
    }

    void missingFramesSheetKeepsStill()
    {
        const QByteArray tiles = solidPng(QSize(16 * 16, 16), qRgb(9, 9, 9));
        const QByteArray json = framesJson(R"(,"frames":[3,1],"framesFile":"tileset-frames.png")");
        QString error;
        writeBytes(path, makeZip({{"project.json", json}, {"tileset.png", tiles}}));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(int(loaded->tileset().tiles.size()), 2);
        QCOMPARE(tileFrameCount(loaded->tileset(), 0), 1);
        QVERIFY(loaded->tileset().extraFrames.empty());
        // Folha de tamanho errado (2 linhas para 2 quadros extras): também parada.
        writeBytes(path, makeZip({{"project.json", json}, {"tileset.png", tiles},
                                  {"tileset-frames.png", solidPng(QSize(16 * 16, 32), qRgb(1, 2, 3))}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(tileFrameCount(loaded->tileset(), 0), 1);
        // Folha certa: anima.
        writeBytes(path, makeZip({{"project.json", json}, {"tileset.png", tiles},
                                  {"tileset-frames.png", solidPng(QSize(16 * 16, 16), qRgb(1, 2, 3))}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(tileFrameCount(loaded->tileset(), 0), 3);
        QCOMPARE(loaded->tileset().extraFrames[0][1].pixel(0, 0), qRgb(1, 2, 3));
    }

    void frameCountsClamped()
    {
        const QByteArray tiles = solidPng(QSize(16 * 16, 16), qRgb(9, 9, 9));
        const QByteArray oneRow = solidPng(QSize(16 * 16, 16), qRgb(1, 2, 3));
        QString error;
        // [40, 0] → 16 e 1: 15 quadros extras, uma linha.
        writeBytes(path, makeZip({{"project.json", framesJson(R"(,"frames":[40,0])")}, {"tileset.png", tiles},
                                  {"tileset-frames.png", oneRow}}));
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(tileFrameCount(loaded->tileset(), 0), kMaxTileFrames);
        QCOMPARE(tileFrameCount(loaded->tileset(), 1), 1);
        // Lista curta: a peça que falta fica parada.
        writeBytes(path, makeZip({{"project.json", framesJson(R"(,"frames":[2])")}, {"tileset.png", tiles},
                                  {"tileset-frames.png", oneRow}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(tileFrameCount(loaded->tileset(), 0), 2);
        QCOMPARE(tileFrameCount(loaded->tileset(), 1), 1);
        // [40, 5] → 19 extras (duas linhas): a folha de uma linha não bate, tudo parado.
        writeBytes(path, makeZip({{"project.json", framesJson(R"(,"frames":[40,5])")}, {"tileset.png", tiles},
                                  {"tileset-frames.png", oneRow}}));
        loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(loaded->tileset().extraFrames.empty());
        // Os quadros contam no limite de pixels: 2 peças cabem, 15 quadros extras não.
        writeBytes(path, makeZip({{"project.json", framesJson(R"(,"frames":[40,0])")}, {"tileset.png", tiles},
                                  {"tileset-frames.png", oneRow}}));
        bool tooLarge = false;
        QVERIFY(!loadPxa(path, &error, 1000, &tooLarge));
        QVERIFY(tooLarge);
    }

    void linksRoundTrip()
    {
        const QRgb R = qRgba(255, 0, 0, 255);
        auto s = Sprite::create(4, 4);
        s->addFrame();
        s->addFrame();
        s->addLayer(QStringLiteral("B"));
        auto layers = s->layersSnapshot();
        layers[0].links = {0, 1, 1};
        s->restoreLayers(layers);
        s->ensureCel(0, 1).setPixel(1, 1, R);
        s->ensureCel(1, 0).setPixel(0, 0, R);
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QVERIFY(r->sameCel(0, 1, 2));
        QVERIFY(!r->sameCel(0, 0, 1));
        QVERIFY(!r->sameCel(1, 0, 1));
        QCOMPARE(r->cel(0, 2).pixel(1, 1), R);
        r->ensureCel(0, 2).setPixel(2, 2, R);
        QCOMPARE(r->cel(0, 1).pixel(2, 2), R);

        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        QVERIFY(mz_zip_reader_locate_file(&zip, "cels/0_2.png", nullptr, 0) >= 0); // um PNG por cel, como antes
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        const QJsonArray jl = o.value("layers").toArray();
        QCOMPARE(jl.at(0).toObject().value("links").toArray(), (QJsonArray{0, 1, 1}));
        QVERIFY(!jl.at(1).toObject().contains("links"));
    }

    void blendRoundTrip()
    {
        auto s = Sprite::create(4, 4);
        s->addLayer(QStringLiteral("Sombra"));
        s->layer(1).blend = BlendMode::Multiply;
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QCOMPARE(r->layer(0).blend, BlendMode::Normal);
        QCOMPARE(r->layer(1).blend, BlendMode::Multiply);
        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        const QJsonArray jl = o.value("layers").toArray();
        QVERIFY(!jl.at(0).toObject().contains("blend"));
        QCOMPARE(jl.at(1).toObject().value("blend").toString(), QStringLiteral("multiply"));
    }

    void unknownBlendIsNormal()
    {
        for (const char* blend : {R"("??")", R"(3)", R"("screen")"}) {
            QByteArray json = minimalJson(1, 4);
            json.replace(R"("opacity":100})", QByteArray(R"("opacity":100,"blend":)") + blend + "}");
            writeBytes(path, makeZip({{"project.json", json}}));
            QString error;
            auto loaded = loadPxa(path, &error);
            QVERIFY2(loaded, qPrintable(error));
            QCOMPARE(loaded->layer(0).blend, QByteArray(blend) == R"("screen")" ? BlendMode::Screen : BlendMode::Normal);
        }
    }

    void groupsRoundTrip()
    {
        auto s = Sprite::create(4, 4);
        s->addLayer(QStringLiteral("Braço"));
        s->addLayer(QStringLiteral("Personagem"));
        s->addLayer(QStringLiteral("Brilho"));
        auto snap = s->layersSnapshot();
        snap[2].info.group = true;
        snap[2].info.groupId = 4;
        snap[2].info.opacityPercent = 70;
        snap[2].info.blend = BlendMode::Screen;
        snap[1].info.groupId = 4;
        snap[0].info.groupId = 4;
        s->restoreLayers(snap);
        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QVERIFY(r->isGroup(2));
        QCOMPARE(r->groupOf(0), 2);
        QCOMPARE(r->groupOf(1), 2);
        QCOMPARE(r->groupOf(3), -1);
        QCOMPARE(r->layer(2).opacityPercent, 70);
        QCOMPARE(r->layer(2).blend, BlendMode::Screen);

        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        const QJsonArray jl = o.value("layers").toArray();
        QCOMPARE(jl.at(2).toObject().value("group").toBool(), true);
        QCOMPARE(jl.at(2).toObject().value("groupId").toInt(), 4);
        QCOMPARE(jl.at(0).toObject().value("groupId").toInt(), 4);
        QVERIFY(!jl.at(0).toObject().contains("group"));
        QVERIFY(!jl.at(3).toObject().contains("groupId"));
        QVERIFY(!jl.at(3).toObject().contains("group"));
    }

    void groupCelsRefused()
    {
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("opacity":100})", R"("opacity":100,"group":true,"groupId":1})");
        json.replace(R"("cels":[])", R"("cels":[{"layer":0,"frame":0,"file":"cels/0_0.png"}])");
        QImage cel(4, 4, QImage::Format_ARGB32);
        cel.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        cel.save(&buffer, "PNG");
        writeBytes(path, makeZip({{"project.json", json}, {"cels/0_0.png", png}}));
        QString error;
        QVERIFY(!loadPxa(path, &error));
        QVERIFY(!error.isEmpty());
    }

    void badLinksOpenUnlinked()
    {
        for (const char* links : {R"([1])", R"([-1,-1])", R"(["a","a"])", R"(7)"}) {
            QByteArray json = minimalJson(1, 4);
            json.replace(R"("frames":[{"duration":100}])", R"("frames":[{"duration":100},{"duration":100}])");
            json.replace(R"("opacity":100})", QByteArray(R"("opacity":100,"links":)") + links + "}");
            writeBytes(path, makeZip({{"project.json", json}}));
            QString error;
            auto loaded = loadPxa(path, &error);
            QVERIFY2(loaded, qPrintable(error));
            QCOMPARE(loaded->frameCount(), 2);
            QVERIFY(!loaded->sameCel(0, 0, 1));
        }
        // Válido sem PNG nenhum: as duas ligadas e vazias.
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("frames":[{"duration":100}])", R"("frames":[{"duration":100},{"duration":100}])");
        json.replace(R"("opacity":100})", R"("opacity":100,"links":[3,3]})");
        writeBytes(path, makeZip({{"project.json", json}}));
        QString error;
        auto loaded = loadPxa(path, &error);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(loaded->sameCel(0, 0, 1));
    }

    void archiveUsesDocumentedLayout()
    {
        auto s = Sprite::create(2, 2);
        s->ensureCel(0, 0).setPixel(0, 0, qRgba(255, 0, 0, 255));
        QString err;
        QVERIFY(savePxa(*s, path, &err));
        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        QVERIFY(mz_zip_reader_locate_file(&zip, "project.json", nullptr, 0) >= 0);
        QVERIFY(mz_zip_reader_locate_file(&zip, "cels/0_0.png", nullptr, 0) >= 0);
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        QCOMPARE(o.value("format").toString(), QStringLiteral("artlab-pxa"));
        QCOMPARE(o.value("version").toInt(), 1);
        QCOMPARE(o.value("palette").toArray().first().toString(), QStringLiteral("#000000ff"));
    }

    void garbageFileFailsCleanly()
    {
        writeBytes(path, "nao sou zip");
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void zipWithoutProjectJsonFails()
    {
        writeBytes(path, makeZip({{"x.txt", "oi"}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void truncatedFileFails()
    {
        auto s = Sprite::create(16, 16);
        s->ensureCel(0, 0).fill(qRgba(9, 9, 9, 255));
        QString err;
        QVERIFY(savePxa(*s, path, &err));
        const QByteArray full = readBytes(path);
        writeBytes(path, full.left(full.size() / 2));
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void newerVersionIsRejected()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(999, 4)}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QVERIFY2(err.contains(QStringLiteral("versão mais nova")), qPrintable(err));
        QVERIFY(err.contains(QStringLiteral("999")));
    }

    void minimalValidJsonLoads()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(1, 4)}}));
        QString err;
        auto s = loadPxa(path, &err);
        QVERIFY2(s, qPrintable(err));
        QCOMPARE(s->size(), QSize(4, 4));
    }

    void invalidDimensionsAreRejected()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(1, 0)}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void celWithWrongSizeIsRejected()
    {
        QImage img(3, 3, QImage::Format_ARGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])", R"("cels":[{"layer":0,"frame":0,"file":"cels/0_0.png"}])");
        writeBytes(path, makeZip({{"project.json", json}, {"cels/0_0.png", png}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void missingFileFails()
    {
        QString err;
        QVERIFY(!loadPxa(dir.filePath(QStringLiteral("nao-existe.pxa")), &err));
        QCOMPARE(err, QStringLiteral("Não foi possível abrir o arquivo."));
    }

    void saveIntoMissingDirFails()
    {
        auto s = Sprite::create(2, 2);
        const QString bad = dir.filePath(QStringLiteral("naoexiste/a.pxa"));
        QString err;
        QVERIFY(!savePxa(*s, bad, &err));
        QCOMPARE(err, QStringLiteral("Não foi possível salvar o arquivo."));
        QVERIFY(!QFile::exists(bad));
    }

    void failedSaveKeepsOldFile()
    {
        auto a = Sprite::create(3, 3);
        a->ensureCel(0, 0).setPixel(1, 1, qRgba(5, 6, 7, 255));
        QString err;
        QVERIFY(savePxa(*a, path, &err));
        const QByteArray before = readBytes(path);
        QVERIFY(!savePxa(*a, dir.path(), &err)); // o caminho é uma pasta
        QCOMPARE(readBytes(path), before);
        auto r = loadPxa(path, &err);
        QVERIFY(r);
        QCOMPARE(r->cel(0, 0).pixel(1, 1), qRgba(5, 6, 7, 255));
    }

    // project.json com `layers` camadas e `frames` quadros (cels opcionais, sem PNG).
    static QByteArray bigJson(int width, int height, int layers, int frames, int cels = 0, int duration = 100,
                              int onionBefore = 1)
    {
        QJsonArray l, f, c;
        for (int i = 0; i < layers; ++i)
            l.append(QJsonObject{{"name", QStringLiteral("C%1").arg(i)}, {"visible", true}, {"locked", false}, {"opacity", 100}});
        for (int i = 0; i < frames; ++i)
            f.append(QJsonObject{{"duration", duration}});
        for (int i = 0; i < cels; ++i)
            c.append(QJsonObject{{"layer", 0}, {"frame", i}, {"file", QStringLiteral("cels/0_%1.png").arg(i)}});
        const QJsonObject root{{"format", "artlab-pxa"}, {"version", 1}, {"width", width}, {"height", height},
                               {"palette", QJsonArray{}}, {"layers", l}, {"frames", f},
                               {"onion", QJsonObject{{"enabled", true}, {"before", onionBefore}, {"after", 1}, {"opacity", 30}}},
                               {"cels", c}};
        return QJsonDocument(root).toJson();
    }

    void tooManyLayersRejected()
    {
        writeBytes(path, makeZip({{"project.json", bigJson(4, 4, 257, 1)}}));
        QString error;
        QVERIFY(!loadPxa(path, &error));
        QCOMPARE(error, QStringLiteral("O projeto passa do limite de 256 camadas e 9999 quadros."));
    }

    void tooManyFramesRejected()
    {
        writeBytes(path, makeZip({{"project.json", bigJson(4, 4, 1, 10000)}}));
        QString error;
        QVERIFY(!loadPxa(path, &error));
        QCOMPARE(error, QStringLiteral("O projeto passa do limite de 256 camadas e 9999 quadros."));
    }

    void hugeCelCountRejected()
    {
        // 65 cels de 2048×2048 passam de 2^28 pixels: recusado antes de procurar os PNGs.
        writeBytes(path, makeZip({{"project.json", bigJson(2048, 2048, 1, 65, 65)}}));
        QString error;
        bool tooLarge = false;
        QVERIFY(!loadPxa(path, &error, Sprite::kMaxProjectPixels, &tooLarge));
        QCOMPARE(error, QStringLiteral("O projeto é grande demais para abrir."));
        QVERIFY(tooLarge);
    }

    void overBudgetReportsTooLarge()
    {
        // Projeto de verdade acima do limite pedido: quem chama pode abrir com um limite maior.
        auto s = Sprite::create(16, 16);
        s->addFrame();
        QImage cel(16, 16, QImage::Format_ARGB32);
        cel.fill(qRgb(1, 2, 3));
        QVERIFY(s->setCel(0, 0, cel));
        QVERIFY(s->setCel(0, 1, cel));
        QString error;
        QVERIFY2(savePxa(*s, path, &error), qPrintable(error));
        bool tooLarge = false;
        QVERIFY(!loadPxa(path, &error, 511, &tooLarge));
        QVERIFY(tooLarge);
        QCOMPARE(error, QStringLiteral("O projeto é grande demais para abrir."));
        tooLarge = true;
        auto loaded = loadPxa(path, &error, 512, &tooLarge);
        QVERIFY2(loaded, qPrintable(error));
        QVERIFY(!tooLarge);
        QCOMPARE(loaded->cel(0, 1).pixel(3, 3), qRgb(1, 2, 3));
        // Outros erros não contam como "grande demais".
        writeBytes(path, QByteArray("lixo"));
        tooLarge = true;
        QVERIFY(!loadPxa(path, &error, 512, &tooLarge));
        QVERIFY(!tooLarge);
    }

    void valuesClampedOnLoad()
    {
        QString error;
        writeBytes(path, makeZip({{"project.json", bigJson(4, 4, 1, 2, 0, 0, 50)}}));
        auto s = loadPxa(path, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frame(0).durationMs, 1);
        QCOMPARE(s->onion().before, 10);
        writeBytes(path, makeZip({{"project.json", bigJson(4, 4, 1, 1, 0, 999999)}}));
        s = loadPxa(path, &error);
        QVERIFY2(s, qPrintable(error));
        QCOMPARE(s->frame(0).durationMs, 60000);
    }

    void largeProjectIsFast()
    {
        auto s = Sprite::create(256, 256);
        for (int l = 1; l < 20; ++l)
            s->addLayer(QStringLiteral("C%1").arg(l));
        for (int f = 1; f < 100; ++f)
            s->addFrame(100);
        for (int l = 0; l < 20; ++l)
            for (int f = 0; f < 100; ++f) {
                QImage& cel = s->ensureCel(l, f);
                const QRgb c = qRgba((l * 13) % 256, (f * 7) % 256, 128, 255);
                for (int y = 40 + l; y < 90 + l; ++y)
                    for (int x = 30 + f % 50; x < 100 + f % 50; ++x)
                        cel.setPixel(x, y, c);
                for (int i = 0; i < 256; ++i)
                    cel.setPixel(i, (i + f) % 256, qRgba(255, 255, 255, 255));
            }
        // Melhor de 3 tentativas: um runner de CI ocupado não reprova o teste por um pico isolado,
        // mas uma regressão real (perder o paralelismo, voltar à compressão lenta) pesa nas três.
        QString error;
        std::unique_ptr<Sprite> back;
        qint64 saveMs = std::numeric_limits<qint64>::max();
        qint64 loadMs = std::numeric_limits<qint64>::max();
        for (int attempt = 0; attempt < 3; ++attempt) {
            QElapsedTimer timer;
            timer.start();
            QVERIFY2(savePxa(*s, path, &error), qPrintable(error));
            saveMs = std::min(saveMs, timer.restart());
            back = loadPxa(path, &error);
            loadMs = std::min(loadMs, timer.elapsed());
            QVERIFY2(back, qPrintable(error));
        }
        qInfo("256x256, 20 camadas, 100 quadros (melhor de 3): salvar %lld ms, abrir %lld ms, %lld KiB", saveMs,
              loadMs, QFileInfo(path).size() / 1024);
        QCOMPARE(back->cel(7, 42), s->cel(7, 42));
        // O tempo só vale com o Qt de release: o do Windows no CI é Debug (libpng e zlib sem otimização).
        if (QLibraryInfo::isDebugBuild())
            QSKIP("Qt compilado em Debug: tempo medido acima só como informação");
        // O workflow de pacotes roda num runner ubuntu-22.04 bem mais lento (~3 s); lá o tempo é só informação
        // e o limite continua valendo no CI normal.
        if (qEnvironmentVariableIsSet("ARTLAB_SKIP_TIMING"))
            QSKIP("ARTLAB_SKIP_TIMING definido: tempo medido acima só como informação");
        QVERIFY(saveMs < 3000);
        QVERIFY(loadMs < 3000);
    }
    void referenceRoundTrip()
    {
        auto sp = Sprite::create(4, 4);
        QImage ref(10, 6, QImage::Format_ARGB32);
        ref.fill(qRgba(10, 200, 30, 255));
        ref.setPixel(1, 1, qRgba(0, 0, 0, 0));
        const int index = sp->addLayer(QStringLiteral("foto"));
        sp->layer(index).referenceImage = ref;
        sp->layer(index).opacityPercent = 60;
        sp->layer(index).visible = false;
        QString err;
        QVERIFY2(savePxa(*sp, path, &err), qPrintable(err));
        auto back = loadPxa(path, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(back->layerCount(), 2);
        QVERIFY(!back->layer(0).isReference());
        QVERIFY(back->layer(1).isReference());
        QCOMPARE(back->layer(1).referenceImage, ref);
        QCOMPARE(back->layer(1).name, QStringLiteral("foto"));
        QCOMPARE(back->layer(1).opacityPercent, 60);
        QVERIFY(!back->layer(1).visible);
        QVERIFY(back->cel(1, 0).isNull());
    }

    void referenceTooLargeFails()
    {
        QImage img(4097, 1, QImage::Format_ARGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("opacity":100})", R"("opacity":100,"reference":"refs/0.png"})");
        writeBytes(path, makeZip({{"project.json", json}, {"refs/0.png", png}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QVERIFY(!err.isEmpty());
    }
};

QTEST_MAIN(TstPxa)
#include "tst_pxa.moc"
