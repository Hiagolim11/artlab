#include "Onion.h"

#include "Sprite.h"

#include <algorithm>
#include <cmath>

QList<OnionFrame> onionFrames(const OnionSettings& settings, int current, int frameCount)
{
    QList<OnionFrame> out;
    if (!settings.enabled || settings.opacityPercent <= 0)
        return out;
    const int before = std::max(settings.before, 0);
    const int after = std::max(settings.after, 0);
    auto opacity = [&](int d, int n) {
        return int(std::lround(settings.opacityPercent * double(n - d + 1) / n));
    };
    for (int d = std::max(before, after); d >= 1; --d) {
        if (d <= before && current - d >= 0)
            out.append(OnionFrame{current - d, kOnionBefore, opacity(d, before)});
        if (d <= after && current + d < frameCount)
            out.append(OnionFrame{current + d, kOnionAfter, opacity(d, after)});
    }
    return out;
}

QImage onionSilhouette(const QImage& composite, QRgb tint)
{
    QImage out = composite.convertToFormat(QImage::Format_ARGB32);
    const QRgb rgb = tint & 0x00ffffff;
    for (int y = 0; y < out.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x)
            line[x] = (line[x] & 0xff000000) | rgb;
    }
    return out;
}
