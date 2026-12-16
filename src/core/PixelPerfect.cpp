#include "PixelPerfect.h"

#include <cstdlib>

std::optional<QPoint> PixelPerfectFilter::add(QPoint c)
{
    if (b_ && *b_ == c)
        return std::nullopt;
    if (a_ && b_) {
        const QPoint a = *a_;
        const QPoint b = *b_;
        const bool diagonal = std::abs(a.x() - c.x()) == 1 && std::abs(a.y() - c.y()) == 1;
        const bool alignedWithA = b.x() == a.x() || b.y() == a.y();
        const bool alignedWithC = b.x() == c.x() || b.y() == c.y();
        if (diagonal && alignedWithA && alignedWithC) {
            b_ = c; // o caminho passa a ser a, c
            return b;
        }
    }
    a_ = b_;
    b_ = c;
    return std::nullopt;
}

void PixelPerfectFilter::reset()
{
    a_.reset();
    b_.reset();
}
