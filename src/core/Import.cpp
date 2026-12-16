#include "Import.h"

#include "Sprite.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QRect>

#include <algorithm>
#include <optional>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Import", text);
}

void setError(QString* error, const QString& message)
{
    if (error)
        *error = message;
}

QString fileName(const QString& path)
{
    return QFileInfo(path).fileName();
}

std::optional<QImage> loadImage(const QString& path, QString* error)
{
    QImageReader reader(path);
    const QSize declared = reader.size();
    if (declared.isValid() && (declared.width() > Sprite::kMaxSize || declared.height() > Sprite::kMaxSize)) {
        setError(error, tr("A imagem \"%1\" passa de 2048×2048 pixels.").arg(fileName(path)));
        return std::nullopt;
    }
    QImage image = reader.read();
    if (image.isNull()) {
        setError(error, tr("Não foi possível abrir a imagem \"%1\".").arg(fileName(path)));
        return std::nullopt;
    }
    if (image.width() > Sprite::kMaxSize || image.height() > Sprite::kMaxSize) {
        setError(error, tr("A imagem \"%1\" passa de 2048×2048 pixels.").arg(fileName(path)));
        return std::nullopt;
    }
    return image.convertToFormat(QImage::Format_ARGB32);
}

bool fullyTransparent(const QImage& image)
{
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(line[x]) != 0)
                return false;
    }
    return true;
}

// Sprite de 1 camada com uma cel por imagem (todas do mesmo tamanho).
std::unique_ptr<Sprite> spriteFromFrames(const QList<QImage>& frames, QString* error)
{
    if (frames.size() > Sprite::kMaxFrames) {
        setError(error, tr("Mais de %1 quadros.").arg(Sprite::kMaxFrames));
        return nullptr;
    }
    auto sprite = Sprite::create(frames.first().width(), frames.first().height());
    for (qsizetype f = 0; f < frames.size(); ++f) {
        if (f > 0)
            sprite->addFrame(100);
        if (!fullyTransparent(frames.at(f)))
            sprite->setCel(0, int(f), frames.at(f));
    }
    return sprite;
}

// Compara uma sequência de dígitos pelo valor; devolve <0, 0 ou >0.
int compareNumbers(QStringView a, QStringView b)
{
    auto strip = [](QStringView s) {
        qsizetype i = 0;
        while (i + 1 < s.size() && s.at(i) == QLatin1Char('0'))
            ++i;
        return s.mid(i);
    };
    const QStringView x = strip(a);
    const QStringView y = strip(b);
    if (x.size() != y.size())
        return x.size() < y.size() ? -1 : 1;
    return x.compare(y);
}

} // namespace

bool naturalLess(const QString& a, const QString& b)
{
    qsizetype i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a.at(i).isDigit() && b.at(j).isDigit()) {
            qsizetype ei = i, ej = j;
            while (ei < a.size() && a.at(ei).isDigit())
                ++ei;
            while (ej < b.size() && b.at(ej).isDigit())
                ++ej;
            const int c = compareNumbers(QStringView(a).mid(i, ei - i), QStringView(b).mid(j, ej - j));
            if (c != 0)
                return c < 0;
            i = ei;
            j = ej;
            continue;
        }
        const QChar x = a.at(i).toLower();
        const QChar y = b.at(j).toLower();
        if (x != y)
            return x < y;
        ++i;
        ++j;
    }
    if ((a.size() - i) != (b.size() - j))
        return (a.size() - i) < (b.size() - j);
    return a < b; // empate ignorando maiúsculas: ordem estável
}

std::unique_ptr<Sprite> importPng(const QString& path, QString* error)
{
    const std::optional<QImage> image = loadImage(path, error);
    if (!image)
        return nullptr;
    return spriteFromFrames({*image}, error);
}

std::unique_ptr<Sprite> importPngSequence(QStringList paths, QString* error, qint64 pixelBudget)
{
    if (paths.isEmpty()) {
        setError(error, tr("Nenhuma imagem escolhida."));
        return nullptr;
    }
    if (paths.size() > Sprite::kMaxFrames) {
        setError(error, tr("Mais de %1 quadros.").arg(Sprite::kMaxFrames));
        return nullptr;
    }
    std::sort(paths.begin(), paths.end(),
              [](const QString& a, const QString& b) { return naturalLess(fileName(a), fileName(b)); });
    // Todas têm o tamanho da primeira (conferido abaixo): estima o total antes de ler as outras.
    const QSize first = QImageReader(paths.first()).size();
    if (first.isValid() && qint64(paths.size()) * first.width() * first.height() > pixelBudget) {
        setError(error, tr("A sequência é grande demais para importar (%1 quadros de %2×%3 px).")
                            .arg(paths.size())
                            .arg(first.width())
                            .arg(first.height()));
        return nullptr;
    }
    QList<QImage> frames;
    for (const QString& path : std::as_const(paths)) {
        const std::optional<QImage> image = loadImage(path, error);
        if (!image)
            return nullptr;
        if (!frames.isEmpty() && image->size() != frames.first().size()) {
            setError(error, tr("As imagens da sequência precisam ter o mesmo tamanho: \"%1\" é diferente.")
                                .arg(fileName(path)));
            return nullptr;
        }
        frames.append(*image);
    }
    return spriteFromFrames(frames, error);
}

int sliceCount(QSize image, const SliceOptions& o)
{
    if (o.cellWidth < 1 || o.cellHeight < 1 || o.margin < 0 || o.spacing < 0)
        return 0;
    auto fit = [&](int total, int cell) {
        const int avail = total - 2 * o.margin;
        return avail < cell ? 0 : (avail + o.spacing) / (cell + o.spacing);
    };
    return fit(image.width(), o.cellWidth) * fit(image.height(), o.cellHeight);
}

QImage loadImportImage(const QString& path, QString* error)
{
    return loadImage(path, error).value_or(QImage());
}

namespace {

// Células da grade, linha a linha.
QList<QRect> sliceRects(QSize image, const SliceOptions& o)
{
    QList<QRect> rects;
    const int count = sliceCount(image, o);
    if (count == 0)
        return rects;
    const int columns = (image.width() - 2 * o.margin + o.spacing) / (o.cellWidth + o.spacing);
    for (int i = 0; i < count; ++i)
        rects.append(QRect(o.margin + (i % columns) * (o.cellWidth + o.spacing),
                           o.margin + (i / columns) * (o.cellHeight + o.spacing), o.cellWidth, o.cellHeight));
    return rects;
}

bool cellTransparent(const QImage& argb, const QRect& r)
{
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        for (int x = r.left(); x <= r.right(); ++x)
            if (qAlpha(line[x]) != 0)
                return false;
    }
    return true;
}

} // namespace

int slicedFrameCount(const QImage& image, const SliceOptions& o)
{
    const QList<QRect> rects = sliceRects(image.size(), o);
    qsizetype n = rects.size();
    if (o.dropEmptyAtEnd && n > 1) {
        const QImage argb = image.format() == QImage::Format_ARGB32 ? image : image.convertToFormat(QImage::Format_ARGB32);
        while (n > 1 && cellTransparent(argb, rects.at(n - 1)))
            --n;
    }
    return int(n);
}

std::unique_ptr<Sprite> importSpritesheet(const QString& path, const SliceOptions& o, QString* error)
{
    const std::optional<QImage> image = loadImage(path, error);
    if (!image)
        return nullptr;
    const int count = slicedFrameCount(*image, o);
    if (count == 0) {
        setError(error, tr("Nenhum quadro cabe na imagem com esse tamanho de célula."));
        return nullptr;
    }
    const QList<QRect> rects = sliceRects(image->size(), o);
    QList<QImage> frames;
    for (int i = 0; i < count; ++i)
        frames.append(image->copy(rects.at(i)));
    return spriteFromFrames(frames, error);
}
