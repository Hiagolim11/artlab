#include "ShapeAlgorithms.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <numbers>

namespace {
// Acrescenta sem repetir, mantendo a ordem.
struct PointList
{
    QList<QPoint> points;
    QSet<QPoint> seen;
    void add(QPoint p)
    {
        if (!seen.contains(p)) {
            seen.insert(p);
            points.append(p);
        }
    }
};

QList<QPoint> fillRows(const QList<QPoint>& outline)
{
    std::map<int, std::pair<int, int>> rows; // y → (menor x, maior x)
    for (const QPoint& p : outline) {
        auto [it, inserted] = rows.try_emplace(p.y(), p.x(), p.x());
        if (!inserted) {
            it->second.first = std::min(it->second.first, p.x());
            it->second.second = std::max(it->second.second, p.x());
        }
    }
    QList<QPoint> out;
    for (const auto& [y, span] : rows)
        for (int x = span.first; x <= span.second; ++x)
            out.append({x, y});
    return out;
}
} // namespace

QRect rectFromCorners(QPoint a, QPoint b)
{
    return QRect(QPoint(std::min(a.x(), b.x()), std::min(a.y(), b.y())),
                 QPoint(std::max(a.x(), b.x()), std::max(a.y(), b.y())));
}

QList<QPoint> rectanglePoints(const QRect& rect, bool filled)
{
    const QRect r = rect.normalized();
    PointList out;
    for (int y = r.top(); y <= r.bottom(); ++y) {
        for (int x = r.left(); x <= r.right(); ++x) {
            const bool edge = y == r.top() || y == r.bottom() || x == r.left() || x == r.right();
            if (filled || edge)
                out.add({x, y});
        }
    }
    return out.points;
}

QList<QPoint> ellipsePoints(const QRect& rect, bool filled)
{
    const QRect r = rect.normalized();
    if (r.isEmpty())
        return {};
    qint64 x0 = r.left(), y0 = r.top(), x1 = r.right(), y1 = r.bottom();
    qint64 a = x1 - x0, b = y1 - y0, b1 = b & 1;
    qint64 dx = 4 * (1 - a) * b * b, dy = 4 * (b1 + 1) * a * a;
    qint64 err = dx + dy + b1 * a * a, e2;

    PointList out;
    auto plot = [&out](qint64 x, qint64 y) { out.add(QPoint(int(x), int(y))); };

    y0 += (b + 1) / 2;
    y1 = y0 - b1;
    a *= 8 * a;
    b1 = 8 * b * b;
    do {
        plot(x1, y0);
        plot(x0, y0);
        plot(x0, y1);
        plot(x1, y1);
        e2 = 2 * err;
        if (e2 <= dy) {
            y0++;
            y1--;
            err += dy += a;
        }
        if (e2 >= dx || 2 * err > dy) {
            x0++;
            x1--;
            err += dx += b1;
        }
    } while (x0 <= x1);
    while (y0 - y1 <= b) { // pontas de elipses muito estreitas
        plot(x0 - 1, y0);
        plot(x1 + 1, y0++);
        plot(x0 - 1, y1);
        plot(x1 + 1, y1--);
    }
    return filled ? fillRows(out.points) : out.points;
}

QPoint constrainLineEnd(QPoint from, QPoint to)
{
    const QPoint v = to - from;
    if (v.isNull())
        return to;
    const int sx = v.x() >= 0 ? 1 : -1;
    const int sy = v.y() >= 0 ? 1 : -1;
    const QPoint candidates[] = {{sx, 0}, {2 * sx, sy}, {sx, sy}, {sx, 2 * sy}, {0, sy}};
    const double angle = std::atan2(double(v.y()), double(v.x()));
    QPoint best = candidates[0];
    double bestDiff = 1e9;
    for (const QPoint& u : candidates) {
        double diff = std::abs(std::atan2(double(u.y()), double(u.x())) - angle);
        if (diff > std::numbers::pi)
            diff = 2 * std::numbers::pi - diff;
        if (diff < bestDiff) {
            bestDiff = diff;
            best = u;
        }
    }
    const double dot = double(v.x()) * best.x() + double(v.y()) * best.y();
    const double len2 = double(best.x()) * best.x() + double(best.y()) * best.y();
    const int k = int(std::lround(dot / len2));
    return from + best * k;
}

QRect constrainSquare(QPoint from, QPoint to)
{
    const QPoint v = to - from;
    const int span = std::max(std::abs(v.x()), std::abs(v.y()));
    const QPoint end = from + QPoint(v.x() >= 0 ? span : -span, v.y() >= 0 ? span : -span);
    return rectFromCorners(from, end);
}
