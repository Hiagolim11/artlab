#include "Brush.h"

#include <algorithm>

QList<QPoint> brushFootprint(int size, BrushShape shape)
{
    const int n = std::clamp(size, 1, kMaxBrushSize);
    const int first = -(n - 1) / 2;
    const double half = n / 2.0;
    const double radius = half - 0.25;
    QList<QPoint> out;
    out.reserve(n * n);
    for (int j = 0; j < n; ++j) {
        for (int i = 0; i < n; ++i) {
            if (shape == BrushShape::Round) {
                const double dx = i + 0.5 - half;
                const double dy = j + 0.5 - half;
                if (dx * dx + dy * dy > radius * radius)
                    continue;
            }
            out.append({first + i, first + j});
        }
    }
    return out;
}

QPoint wrapPixel(QPoint p, QSize size)
{
    if (size.isEmpty())
        return p;
    auto fold = [](int v, int n) { return ((v % n) + n) % n; };
    return {fold(p.x(), size.width()), fold(p.y(), size.height())};
}

QList<QPoint> brushPixels(const QList<QPoint>& centers, const BrushOptions& brush, const SymmetryOptions& symmetry,
                          QSize bounds, bool wrap)
{
    const QRect area(QPoint(0, 0), bounds);
    const QList<QPoint> footprint = brushFootprint(brush.size, brush.shape);
    QList<QPoint> out;
    for (const QPoint& c : centers)
        for (const QPoint& offset : footprint)
            for (const QPoint& q : symmetricPixels(c + offset, symmetry, bounds))
                if (area.contains(q))
                    out.append(q);
                else if (wrap && !area.isEmpty())
                    out.append(wrapPixel(q, bounds));
    return out;
}

QRect stampPixels(QImage& image, const QList<QPoint>& centers, const BrushOptions& brush,
                  const SymmetryOptions& symmetry, QRgb color)
{
    QRect changed;
    for (const QPoint& q : brushPixels(centers, brush, symmetry, image.size())) {
        if (image.pixel(q) == color)
            continue;
        image.setPixel(q, color);
        changed |= QRect(q, QSize(1, 1));
    }
    return changed;
}
