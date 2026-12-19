#include "PaletteVariants.h"

#include <QHash>

#include <algorithm>

QRgb variantColor(const PaletteVariant& variant, QRgb color)
{
    for (const ColorSwap& s : variant.swaps)
        if (s.from == color)
            return s.to;
    return color;
}

PaletteVariant cleanVariant(PaletteVariant variant)
{
    std::vector<ColorSwap> clean;
    for (const ColorSwap& s : variant.swaps) {
        if (s.from == s.to || qAlpha(s.from) == 0)
            continue;
        const bool repeated =
            std::any_of(clean.begin(), clean.end(), [&](const ColorSwap& c) { return c.from == s.from; });
        if (!repeated)
            clean.push_back(s);
    }
    variant.swaps = std::move(clean);
    return variant;
}

QImage applyPaletteVariant(const QImage& image, const PaletteVariant& variant)
{
    if (image.isNull())
        return QImage();
    QImage out = image.convertToFormat(QImage::Format_ARGB32);
    if (variant.swaps.empty())
        return out;
    QHash<QRgb, QRgb> map;
    for (const ColorSwap& s : cleanVariant(variant).swaps)
        map.insert(s.from, s.to);
    for (int y = 0; y < out.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            if (qAlpha(line[x]) == 0)
                continue;
            const auto it = map.constFind(line[x]);
            if (it != map.constEnd())
                line[x] = *it;
        }
    }
    return out;
}
