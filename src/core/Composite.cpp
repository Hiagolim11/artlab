#include "Composite.h"

#include <QPainter>

#include "Sprite.h"

QImage compositeFrame(const Sprite& sprite, int frame)
{
    QImage out(sprite.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    {
        QPainter p(&out);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        for (int l = 0; l < sprite.layerCount(); ++l) {
            const LayerInfo& info = sprite.layer(l);
            const QImage& cel = sprite.cel(l, frame);
            if (!info.visible || cel.isNull() || info.opacityPercent <= 0)
                continue;
            p.setOpacity(info.opacityPercent / 100.0);
            p.drawImage(0, 0, cel);
        }
    }
    return out.convertToFormat(QImage::Format_ARGB32);
}
