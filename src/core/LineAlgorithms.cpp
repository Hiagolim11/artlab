#include "LineAlgorithms.h"

#include <cstdlib>

QList<QPoint> linePoints(QPoint a, QPoint b)
{
    int x = a.x();
    int y = a.y();
    const int dx = std::abs(b.x() - x);
    const int dy = -std::abs(b.y() - y);
    const int sx = x < b.x() ? 1 : -1;
    const int sy = y < b.y() ? 1 : -1;
    int err = dx + dy;

    QList<QPoint> points;
    points.reserve(qMax(dx, -dy) + 1);
    while (true) {
        points.append(QPoint(x, y));
        if (x == b.x() && y == b.y())
            break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y += sy;
        }
    }
    return points;
}
