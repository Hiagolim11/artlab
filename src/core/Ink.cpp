#include "Ink.h"

#include <algorithm>

std::optional<QRgb> shadeColor(QRgb pixel, const QList<QRgb>& palette, int step)
{
    if (qAlpha(pixel) == 0)
        return std::nullopt;
    const qsizetype index = palette.indexOf(pixel);
    if (index < 0)
        return std::nullopt;
    return palette.at(std::clamp<qsizetype>(index + step, 0, palette.size() - 1));
}

bool ditherHit(QPoint p)
{
    return ((p.x() + p.y()) & 1) == 0;
}
