#include "Symmetry.h"

QList<QPoint> symmetricPixels(QPoint p, const SymmetryOptions& s, QSize sprite)
{
    QList<QPoint> out{p};
    auto add = [&out](QPoint q) {
        if (!out.contains(q))
            out.append(q);
    };
    const int ax = s.axisX2 < 0 ? sprite.width() : s.axisX2;
    const int ay = s.axisY2 < 0 ? sprite.height() : s.axisY2;
    const int mx = ax - 1 - p.x();
    const int my = ay - 1 - p.y();
    if (s.horizontal)
        add({mx, p.y()});
    if (s.vertical)
        add({p.x(), my});
    if (s.horizontal && s.vertical)
        add({mx, my});
    return out;
}
