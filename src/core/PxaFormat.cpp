#include "PxaFormat.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <miniz.h>

#include <algorithm>
#include <optional>
#include <cstring>
#include <set>
#include <atomic>
#include <thread>
#include <vector>

#include "FileIO.h"
#include "FrameOps.h"
#include "PaletteOps.h"
#include "Reference.h"
#include "Sprite.h"

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("PxaFormat", text);
}

QString openError() { return tr("Não foi possível abrir o arquivo."); }
QString corruptError() { return tr("O arquivo está corrompido ou não é um projeto do ArtLab."); }
QString saveError() { return tr("Não foi possível salvar o arquivo."); }

void setError(QString* error, const QString& message)
{
    if (error)
        *error = message;
}

QString celPath(int layer, int frame)
{
    return QStringLiteral("cels/%1_%2.png").arg(layer).arg(frame);
}

QString referencePath(int layer)
{
    return QStringLiteral("refs/%1.png").arg(layer);
}

QString colorToHex(QRgb c)
{
    return QStringLiteral("#%1%2%3%4")
        .arg(qRed(c), 2, 16, QLatin1Char('0'))
        .arg(qGreen(c), 2, 16, QLatin1Char('0'))
        .arg(qBlue(c), 2, 16, QLatin1Char('0'))
        .arg(qAlpha(c), 2, 16, QLatin1Char('0'));
}

bool hexToColor(const QString& hex, QRgb* out)
{
    if (hex.size() != 9 || !hex.startsWith(QLatin1Char('#')))
        return false;
    bool ok = false;
    const uint v = hex.mid(1).toUInt(&ok, 16);
    if (!ok)
        return false;
    *out = qRgba(int((v >> 24) & 0xff), int((v >> 16) & 0xff), int((v >> 8) & 0xff), int(v & 0xff));
    return true;
}

QJsonObject rectToJson(const QRect& r)
{
    return QJsonObject{{"x", r.x()}, {"y", r.y()}, {"w", r.width()}, {"h", r.height()}};
}

// Inteiro pequeno (nada de contas que estourem com ele); nullopt se faltar ou não for número.
std::optional<int> smallInt(const QJsonValue& value)
{
    constexpr int kLimit = 1 << 16;
    if (!value.isDouble())
        return std::nullopt;
    const int v = value.toInt(kLimit + 1);
    if (v < -kLimit || v > kLimit)
        return std::nullopt;
    return v;
}

std::optional<QRect> jsonToRect(const QJsonObject& o)
{
    const auto x = smallInt(o.value("x"));
    const auto y = smallInt(o.value("y"));
    const auto w = smallInt(o.value("w"));
    const auto h = smallInt(o.value("h"));
    if (!x || !y || !w || !h)
        return std::nullopt;
    return QRect(*x, *y, *w, *h);
}

std::optional<QPoint> jsonToPoint(const QJsonObject& o)
{
    const auto x = smallInt(o.value("x"));
    const auto y = smallInt(o.value("y"));
    if (!x || !y)
        return std::nullopt;
    return QPoint(*x, *y);
}

QJsonArray slicesToJson(const std::vector<SpriteSlice>& slices)
{
    QJsonArray out;
    for (const SpriteSlice& slice : slices) {
        QJsonObject o = rectToJson(slice.bounds);
        o.insert("name", slice.name);
        o.insert("color", colorToHex(slice.color));
        if (slice.center)
            o.insert("center", rectToJson(*slice.center));
        if (slice.pivot)
            o.insert("pivot", QJsonObject{{"x", slice.pivot->x()}, {"y", slice.pivot->y()}});
        out.append(o);
    }
    return out;
}

// Uma slice inválida (sem retângulo, fora do sprite, não-objeto) é ignorada sozinha; as válidas passam por
// clampSlice. Nome vazio vira "Slice N"; depois de kMaxSlices, o resto é ignorado.
void readSlices(const QJsonArray& list, Sprite& sprite)
{
    std::vector<SpriteSlice>& slices = sprite.slices();
    for (const QJsonValue& v : list) {
        if (int(slices.size()) >= kMaxSlices)
            break;
        if (!v.isObject())
            continue;
        const QJsonObject o = v.toObject();
        const std::optional<QRect> bounds = jsonToRect(o);
        if (!bounds)
            continue;
        SpriteSlice slice;
        slice.name = o.value("name").toString();
        slice.bounds = *bounds;
        QRgb color = 0;
        if (hexToColor(o.value("color").toString(), &color))
            slice.color = color;
        slice.center = jsonToRect(o.value("center").toObject());
        slice.pivot = jsonToPoint(o.value("pivot").toObject());
        std::optional<SpriteSlice> clean = clampSlice(std::move(slice), sprite.size());
        if (!clean)
            continue;
        if (clean->name.trimmed().isEmpty())
            clean->name = tr("Slice %1").arg(slices.size() + 1);
        slices.push_back(std::move(*clean));
    }
}

QJsonArray variantsToJson(const std::vector<PaletteVariant>& variants)
{
    QJsonArray out;
    for (const PaletteVariant& variant : variants) {
        QJsonArray swaps;
        for (const ColorSwap& swap : variant.swaps)
            swaps.append(QJsonObject{{"from", colorToHex(swap.from)}, {"to", colorToHex(swap.to)}});
        out.append(QJsonObject{{"name", variant.name}, {"swaps", swaps}});
    }
    return out;
}

// Não-objeto é ignorado; uma troca inválida (não-objeto, cor ruim) some sozinha e a variação fica. Nome vazio
// vira "Variação N"; depois de kMaxPaletteVariants, o resto é ignorado.
void readVariants(const QJsonArray& list, Sprite& sprite)
{
    std::vector<PaletteVariant>& variants = sprite.paletteVariants();
    for (const QJsonValue& v : list) {
        if (int(variants.size()) >= kMaxPaletteVariants)
            break;
        if (!v.isObject())
            continue;
        const QJsonObject o = v.toObject();
        PaletteVariant variant;
        variant.name = o.value("name").toString();
        for (const QJsonValue& s : o.value("swaps").toArray()) {
            const QJsonObject swap = s.toObject();
            ColorSwap clean;
            if (hexToColor(swap.value("from").toString(), &clean.from)
                && hexToColor(swap.value("to").toString(), &clean.to))
                variant.swaps.push_back(clean);
        }
        variant = cleanVariant(std::move(variant));
        if (variant.name.trimmed().isEmpty())
            variant.name = tr("Variação %1").arg(variants.size() + 1);
        variants.push_back(std::move(variant));
    }
}

const QString kTilesetFile = QStringLiteral("tileset.png");
const QString kSkeletonPartsFile = QStringLiteral("skeleton-parts.png");
const QString kTilesetFramesFile = QStringLiteral("tileset-frames.png");

QJsonObject tilesetToJson(const Tileset& ts)
{
    QJsonArray terrains;
    for (const TerrainInfo& t : ts.terrains) {
        QJsonArray tiles;
        for (int tile : t.tiles)
            tiles.append(tile);
        terrains.append(QJsonObject{{"name", t.name}, {"color", colorToHex(t.color)}, {"tiles", tiles}});
    }
    QJsonObject out{{"tileWidth", ts.tileSize.width()},
                    {"tileHeight", ts.tileSize.height()},
                    {"count", int(ts.tiles.size())},
                    {"terrains", terrains}};
    if (!ts.tiles.empty())
        out.insert("file", kTilesetFile);
    if (!ts.extraFrames.empty()) {
        // Só com alguma peça animada: quadros de cada peça e a folha com os quadros 1…N−1 de todas, em ordem.
        QJsonArray frames;
        for (int i = 0; i < int(ts.tiles.size()); ++i)
            frames.append(tileFrameCount(ts, i));
        out.insert("frames", frames);
        out.insert("framesFile", kTilesetFramesFile);
    }
    return out;
}

// As imagens numa folha de kTilesetSheetColumns colunas (sempre), na ordem; o resto da última linha fica transparente.
QImage tileSheet(const std::vector<const QImage*>& images, QSize tile)
{
    const int count = int(images.size());
    const int rows = (count + kTilesetSheetColumns - 1) / kTilesetSheetColumns;
    QImage sheet(kTilesetSheetColumns * tile.width(), rows * tile.height(), QImage::Format_ARGB32);
    sheet.fill(Qt::transparent);
    for (int i = 0; i < count; ++i) {
        const QPoint at((i % kTilesetSheetColumns) * tile.width(), (i / kTilesetSheetColumns) * tile.height());
        for (int y = 0; y < tile.height(); ++y)
            std::memcpy(sheet.scanLine(at.y() + y) + at.x() * 4, images[size_t(i)]->constScanLine(y),
                        size_t(tile.width()) * 4);
    }
    return sheet;
}

QImage tilesetSheet(const Tileset& ts)
{
    std::vector<const QImage*> images;
    for (const QImage& tile : ts.tiles)
        images.push_back(&tile);
    return tileSheet(images, ts.tileSize);
}

// Os quadros extras de todas as peças (peça 0 quadros 1…, peça 1…); vazio sem peça animada.
std::vector<const QImage*> extraFrameList(const Tileset& ts)
{
    std::vector<const QImage*> images;
    for (const auto& frames : ts.extraFrames)
        for (const QImage& frame : frames)
            images.push_back(&frame);
    return images;
}

// Recorta `count` peças de uma folha de kTilesetSheetColumns colunas.
std::vector<QImage> sliceSheet(const QImage& sheet, QSize tile, int count)
{
    std::vector<QImage> out;
    for (int i = 0; i < count; ++i)
        out.push_back(sheet.copy(QRect(QPoint((i % kTilesetSheetColumns) * tile.width(),
                                              (i / kTilesetSheetColumns) * tile.height()), tile)));
    return out;
}

// Terrenos: não-objeto é ignorado; encaixe fora das peças, repetido (em qualquer terreno) ou na máscara 0 vira −1;
// nome vazio vira "Terreno N"; depois de kMaxTerrains, o resto é ignorado.
void readTerrains(const QJsonArray& list, Tileset& ts)
{
    std::set<int> used;
    for (const QJsonValue& v : list) {
        if (int(ts.terrains.size()) >= kMaxTerrains)
            break;
        if (!v.isObject())
            continue;
        const QJsonObject o = v.toObject();
        TerrainInfo terrain;
        terrain.name = o.value("name").toString().trimmed();
        if (terrain.name.isEmpty())
            terrain.name = tr("Terreno %1").arg(ts.terrains.size() + 1);
        QRgb color = 0;
        if (hexToColor(o.value("color").toString(), &color))
            terrain.color = color;
        const QJsonArray tiles = o.value("tiles").toArray();
        for (int mask = 1; mask < 16 && mask < tiles.size(); ++mask) {
            const int tile = tiles.at(mask).toInt(-1);
            if (tile < 0 || tile >= int(ts.tiles.size()) || !used.insert(tile).second)
                continue;
            terrain.tiles[size_t(mask)] = tile;
        }
        ts.terrains.push_back(terrain);
    }
}

std::optional<TilemapGrid> readTilemap(const QJsonObject& o)
{
    constexpr int kMaxGridSide = 4096; // a grade é refeita do tamanho do sprite; isto só limita a leitura
    TilemapGrid g;
    g.columns = std::clamp(o.value("columns").toInt(0), 0, kMaxGridSide);
    g.rows = std::clamp(o.value("rows").toInt(0), 0, kMaxGridSide);
    const QJsonArray cells = o.value("cells").toArray();
    const qsizetype n = std::min<qsizetype>(cells.size(), qsizetype(g.columns) * g.rows);
    g.cells.assign(size_t(g.columns) * size_t(g.rows), -1);
    for (qsizetype i = 0; i < n; ++i)
        g.cells[size_t(i)] = cells.at(i).toInt(-1);
    return g;
}

// Roda body(i) para i em [0, n) em várias threads (QImage e os codecs PNG do Qt são reentrantes).
template <class F>
void parallelFor(int n, F body)
{
    const int threads = std::clamp(int(std::thread::hardware_concurrency()), 1, 8);
    if (n < 16 || threads == 1) {
        for (int i = 0; i < n; ++i)
            body(i);
        return;
    }
    std::atomic<int> next{0};
    auto worker = [&] {
        for (int i = next++; i < n; i = next++)
            body(i);
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < std::min(threads, n); ++t)
        pool.emplace_back(worker);
    worker();
    for (std::thread& t : pool)
        t.join();
}

QByteArray encodePng(const QImage& image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "png");
    writer.setCompression(23); // zlib rápido: pixel art comprime bem mesmo assim
    if (!writer.write(image))
        return {};
    return bytes;
}

QJsonObject projectJson(const Sprite& s)
{
    QJsonArray palette;
    for (QRgb c : s.palette().colors())
        palette.append(colorToHex(c));

    const std::vector<LayerData> snapshot = s.layersSnapshot(); // só para os grupos de cels ligadas
    QJsonArray layers;
    for (int l = 0; l < s.layerCount(); ++l) {
        const LayerInfo& info = s.layer(l);
        QJsonObject layer{{"name", info.name},
                          {"visible", info.visible},
                          {"locked", info.locked},
                          {"opacity", info.opacityPercent}};
        if (info.isReference())
            layer.insert("reference", referencePath(l));
        if (info.blend != BlendMode::Normal)
            layer.insert("blend", blendKey(info.blend));
        if (info.group)
            layer.insert("group", true);
        if (info.groupId > 0)
            layer.insert("groupId", info.groupId);
        if (info.isTilemap()) {
            // A imagem sai da grade: as cels e as ligações dela não são gravadas.
            const TilemapGrid& g = *info.tilemap;
            QJsonArray cells;
            for (int c : g.cells)
                cells.append(c);
            layer.insert("tilemap", QJsonObject{{"columns", g.columns}, {"rows", g.rows}, {"cells", cells}});
        } else if (!snapshot[size_t(l)].links.empty()) {
            // Cada cel continua com o próprio PNG (versões antigas abrem); "links" só diz quais são a mesma.
            QJsonArray links;
            for (int id : snapshot[size_t(l)].links)
                links.append(id);
            layer.insert("links", links);
        }
        layers.append(layer);
    }

    QJsonArray frames;
    for (int f = 0; f < s.frameCount(); ++f)
        frames.append(QJsonObject{{"duration", s.frame(f).durationMs}});

    QJsonArray cels;
    for (int l = 0; l < s.layerCount(); ++l)
        for (int f = 0; f < s.frameCount(); ++f)
            if (!s.cel(l, f).isNull() && !s.layer(l).isTilemap())
                cels.append(QJsonObject{{"layer", l}, {"frame", f}, {"file", celPath(l, f)}});

    QJsonArray tags;
    for (const FrameTag& t : s.tags())
        tags.append(QJsonObject{{"name", t.name},
                                {"from", t.from},
                                {"to", t.to},
                                {"color", colorToHex(t.color)},
                                {"direction", tagDirectionKey(t.direction)}});

    const OnionSettings& o = s.onion();
    QJsonObject root{{"format", "artlab-pxa"},
                       {"version", kPxaVersion},
                       {"width", s.width()},
                       {"height", s.height()},
                       {"palette", palette},
                       {"layers", layers},
                       {"frames", frames},
                       {"onion", QJsonObject{{"enabled", o.enabled},
                                             {"before", o.before},
                                             {"after", o.after},
                                             {"opacity", o.opacityPercent}}},
                       {"tags", tags},
                       {"slices", slicesToJson(s.slices())},
                       {"paletteVariants", variantsToJson(s.paletteVariants())},
                       {"paletteLinked", s.paletteLinked()},
                       {"cels", cels}};
    if (s.tileset().hasTileSize())
        root.insert("tileset", tilesetToJson(s.tileset()));
    if (s.skeleton())
        root.insert("skeleton", skeletonToJson(*s.skeleton()));
    return root;
}

// Fecha o leitor/escritor do miniz ao sair do escopo.
struct ZipGuard
{
    mz_zip_archive* zip;
    ~ZipGuard() { mz_zip_end(zip); }
};

bool extract(mz_zip_archive* zip, const QString& name, QByteArray* out)
{
    size_t size = 0;
    void* data = mz_zip_reader_extract_file_to_heap(zip, name.toUtf8().constData(), &size, 0);
    if (!data)
        return false;
    *out = QByteArray(static_cast<const char*>(data), qsizetype(size));
    mz_free(data);
    return true;
}

// A folha PNG com `count` peças, ou imagem nula se faltar, não for PNG ou o tamanho não bater.
QImage readSheet(mz_zip_archive* zip, const QString& name, QSize tile, int count)
{
    QByteArray png;
    if (!extract(zip, name, &png))
        return {};
    QBuffer buffer(&png);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "PNG");
    const int rows = (count + kTilesetSheetColumns - 1) / kTilesetSheetColumns;
    if (reader.size() != QSize(kTilesetSheetColumns * tile.width(), rows * tile.height()))
        return {};
    return reader.read().convertToFormat(QImage::Format_ARGB32);
}

// Partes pintadas do esqueleto (Grayscale8 do tamanho do sprite), ou nula se faltar ou não servir.
QImage readSkeletonParts(mz_zip_archive* zip, QSize spriteSize)
{
    QByteArray png;
    if (!extract(zip, kSkeletonPartsFile, &png))
        return {};
    QBuffer buffer(&png);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "PNG");
    if (reader.size() != spriteSize)
        return {};
    const QImage img = reader.read();
    if (img.isNull())
        return {};
    return img.convertToFormat(QImage::Format_Grayscale8);
}

} // namespace

bool savePxa(const Sprite& sprite, const QString& path, QString* error)
{
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) {
        setError(error, saveError());
        return false;
    }
    ZipGuard guard{&zip};

    const QByteArray json = QJsonDocument(projectJson(sprite)).toJson(QJsonDocument::Indented);
    bool ok = mz_zip_writer_add_mem(&zip, "project.json", json.constData(), size_t(json.size()), MZ_BEST_SPEED);
    // As cels são codificadas em paralelo e entram no zip na ordem de sempre.
    std::vector<std::pair<int, int>> cels;
    for (int l = 0; l < sprite.layerCount(); ++l)
        for (int f = 0; f < sprite.frameCount(); ++f)
            if (!sprite.cel(l, f).isNull() && !sprite.layer(l).isTilemap())
                cels.emplace_back(l, f);
    std::vector<QByteArray> pngs(cels.size());
    parallelFor(int(cels.size()), [&](int i) {
        pngs[size_t(i)] = encodePng(sprite.cel(cels[size_t(i)].first, cels[size_t(i)].second));
    });
    for (size_t i = 0; ok && i < cels.size(); ++i) {
        const QByteArray& png = pngs[i];
        ok = !png.isEmpty()
             && mz_zip_writer_add_mem(&zip, celPath(cels[i].first, cels[i].second).toUtf8().constData(),
                                      png.constData(), size_t(png.size()), MZ_NO_COMPRESSION);
    }
    for (int l = 0; ok && l < sprite.layerCount(); ++l) {
        if (!sprite.layer(l).isReference())
            continue;
        const QByteArray png = encodePng(sprite.layer(l).referenceImage);
        ok = !png.isEmpty()
             && mz_zip_writer_add_mem(&zip, referencePath(l).toUtf8().constData(), png.constData(),
                                      size_t(png.size()), MZ_NO_COMPRESSION);
    }
    if (ok && sprite.tileset().hasTileSize() && !sprite.tileset().tiles.empty()) {
        const QByteArray png = encodePng(tilesetSheet(sprite.tileset()));
        ok = !png.isEmpty()
             && mz_zip_writer_add_mem(&zip, kTilesetFile.toUtf8().constData(), png.constData(), size_t(png.size()),
                                      MZ_NO_COMPRESSION);
        const std::vector<const QImage*> frames = extraFrameList(sprite.tileset());
        if (ok && !frames.empty()) {
            const QByteArray sheet = encodePng(tileSheet(frames, sprite.tileset().tileSize));
            ok = !sheet.isEmpty()
                 && mz_zip_writer_add_mem(&zip, kTilesetFramesFile.toUtf8().constData(), sheet.constData(),
                                          size_t(sheet.size()), MZ_NO_COMPRESSION);
        }
    }
    if (ok && sprite.skeleton() && !sprite.skeleton()->manualParts.isNull()) {
        const QByteArray png = encodePng(sprite.skeleton()->manualParts);
        ok = !png.isEmpty()
             && mz_zip_writer_add_mem(&zip, kSkeletonPartsFile.toUtf8().constData(), png.constData(),
                                      size_t(png.size()), MZ_BEST_SPEED);
    }
    void* buffer = nullptr;
    size_t size = 0;
    ok = ok && mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size);
    if (!ok) {
        setError(error, saveError());
        return false;
    }
    // finalize_heap_archive passa o buffer para quem chama: libere com mz_free.
    const QByteArray bytes(static_cast<const char*>(buffer), qsizetype(size));
    mz_free(buffer);

    if (!writeFileBytes(path, bytes)) {
        setError(error, saveError());
        return false;
    }
    return true;
}

std::unique_ptr<Sprite> loadPxa(const QString& path, QString* error, qint64 pixelBudget, bool* tooLarge)
{
    if (tooLarge)
        *tooLarge = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, openError());
        return nullptr;
    }
    const QByteArray bytes = file.readAll();

    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0)) {
        setError(error, corruptError());
        return nullptr;
    }
    ZipGuard guard{&zip};

    auto fail = [&]() -> std::unique_ptr<Sprite> {
        setError(error, corruptError());
        return nullptr;
    };

    QByteArray jsonBytes;
    if (!extract(&zip, QStringLiteral("project.json"), &jsonBytes))
        return fail();
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return fail();
    const QJsonObject root = doc.object();

    if (root.value("format").toString() != QLatin1String("artlab-pxa"))
        return fail();
    const int version = root.value("version").toInt(0);
    if (version > kPxaVersion) {
        setError(error, tr("Este arquivo foi criado por uma versão mais nova do ArtLab (formato %1).").arg(version));
        return nullptr;
    }
    if (version < 1)
        return fail();

    auto sprite = Sprite::create(root.value("width").toInt(0), root.value("height").toInt(0));
    if (!sprite)
        return fail();

    const QJsonArray layers = root.value("layers").toArray();
    const QJsonArray frames = root.value("frames").toArray();
    if (layers.isEmpty() || frames.isEmpty())
        return fail();
    if (layers.size() > Sprite::kMaxLayers || frames.size() > Sprite::kMaxFrames) {
        setError(error, tr("O projeto passa do limite de %1 camadas e %2 quadros.")
                            .arg(Sprite::kMaxLayers)
                            .arg(Sprite::kMaxFrames));
        return nullptr;
    }
    // Checado antes de decodificar qualquer PNG: um arquivo pequeno não pode pedir memória demais.
    const QJsonArray celList = root.value("cels").toArray();
    qint64 pixelsUsed = qint64(celList.size()) * sprite->width() * sprite->height();
    if (pixelsUsed > pixelBudget) {
        if (tooLarge)
            *tooLarge = true;
        setError(error, tr("O projeto é grande demais para abrir."));
        return nullptr;
    }
    for (int i = 0; i < layers.size(); ++i) {
        const QJsonObject o = layers.at(i).toObject();
        const int index = i == 0 ? 0 : sprite->addLayer(QString());
        LayerInfo& info = sprite->layer(index);
        info.name = o.value("name").toString();
        info.visible = o.value("visible").toBool(true);
        info.locked = o.value("locked").toBool(false);
        info.opacityPercent = qBound(0, o.value("opacity").toInt(100), 100);
        info.blend = blendFromKey(o.value("blend").toString());
        info.group = o.value("group").toBool(false);
        info.groupId = o.value("groupId").toInt(0);
        if (o.value("tilemap").isObject() && !info.group && !o.contains("reference"))
            info.tilemap = readTilemap(o.value("tilemap").toObject()); // acertada ao restaurar, com o tileset
        if (o.contains("reference")) {
            // O tamanho vem do cabeçalho do PNG, antes de decodificar; conta no mesmo limite de memória das cels.
            QByteArray png;
            if (!extract(&zip, o.value("reference").toString(), &png))
                return fail();
            QBuffer buffer(&png);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer, "PNG");
            const QSize size = reader.size();
            if (!size.isValid() || size.width() > kMaxReferenceSide || size.height() > kMaxReferenceSide)
                return fail();
            pixelsUsed += qint64(size.width()) * size.height();
            if (pixelsUsed > pixelBudget) {
                if (tooLarge)
                    *tooLarge = true;
                setError(error, tr("O projeto é grande demais para abrir."));
                return nullptr;
            }
            const QImage image = reader.read();
            if (image.isNull())
                return fail();
            info.referenceImage = image.convertToFormat(QImage::Format_ARGB32);
        }
    }
    for (int i = 0; i < frames.size(); ++i) {
        const int duration = qBound(kMinFrameMs, frames.at(i).toObject().value("duration").toInt(100), kMaxFrameMs);
        if (i == 0)
            sprite->frame(0).durationMs = duration;
        else
            sprite->addFrame(duration);
    }

    QList<QRgb> colors;
    const QJsonArray paletteList = root.value("palette").toArray();
    if (paletteList.size() > kMaxPaletteColors)
        return fail();
    for (const QJsonValue& v : paletteList) {
        QRgb c = 0;
        if (!hexToColor(v.toString(), &c))
            return fail();
        colors.append(c);
    }
    sprite->palette().setColors(colors);

    if (root.contains("onion")) {
        const QJsonObject o = root.value("onion").toObject();
        OnionSettings& onion = sprite->onion();
        onion.enabled = o.value("enabled").toBool(true);
        onion.before = qBound(0, o.value("before").toInt(1), 10);
        onion.after = qBound(0, o.value("after").toInt(1), 10);
        onion.opacityPercent = qBound(0, o.value("opacity").toInt(30), 100);
    }

    // Tags: uma tag inválida (faixa fora dos quadros ou sobreposta a outra) é ignorada sozinha.
    for (const QJsonValue& v : root.value("tags").toArray()) {
        const QJsonObject o = v.toObject();
        FrameTag tag;
        tag.name = o.value("name").toString();
        tag.from = o.value("from").toInt(-1);
        tag.to = o.value("to").toInt(-1);
        QRgb color = 0;
        if (hexToColor(o.value("color").toString(), &color))
            tag.color = color;
        tag.direction = tagDirectionFromKey(o.value("direction").toString()).value_or(TagDirection::Forward);
        std::vector<FrameTag>& tags = sprite->tags();
        if (tag.from < 0 || tag.to < tag.from || tag.to >= sprite->frameCount()
            || overlappingTag(tags, tag.from, tag.to) >= 0)
            continue;
        tags.push_back(tag);
    }
    std::stable_sort(sprite->tags().begin(), sprite->tags().end(),
                     [](const FrameTag& a, const FrameTag& b) { return a.from < b.from; });

    readSlices(root.value("slices").toArray(), *sprite);
    readVariants(root.value("paletteVariants").toArray(), *sprite);
    sprite->setPaletteLinked(root.value("paletteLinked").toBool(false));

    // Esqueleto do Estúdio: inválido é ignorado; partes pintadas de outro tamanho ficam de fora.
    if (root.value("skeleton").isObject()) {
        sprite->skeleton() = skeletonFromJson(root.value("skeleton").toObject(), sprite->size(), sprite->frameCount());
        if (sprite->skeleton())
            sprite->skeleton()->manualParts = readSkeletonParts(&zip, sprite->size());
    }

    // Tileset: tamanho de peça fora de 1–kMaxTileSize descarta tudo (as camadas de tilemap viram comuns, vazias).
    if (root.value("tileset").isObject()) {
        const QJsonObject o = root.value("tileset").toObject();
        const QSize tileSize(o.value("tileWidth").toInt(0), o.value("tileHeight").toInt(0));
        const int count = o.value("count").toInt(0);
        if (tileSize.width() >= 1 && tileSize.height() >= 1 && tileSize.width() <= kMaxTileSize
            && tileSize.height() <= kMaxTileSize && count >= 0 && count <= kMaxTiles) {
            Tileset& ts = sprite->tileset();
            ts.tileSize = tileSize;
            if (count > 0) {
                pixelsUsed += qint64(count) * tileSize.width() * tileSize.height();
                if (pixelsUsed > pixelBudget) {
                    if (tooLarge)
                        *tooLarge = true;
                    setError(error, tr("O projeto é grande demais para abrir."));
                    return nullptr;
                }
                const QImage sheet = readSheet(&zip, kTilesetFile, tileSize, count);
                if (sheet.isNull())
                    return fail();
                ts.tiles = sliceSheet(sheet, tileSize, count);

                // Quadros das peças animadas: contagem limitada a 1–kMaxTileFrames (1 nas que faltam). Folha
                // ausente ou de tamanho errado deixa as peças paradas; os quadros contam no limite de pixels.
                const QJsonArray counts = o.value("frames").toArray();
                std::vector<int> frames(size_t(count), 1);
                int extras = 0;
                for (int i = 0; i < count && i < counts.size(); ++i) {
                    frames[size_t(i)] = std::clamp(counts.at(i).toInt(1), 1, kMaxTileFrames);
                    extras += frames[size_t(i)] - 1;
                }
                if (extras > 0) {
                    pixelsUsed += qint64(extras) * tileSize.width() * tileSize.height();
                    if (pixelsUsed > pixelBudget) {
                        if (tooLarge)
                            *tooLarge = true;
                        setError(error, tr("O projeto é grande demais para abrir."));
                        return nullptr;
                    }
                    const QImage extraSheet = readSheet(&zip, kTilesetFramesFile, tileSize, extras);
                    if (!extraSheet.isNull()) {
                        std::vector<QImage> all = sliceSheet(extraSheet, tileSize, extras);
                        ts.extraFrames.resize(size_t(count));
                        size_t next = 0;
                        for (int i = 0; i < count; ++i)
                            for (int k = 1; k < frames[size_t(i)]; ++k)
                                ts.extraFrames[size_t(i)].push_back(std::move(all[next++]));
                    }
                }
            }
            readTerrains(o.value("terrains").toArray(), ts);
        }
    }

    sprite->normalizeGroups(); // número de grupo fora do lugar vira camada solta

    // Extrai os PNGs em ordem (o leitor do zip é de uma thread só) e decodifica em paralelo.
    struct CelData
    {
        int layer;
        int frame;
        QByteArray png;
        QImage image;
    };
    std::vector<CelData> cels;
    cels.reserve(size_t(celList.size()));
    for (const QJsonValue& v : celList) {
        const QJsonObject o = v.toObject();
        CelData cel{o.value("layer").toInt(-1), o.value("frame").toInt(-1), {}, {}};
        if (cel.layer < 0 || cel.layer >= sprite->layerCount() || cel.frame < 0 || cel.frame >= sprite->frameCount()
            || sprite->layer(cel.layer).isReference() || sprite->isGroup(cel.layer))
            return fail();
        if (sprite->layer(cel.layer).isTilemap())
            continue; // a imagem do tilemap sai da grade
        if (!extract(&zip, o.value("file").toString(), &cel.png))
            return fail();
        cels.push_back(std::move(cel));
    }
    parallelFor(int(cels.size()), [&](int i) {
        CelData& cel = cels[size_t(i)];
        cel.image = QImage::fromData(cel.png, "PNG");
        cel.png.clear();
    });
    for (CelData& cel : cels)
        if (cel.image.isNull() || !sprite->setCel(cel.layer, cel.frame, std::move(cel.image)))
            return fail();

    // Cels ligadas: lista de inteiros por camada, um por quadro. Qualquer coisa fora disso é ignorada.
    std::vector<LayerData> linked = sprite->layersSnapshot();
    bool anyLinks = false;
    for (int i = 0; i < layers.size(); ++i) {
        const QJsonValue value = layers.at(i).toObject().value("links");
        if (!value.isArray() || sprite->layer(i).isReference() || sprite->layer(i).isTilemap())
            continue;
        const QJsonArray ids = value.toArray();
        if (ids.size() != sprite->frameCount())
            continue;
        std::vector<int>& links = linked[size_t(i)].links;
        links.assign(size_t(ids.size()), 0);
        for (int f = 0; f < ids.size(); ++f)
            links[size_t(f)] = std::max(0, ids.at(f).toInt(0));
        anyLinks = true;
    }
    // Restaurar também acerta e desenha as camadas de tilemap (Sprite::normalizeTilemaps).
    sprite->restoreLayers(anyLinks ? std::move(linked) : sprite->layersSnapshot());
    return sprite;
}
