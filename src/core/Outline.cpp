#include "Outline.h"

#include <array>

QImage outlined(const QImage& source, const QRect& area, const OutlineOptions& o)
{
    QImage out = source.convertToFormat(QImage::Format_ARGB32);
    const QRect r = area.intersected(source.rect());
    auto drawn = [&](int x, int y) { return r.contains(x, y) && qAlpha(source.pixel(x, y)) != 0; };
    static constexpr std::array<QPoint, 8> kNeighbours{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1),
                                                       QPoint(1, 1), QPoint(-1, 1), QPoint(1, -1), QPoint(-1, -1)};
    const int n = o.corners ? 8 : 4;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            const bool self = drawn(x, y);
            bool touches = false; // por fora: algum vizinho desenhado; por dentro: algum vizinho vazio
            for (int i = 0; i < n && !touches; ++i) {
                const QPoint d = kNeighbours[size_t(i)];
                touches = drawn(x + d.x(), y + d.y()) != o.inside;
            }
            if (touches && self == o.inside)
                out.setPixel(x, y, o.color);
        }
    }
    return out;
}
