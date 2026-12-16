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

QRect stampPixels(QImage& image, const QList<QPoint>& centers, const BrushOptions& brush,
                  const SymmetryOptions& symmetry, QRgb color)
{
    const QRect bounds = image.rect();
    const QList<QPoint> footprint = brushFootprint(brush.size, brush.shape);
    QRect changed;
    for (const QPoint& c : centers) {
        for (const QPoint& offset : footprint) {
            for (const QPoint& q : symmetricPixels(c + offset, symmetry, image.size())) {
                if (!bounds.contains(q) || image.pixel(q) == color)
                    continue;
                image.setPixel(q, color);
                changed |= QRect(q, QSize(1, 1));
            }
        }
    }
    return changed;
}
