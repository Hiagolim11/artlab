#include "Brush.h"

#include <QCoreApplication>

#include <algorithm>

QList<QPoint> brushFootprint(int size, BrushShape shape)
{
    if (shape == BrushShape::Custom)
        shape = BrushShape::Square;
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

QList<QPoint> brushFootprint(const BrushOptions& brush)
{
    if (brush.shape != BrushShape::Custom || brush.image.isNull())
        return brushFootprint(brush.size, brush.shape);
    const QImage img = brush.image.convertToFormat(QImage::Format_ARGB32);
    const QPoint first(-(img.width() - 1) / 2, -(img.height() - 1) / 2);
    QList<QPoint> out;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(img.pixel(x, y)) > 0)
                out.append(first + QPoint(x, y));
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
    const QList<QPoint> footprint = brushFootprint(brush);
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

QList<BrushDab> brushDabs(const QList<QPoint>& centers, const BrushOptions& brush, const SymmetryOptions& symmetry,
                          QSize bounds, bool wrap, QRgb color)
{
    const QRect area(QPoint(0, 0), bounds);
    const bool imageColors = brush.shape == BrushShape::Custom && !brush.image.isNull() && !brush.imageUsesColor;
    QList<BrushDab> footprint; // deslocamento e cor
    if (imageColors) {
        const QImage img = brush.image.convertToFormat(QImage::Format_ARGB32);
        const QPoint first(-(img.width() - 1) / 2, -(img.height() - 1) / 2);
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x)
                if (const QRgb c = img.pixel(x, y); qAlpha(c) > 0)
                    footprint.append({first + QPoint(x, y), c});
    } else {
        for (const QPoint& d : brushFootprint(brush))
            footprint.append({d, color});
    }
    QList<BrushDab> out;
    for (const QPoint& c : centers)
        for (const BrushDab& f : footprint)
            for (const QPoint& q : symmetricPixels(c + f.pixel, symmetry, bounds))
                if (area.contains(q))
                    out.append({q, f.color});
                else if (wrap && !area.isEmpty())
                    out.append({wrapPixel(q, bounds), f.color});
    return out;
}

QImage customBrushImage(const QImage& content, QString* error)
{
    const QImage img = content.convertToFormat(QImage::Format_ARGB32);
    QRect used;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(line[x]) > 0)
                used |= QRect(x, y, 1, 1);
    }
    auto fail = [error](const char* text) {
        if (error)
            *error = QCoreApplication::translate("Brush", text);
        return QImage();
    };
    if (used.isEmpty())
        return fail("A seleção está vazia.");
    if (used.width() > kMaxCustomBrushSide || used.height() > kMaxCustomBrushSide)
        return fail("O pincel pode ter no máximo 64×64 px.");
    if (error)
        error->clear();
    return img.copy(used);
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
