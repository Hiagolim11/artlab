#include "Reference.h"

#include "FileIO.h"
#include "Sprite.h"

#include <QCoreApplication>
#include <QImageReader>

#include <algorithm>
#include <cmath>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Reference", text);
}

// Tamanho que cabe em kMaxReferenceSide mantendo a proporção.
QSize fittedSize(QSize size)
{
    const qreal scale = qreal(kMaxReferenceSide) / std::max(size.width(), size.height());
    return {std::max(1, qRound(size.width() * scale)), std::max(1, qRound(size.height() * scale))};
}

bool tooBig(QSize size)
{
    return size.width() > kMaxReferenceSide || size.height() > kMaxReferenceSide;
}

} // namespace

QRectF referenceRect(QSize image, QSize sprite)
{
    if (image.isEmpty() || sprite.isEmpty())
        return {};
    const qreal scale = std::min(qreal(sprite.width()) / image.width(), qreal(sprite.height()) / image.height());
    const QSizeF size(image.width() * scale, image.height() * scale);
    return {QPointF((sprite.width() - size.width()) / 2, (sprite.height() - size.height()) / 2), size};
}

std::optional<QRgb> referenceColorAt(const Sprite& sprite, QPointF p)
{
    for (int l = sprite.layerCount() - 1; l >= 0; --l) {
        const LayerInfo& info = sprite.layer(l);
        if (!info.isReference() || !sprite.layerShown(l) || info.opacityPercent <= 0)
            continue;
        const QImage& image = info.referenceImage;
        const QRectF r = referenceRect(image.size(), sprite.size());
        if (!r.contains(p))
            continue;
        const int x = std::clamp(int(std::floor((p.x() - r.x()) * image.width() / r.width())), 0, image.width() - 1);
        const int y = std::clamp(int(std::floor((p.y() - r.y()) * image.height() / r.height())), 0, image.height() - 1);
        const QRgb c = image.pixel(x, y);
        if (qAlpha(c) > 0)
            return c;
    }
    return std::nullopt;
}

bool referenceBehind(const Sprite& sprite, int layer)
{
    if (layer < 0 || layer >= sprite.layerCount() || !sprite.layer(layer).isReference())
        return false;
    for (int l = 0; l < layer; ++l)
        if (!sprite.layer(l).isReference())
            return false;
    return true;
}

QImage loadReferenceImage(const QString& path, QString* error)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.isValid() && tooBig(size))
        reader.setScaledSize(fittedSize(size));
    QImage image = reader.read();
    if (image.isNull()) {
        if (error)
            *error = tr("Não foi possível abrir \"%1\" como imagem.").arg(displayFileName(path));
        return {};
    }
    if (tooBig(image.size()))
        image = image.scaled(fittedSize(image.size()), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return image.convertToFormat(QImage::Format_ARGB32);
}
