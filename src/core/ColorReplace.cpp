#include "ColorReplace.h"

#include <algorithm>
#include <cstdlib>

namespace {
QRgb normalized(QRgb c)
{
    return qAlpha(c) == 0 ? 0u : c;
}
} // namespace

bool colorMatches(QRgb pixel, QRgb from, int tolerance)
{
    const QRgb p = normalized(pixel);
    const QRgb f = normalized(from);
    const int d = std::max({std::abs(qRed(p) - qRed(f)), std::abs(qGreen(p) - qGreen(f)),
                            std::abs(qBlue(p) - qBlue(f)), std::abs(qAlpha(p) - qAlpha(f))});
    return d <= tolerance;
}

int replaceColorIn(QImage& img, const QRect& area, QRgb from, QRgb to, int tolerance)
{
    Q_ASSERT(img.format() == QImage::Format_ARGB32);
    const QRgb target = normalized(to);
    const QRect r = area.intersected(img.rect());
    int changed = 0;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = r.left(); x <= r.right(); ++x) {
            if (line[x] != target && colorMatches(line[x], from, tolerance)) {
                line[x] = target;
                ++changed;
            }
        }
    }
    return changed;
}
