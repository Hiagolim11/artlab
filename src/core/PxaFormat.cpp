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
        if (!snapshot[size_t(l)].links.empty()) {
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
            if (!s.cel(l, f).isNull())
                cels.append(QJsonObject{{"layer", l}, {"frame", f}, {"file", celPath(l, f)}});

    QJsonArray tags;
    for (const FrameTag& t : s.tags())
        tags.append(QJsonObject{{"name", t.name},
                                {"from", t.from},
                                {"to", t.to},
                                {"color", colorToHex(t.color)},
                                {"direction", tagDirectionKey(t.direction)}});

    const OnionSettings& o = s.onion();
    return QJsonObject{{"format", "artlab-pxa"},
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
            if (!sprite.cel(l, f).isNull())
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
        if (!value.isArray() || sprite->layer(i).isReference())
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
    if (anyLinks)
        sprite->restoreLayers(std::move(linked));
    return sprite;
}
