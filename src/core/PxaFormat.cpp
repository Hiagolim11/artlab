#include "PxaFormat.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <miniz.h>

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

QByteArray encodePng(const QImage& image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG"))
        return {};
    return bytes;
}

QJsonObject projectJson(const Sprite& s)
{
    QJsonArray palette;
    for (QRgb c : s.palette().colors())
        palette.append(colorToHex(c));

    QJsonArray layers;
    for (int l = 0; l < s.layerCount(); ++l) {
        const LayerInfo& info = s.layer(l);
        layers.append(QJsonObject{{"name", info.name},
                                  {"visible", info.visible},
                                  {"locked", info.locked},
                                  {"opacity", info.opacityPercent}});
    }

    QJsonArray frames;
    for (int f = 0; f < s.frameCount(); ++f)
        frames.append(QJsonObject{{"duration", s.frame(f).durationMs}});

    QJsonArray cels;
    for (int l = 0; l < s.layerCount(); ++l)
        for (int f = 0; f < s.frameCount(); ++f)
            if (!s.cel(l, f).isNull())
                cels.append(QJsonObject{{"layer", l}, {"frame", f}, {"file", celPath(l, f)}});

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
    for (int l = 0; ok && l < sprite.layerCount(); ++l) {
        for (int f = 0; ok && f < sprite.frameCount(); ++f) {
            const QImage& cel = sprite.cel(l, f);
            if (cel.isNull())
                continue;
            const QByteArray png = encodePng(cel);
            ok = !png.isEmpty()
                 && mz_zip_writer_add_mem(&zip, celPath(l, f).toUtf8().constData(), png.constData(),
                                          size_t(png.size()), MZ_NO_COMPRESSION);
        }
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

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        setError(error, saveError());
        return false;
    }
    return true;
}

std::unique_ptr<Sprite> loadPxa(const QString& path, QString* error)
{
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
    for (int i = 0; i < layers.size(); ++i) {
        const QJsonObject o = layers.at(i).toObject();
        const int index = i == 0 ? 0 : sprite->addLayer(QString());
        LayerInfo& info = sprite->layer(index);
        info.name = o.value("name").toString();
        info.visible = o.value("visible").toBool(true);
        info.locked = o.value("locked").toBool(false);
        info.opacityPercent = qBound(0, o.value("opacity").toInt(100), 100);
    }
    for (int i = 0; i < frames.size(); ++i) {
        const int duration = qMax(1, frames.at(i).toObject().value("duration").toInt(100));
        if (i == 0)
            sprite->frame(0).durationMs = duration;
        else
            sprite->addFrame(duration);
    }

    QList<QRgb> colors;
    for (const QJsonValue& v : root.value("palette").toArray()) {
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
        onion.before = qMax(0, o.value("before").toInt(1));
        onion.after = qMax(0, o.value("after").toInt(1));
        onion.opacityPercent = qBound(0, o.value("opacity").toInt(30), 100);
    }

    for (const QJsonValue& v : root.value("cels").toArray()) {
        const QJsonObject o = v.toObject();
        const int layer = o.value("layer").toInt(-1);
        const int frame = o.value("frame").toInt(-1);
        if (layer < 0 || layer >= sprite->layerCount() || frame < 0 || frame >= sprite->frameCount())
            return fail();
        QByteArray png;
        if (!extract(&zip, o.value("file").toString(), &png))
            return fail();
        const QImage image = QImage::fromData(png, "PNG");
        if (image.isNull() || !sprite->setCel(layer, frame, image))
            return fail();
    }
    return sprite;
}
