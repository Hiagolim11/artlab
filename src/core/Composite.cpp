#include "Composite.h"

#include <QPainter>

#include <optional>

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
        // As camadas de um grupo (logo abaixo da linha dele) são juntadas à parte; ao chegar na linha do grupo, o
        // resultado entra com a opacidade e o modo do grupo.
        QImage groupImage;
        std::optional<QPainter> groupPainter;
        auto flushGroup = [&](const LayerInfo* group) {
            if (!groupPainter)
                return;
            groupPainter.reset();
            const bool shown = !group || ((group->visible || includeHidden) && group->opacityPercent > 0);
            if (shown) {
                p.setOpacity(group ? group->opacityPercent / 100.0 : 1.0);
                p.setCompositionMode(group ? compositionMode(group->blend) : QPainter::CompositionMode_SourceOver);
                p.drawImage(QPoint(0, 0), groupImage);
            }
            groupImage = QImage();
        };
        for (int l = 0; l < sprite.layerCount(); ++l) {
            const LayerInfo& info = sprite.layer(l);
            if (info.group) {
                flushGroup(&info);
                continue;
            }
            const bool member = info.groupId > 0;
            if (!member)
                flushGroup(nullptr); // não acontece com grupos normalizados
            const QImage& cel = sprite.cel(l, frame);
            if ((!info.visible && !includeHidden) || cel.isNull() || info.opacityPercent <= 0)
                continue;
            QPainter* target = &p;
            if (member) {
                if (!groupPainter) {
                    groupImage = QImage(r.size(), QImage::Format_ARGB32_Premultiplied);
                    groupImage.fill(Qt::transparent);
                    groupPainter.emplace(&groupImage);
                }
                target = &*groupPainter;
            }
            target->setOpacity(info.opacityPercent / 100.0);
            target->setCompositionMode(compositionMode(info.blend));
            target->drawImage(QPoint(0, 0), cel, r);
        }
        flushGroup(nullptr);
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
