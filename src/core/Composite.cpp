#include "Composite.h"

#include <QPainter>

#include "PaintCommand.h"
#include "Sprite.h"

namespace {
// Composição de um retângulo do sprite (já recortado), em ARGB32 do tamanho de r.
QImage compositeArea(const Sprite& sprite, int frame, const QRect& r, bool includeHidden = false)
{
    QImage out(r.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    {
        QPainter p(&out);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        for (int l = 0; l < sprite.layerCount(); ++l) {
            const LayerInfo& info = sprite.layer(l);
            const QImage& cel = sprite.cel(l, frame);
            if ((!info.visible && !includeHidden) || cel.isNull() || info.opacityPercent <= 0)
                continue;
            p.setOpacity(info.opacityPercent / 100.0);
            p.setCompositionMode(compositionMode(info.blend));
            p.drawImage(QPoint(0, 0), cel, r);
        }
    }
    return out.convertToFormat(QImage::Format_ARGB32);
}
} // namespace

QImage compositeFrame(const Sprite& sprite, int frame, bool includeHidden)
{
    return compositeArea(sprite, frame, QRect(QPoint(0, 0), sprite.size()), includeHidden);
}

void compositeRegion(QImage& target, const Sprite& sprite, int frame, const QRect& region)
{
    const QRect r = region.intersected(QRect(QPoint(0, 0), sprite.size()));
    if (r.isEmpty())
        return;
    copyPixels(target, compositeArea(sprite, frame, r), r.topLeft());
}

std::optional<QRgb> colorAt(const Sprite& sprite, int frame, QPoint p)
{
    if (!QRect(QPoint(0, 0), sprite.size()).contains(p))
        return std::nullopt;
    return compositeArea(sprite, frame, QRect(p, QSize(1, 1))).pixel(0, 0);
}
