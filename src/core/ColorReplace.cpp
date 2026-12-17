#include "ColorReplace.h"

#include "FloodFill.h"

int replaceColorIn(QImage& img, const QRect& area, QRgb from, QRgb to, int tolerancePercent)
{
    Q_ASSERT(img.format() == QImage::Format_ARGB32);
    const QRgb target = qAlpha(to) == 0 ? 0u : to;
    const QRect r = area.intersected(img.rect());
    int changed = 0;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = r.left(); x <= r.right(); ++x) {
            if (line[x] != target && colorsMatch(line[x], from, tolerancePercent)) {
                line[x] = target;
                ++changed;
            }
        }
    }
    return changed;
}
