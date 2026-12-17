#include "Export.h"

#include "Composite.h"
#include "FileIO.h"
#include "GifEncoder.h"
#include "PaintCommand.h"
#include "Sprite.h"

#include <QBuffer>
#include <QColor>
#include <QCoreApplication>
#include <QFileInfo>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Export", text);
}

QString writeError(const QString& path)
{
    return tr("Não foi possível gravar \"%1\".").arg(displayFileName(path));
}

int clampScale(int scale)
{
    return std::clamp(scale, kMinExportScale, kMaxExportScale);
}

int sequenceDigits(int count)
{
    return std::max(3, int(QString::number(std::max(count - 1, 0)).size()));
}

// Pasta (com a barra) e nome-base de "d/nome.png".
std::pair<QString, QString> splitBase(const QString& path)
{
    const QFileInfo info(path);
    const QString prefix = path.left(path.size() - info.fileName().size());
    return {prefix, info.completeBaseName()};
}

QString sequenceName(const QString& base, int index, int digits)
{
    return base + QLatin1Char('_') + QStringLiteral("%1").arg(index, digits, 10, QLatin1Char('0'));
}

// PNG em memória; vazio se não deu para codificar.
QByteArray encodePngBytes(const QImage& image)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "png");
    if (!writer.write(image))
        return {};
    return bytes;
}

bool writePng(const QImage& image, const QString& path, QString* error)
{
    const QByteArray bytes = encodePngBytes(image);
    if (bytes.isEmpty()) {
        if (error)
            *error = writeError(path);
        return false;
    }
    return writeFileSafely(path, bytes, error);
}

} // namespace

bool writeFileSafely(const QString& path, const QByteArray& bytes, QString* error)
{
    if (!writeFileBytes(path, bytes)) {
        if (error)
            *error = writeError(path);
        return false;
    }
    return true;
}

QList<int> exportFrameList(const Sprite& sprite, const ExportOptions& options)
{
    const int count = sprite.frameCount();
    const int first = std::clamp(options.firstFrame, 0, count - 1);
    int last = options.lastFrame < 0 ? count - 1 : std::clamp(options.lastFrame, 0, count - 1);
    last = std::max(last, first);
    QList<int> frames;
    for (int f = first; f <= last; ++f)
        frames.append(f);
    return frames;
}

QImage renderExportFrame(const Sprite& sprite, int frame, const ExportOptions& options)
{
    const QImage image = compositeFrame(sprite, frame, !options.visibleOnly);
    const int scale = clampScale(options.scale);
    if (scale == 1)
        return image;
    return image.scaled(image.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation)
        .convertToFormat(QImage::Format_ARGB32);
}

QList<QRect> layoutSheet(int count, QSize cell, const SheetOptions& sheet, QSize* sheetSize)
{
    QList<QRect> rects;
    if (count <= 0) {
        if (sheetSize)
            *sheetSize = QSize();
        return rects;
    }
    const int spacing = std::max(sheet.spacing, 0);
    int columns = count;
    if (sheet.layout == SheetLayout::Column)
        columns = 1;
    else if (sheet.layout == SheetLayout::Grid)
        columns = std::clamp(sheet.columns, 1, count);
    const int rows = (count + columns - 1) / columns;
    for (int i = 0; i < count; ++i) {
        const int col = i % columns;
        const int row = i / columns;
        rects.append(QRect(col * (cell.width() + spacing), row * (cell.height() + spacing), cell.width(), cell.height()));
    }
    if (sheetSize)
        *sheetSize = QSize(columns * cell.width() + (columns - 1) * spacing, rows * cell.height() + (rows - 1) * spacing);
    return rects;
}

QImage buildSpritesheet(const Sprite& sprite, const ExportOptions& options, const SheetOptions& sheet,
                        QList<QRect>* rects)
{
    const QList<int> frames = exportFrameList(sprite, options);
    const QSize cell = sprite.size() * clampScale(options.scale);
    QSize size;
    const QList<QRect> layout = layoutSheet(int(frames.size()), cell, sheet, &size);
    QImage out(size, QImage::Format_ARGB32);
    out.fill(0);
    for (qsizetype i = 0; i < frames.size(); ++i)
        copyPixels(out, renderExportFrame(sprite, frames.at(i), options), layout.at(i).topLeft());
    if (rects)
        *rects = layout;
    return out;
}

QByteArray spritesheetJson(const Sprite& sprite, const ExportOptions& options, const QList<QRect>& rects,
                           const QString& imageFileName, QSize sheetSize)
{
    const QList<int> frames = exportFrameList(sprite, options);
    const QString base = QFileInfo(imageFileName).completeBaseName();
    const int digits = sequenceDigits(int(frames.size()));
    QJsonArray list;
    for (qsizetype i = 0; i < frames.size() && i < rects.size(); ++i) {
        const QRect& r = rects.at(i);
        list.append(QJsonObject{
            {"filename", sequenceName(base, int(i), digits)},
            {"frame", QJsonObject{{"x", r.x()}, {"y", r.y()}, {"w", r.width()}, {"h", r.height()}}},
            {"duration", sprite.frame(frames.at(i)).durationMs},
        });
    }
    // Tags no formato do Aseprite, renumeradas para os quadros exportados (recortadas ao intervalo).
    QJsonArray tags;
    for (const FrameTag& t : sprite.tags()) {
        int from = -1;
        int to = -1;
        for (qsizetype i = 0; i < frames.size(); ++i) {
            if (frames.at(i) < t.from || frames.at(i) > t.to)
                continue;
            if (from < 0)
                from = int(i);
            to = int(i);
        }
        if (from < 0)
            continue;
        tags.append(QJsonObject{{"name", t.name},
                                {"from", from},
                                {"to", to},
                                {"direction", tagDirectionKey(t.direction)},
                                {"color", QColor::fromRgba(t.color).name(QColor::HexRgb) + QStringLiteral("ff")}});
    }
    const QJsonObject meta{
        {"app", "ArtLab"},
        {"image", imageFileName},
        {"size", QJsonObject{{"w", sheetSize.width()}, {"h", sheetSize.height()}}},
        {"scale", clampScale(options.scale)},
        {"frameTags", tags},
    };
    return QJsonDocument(QJsonObject{{"frames", list}, {"meta", meta}}).toJson(QJsonDocument::Indented);
}

QSize exportResultSize(const Sprite& sprite, ExportKind kind, const ExportOptions& options, const SheetOptions& sheet)
{
    const QSize cell = sprite.size() * clampScale(options.scale);
    if (kind != ExportKind::Spritesheet)
        return cell;
    QSize size;
    layoutSheet(int(exportFrameList(sprite, options).size()), cell, sheet, &size);
    return size;
}

QString exportSizeError(const Sprite& sprite, ExportKind kind, const ExportOptions& options, const SheetOptions& sheet)
{
    const QSize size = exportResultSize(sprite, kind, options, sheet);
    const qint64 pixels = qint64(size.width()) * size.height();
    const qint64 frames = exportFrameList(sprite, options).size();
    if (pixels > kMaxExportPixels || (kind == ExportKind::Gif && pixels * frames > kMaxGifExportPixels))
        return tr("O resultado (%1×%2 px) é grande demais para exportar. Use uma escala menor ou menos quadros.")
            .arg(size.width())
            .arg(size.height());
    return {};
}

namespace {

bool checkSize(const Sprite& sprite, ExportKind kind, const ExportOptions& options, const SheetOptions& sheet,
               QString* error)
{
    const QString message = exportSizeError(sprite, kind, options, sheet);
    if (!message.isEmpty() && error)
        *error = message;
    return message.isEmpty();
}

} // namespace

QStringList pngSequencePaths(const QString& basePath, int count)
{
    const auto [prefix, base] = splitBase(basePath);
    const int digits = sequenceDigits(count);
    QStringList paths;
    for (int i = 0; i < count; ++i)
        paths.append(prefix + sequenceName(base, i, digits) + QStringLiteral(".png"));
    return paths;
}

bool exportSpritesheet(const Sprite& sprite, const QString& pngPath, const ExportOptions& options,
                       const SheetOptions& sheet, QString* error)
{
    if (!checkSize(sprite, ExportKind::Spritesheet, options, sheet, error))
        return false;
    QList<QRect> rects;
    const QImage image = buildSpritesheet(sprite, options, sheet, &rects);
    if (!writePng(image, pngPath, error))
        return false;
    const auto [prefix, base] = splitBase(pngPath);
    const QByteArray json = spritesheetJson(sprite, options, rects, QFileInfo(pngPath).fileName(), image.size());
    return writeFileSafely(prefix + base + QStringLiteral(".json"), json, error);
}

bool exportPngSequence(const Sprite& sprite, const QString& basePath, const ExportOptions& options,
                       QString* error)
{
    if (!checkSize(sprite, ExportKind::PngSequence, options, SheetOptions{}, error))
        return false;
    const QList<int> frames = exportFrameList(sprite, options);
    const QStringList paths = pngSequencePaths(basePath, int(frames.size()));
    for (qsizetype i = 0; i < frames.size(); ++i)
        if (!writePng(renderExportFrame(sprite, frames.at(i), options), paths.at(i), error))
            return false;
    return true;
}

bool exportGif(const Sprite& sprite, const QString& path, const ExportOptions& options, QString* error)
{
    if (!checkSize(sprite, ExportKind::Gif, options, SheetOptions{}, error))
        return false;
    QList<GifFrame> frames;
    for (int f : exportFrameList(sprite, options))
        frames.append(GifFrame{renderExportFrame(sprite, f, options), sprite.frame(f).durationMs});
    const QByteArray bytes = encodeGif(frames);
    if (bytes.isEmpty()) {
        if (error)
            *error = writeError(path);
        return false;
    }
    return writeFileSafely(path, bytes, error);
}
