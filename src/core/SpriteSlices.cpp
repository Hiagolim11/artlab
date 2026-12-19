#include "SpriteSlices.h"

#include <algorithm>
#include <array>

std::optional<SpriteSlice> clampSlice(SpriteSlice slice, QSize spriteSize)
{
    const QRect old = slice.bounds;
    const QRect bounds = old.intersected(QRect(QPoint(0, 0), spriteSize));
    if (bounds.isEmpty())
        return std::nullopt;
    // Centro e pivô em coordenadas do sprite, depois relativos ao canto novo.
    if (slice.center) {
        const QRect center = slice.center->translated(old.topLeft()).intersected(bounds);
        if (center.isEmpty())
            slice.center.reset();
        else
            slice.center = center.translated(-bounds.topLeft());
    }
    if (slice.pivot) {
        const QPoint p = *slice.pivot + old.topLeft() - bounds.topLeft();
        slice.pivot = QPoint(std::clamp(p.x(), 0, bounds.width()), std::clamp(p.y(), 0, bounds.height()));
    }
    slice.bounds = bounds;
    return slice;
}

std::optional<SpriteSlice> moveSlice(const SpriteSlice& slice, QPoint offset, QSize newSize)
{
    SpriteSlice moved = slice;
    moved.bounds.translate(offset); // centro e pivô são relativos: andam junto
    return clampSlice(std::move(moved), newSize);
}

SpriteSlice scaleSlice(const SpriteSlice& slice, QSize from, QSize to)
{
    const auto sx = [&](int v) { return int(qint64(v) * to.width() / std::max(from.width(), 1)); };
    const auto sy = [&](int v) { return int(qint64(v) * to.height() / std::max(from.height(), 1)); };
    // Borda inicial e final escaladas; no mínimo 1 px.
    const auto scaleRect = [&](const QRect& r) {
        const int x0 = sx(r.left());
        const int y0 = sy(r.top());
        return QRect(x0, y0, std::max(1, sx(r.left() + r.width()) - x0), std::max(1, sy(r.top() + r.height()) - y0));
    };
    const QRect b = slice.bounds;
    SpriteSlice out = slice;
    out.bounds = scaleRect(b);
    if (slice.center)
        out.center = scaleRect(slice.center->translated(b.topLeft())).translated(-out.bounds.topLeft());
    if (slice.pivot) {
        const QPoint p = *slice.pivot + b.topLeft();
        out.pivot = QPoint(sx(p.x()), sy(p.y())) - out.bounds.topLeft();
    }
    return out;
}

QRgb defaultSliceColor(int n)
{
    static const std::array<QRgb, 8> colors = {
        qRgb(0x3A, 0x8F, 0xC0), qRgb(0x4C, 0xAF, 0x50), qRgb(0xB0, 0x5F, 0xD0), qRgb(0xE0, 0xA0, 0x30),
        qRgb(0x30, 0xC0, 0xB0), qRgb(0xD0, 0x5A, 0x8A), qRgb(0x8F, 0xA0, 0x40), qRgb(0x60, 0x70, 0xE0),
    };
    return colors[size_t(((n % 8) + 8) % 8)];
}
