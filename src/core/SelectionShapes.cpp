#include "SelectionShapes.h"

#include <cstring>
#include <utility>
#include <vector>

QImage regionMask(const QRegion& region, const QRect& bounds)
{
    QImage mask(bounds.size(), QImage::Format_Grayscale8);
    mask.fill(0);
    for (const QRect& r : region) {
        const QRect part = r.intersected(bounds);
        if (part.isEmpty())
            continue;
        for (int y = part.top(); y <= part.bottom(); ++y)
            std::memset(mask.scanLine(y - bounds.top()) + (part.left() - bounds.left()), 255, size_t(part.width()));
    }
    return mask;
}

QRegion maskRegion(const QImage& mask, QPoint topLeft)
{
    const QImage m = mask.format() == QImage::Format_Grayscale8 ? mask : mask.convertToFormat(QImage::Format_Grayscale8);
    std::vector<QRect> rects;
    std::vector<std::pair<int, int>> runs;
    std::vector<std::pair<int, int>> previous; // vazio = a linha de cima não continua a faixa
    size_t bandStart = 0;
    for (int y = 0; y < m.height(); ++y) {
        const uchar* line = m.constScanLine(y);
        runs.clear();
        for (int x = 0; x < m.width();) {
            if (!line[x]) {
                ++x;
                continue;
            }
            const int start = x;
            while (x < m.width() && line[x])
                ++x;
            runs.emplace_back(start, x - start);
        }
        if (!runs.empty() && runs == previous) {
            for (size_t i = bandStart; i < rects.size(); ++i)
                rects[i].setHeight(rects[i].height() + 1);
            continue;
        }
        bandStart = rects.size();
        for (const auto& [x, w] : runs)
            rects.emplace_back(topLeft.x() + x, topLeft.y() + y, w, 1);
        previous = runs;
    }
    QRegion region;
    if (!rects.empty()) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        region.setRects(QSpan<const QRect>(rects));
#else
        region.setRects(rects.data(), int(rects.size()));
#endif
    }
    return region;
}

QImage maskedCopy(const QImage& img, const QRegion& region)
{
    const QRect bounds = region.boundingRect();
    QImage out = img.copy(bounds).convertToFormat(QImage::Format_ARGB32);
    if (region.rectCount() == 1)
        return out;
    const QImage mask = regionMask(region, bounds);
    for (int y = 0; y < out.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(out.scanLine(y));
        const uchar* m = mask.constScanLine(y);
        for (int x = 0; x < out.width(); ++x)
            if (!m[x])
                line[x] = 0;
    }
    return out;
}
