#include "SelectionShapes.h"

#include "FloodFill.h"
#include "LineAlgorithms.h"

#include <algorithm>
#include <cmath>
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

QRegion wandRegion(const QImage& cel, QSize spriteSize, QPoint seed, int tolerancePercent, bool contiguous)
{
    if (!QRect(QPoint(0, 0), spriteSize).contains(seed))
        return {};
    QImage image = cel;
    if (image.isNull()) {
        image = QImage(spriteSize, QImage::Format_ARGB32);
        image.fill(0);
    }
    const std::vector<uint8_t> hits = fillMask(image, seed, tolerancePercent, contiguous);
    QImage mask(image.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < mask.height(); ++y) {
        uchar* line = mask.scanLine(y);
        const uint8_t* h = hits.data() + size_t(y) * image.width();
        for (int x = 0; x < mask.width(); ++x)
            line[x] = h[x] ? 255 : 0;
    }
    return maskRegion(mask, QPoint(0, 0));
}

QRegion lassoRegion(const QVector<QPoint>& points, QSize spriteSize)
{
    QImage mask(spriteSize, QImage::Format_Grayscale8);
    mask.fill(0);
    const QRect bounds = mask.rect();
    if (points.isEmpty())
        return {};
    auto mark = [&](QPoint p) {
        if (bounds.contains(p))
            mask.scanLine(p.y())[p.x()] = 255;
    };

    // Dentro: centros de pixel, regra não-zero, por linha (cruzamentos ordenados).
    struct Crossing
    {
        double x;
        int dir;
    };
    std::vector<Crossing> crossings;
    const qsizetype n = points.size();
    for (int y = 0; y < spriteSize.height(); ++y) {
        const double cy = y + 0.5;
        crossings.clear();
        for (qsizetype i = 0; i < n; ++i) {
            const QPoint a = points[i];
            const QPoint b = points[(i + 1) % n];
            const double ay = a.y() + 0.5, by = b.y() + 0.5;
            if ((ay <= cy && cy < by) || (by <= cy && cy < ay)) {
                const double x = a.x() + 0.5 + (cy - ay) * (b.x() - a.x()) / (by - ay);
                crossings.push_back({x, by > ay ? 1 : -1});
            }
        }
        if (crossings.empty())
            continue;
        std::sort(crossings.begin(), crossings.end(), [](const Crossing& l, const Crossing& r) { return l.x < r.x; });
        int winding = 0;
        uchar* line = mask.scanLine(y);
        for (size_t i = 0; i + 1 < crossings.size(); ++i) {
            winding += crossings[i].dir;
            if (winding == 0)
                continue;
            // Pixels com o centro (x + 0.5) em [xa, xb).
            const int from = std::max(0, int(std::ceil(crossings[i].x - 0.5)));
            const int to = std::min(spriteSize.width(), int(std::ceil(crossings[i + 1].x - 0.5)));
            for (int x = from; x < to; ++x)
                line[x] = 255;
        }
    }

    // A própria linha do laço.
    mark(points.front());
    for (qsizetype i = 0; i + 1 < n; ++i)
        for (const QPoint& p : linePoints(points[i], points[i + 1]))
            mark(p);
    if (n > 2)
        for (const QPoint& p : linePoints(points.back(), points.front()))
            mark(p);
    return maskRegion(mask, QPoint(0, 0));
}

QRegion combineSelection(const QRegion& current, const QRegion& shape, SelectionMode mode)
{
    switch (mode) {
    case SelectionMode::Add:
        return current.united(shape);
    case SelectionMode::Subtract:
        return current.subtracted(shape);
    case SelectionMode::Replace:
        break;
    }
    return shape;
}
