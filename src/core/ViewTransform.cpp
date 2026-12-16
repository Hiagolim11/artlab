#include "ViewTransform.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

void ViewTransform::setZoom(int z)
{
    zoom_ = std::clamp(z, kZoomSteps.front(), kZoomSteps.back());
}

QPoint ViewTransform::widgetToPixel(QPointF w) const
{
    const QPointF p = (w - offset_) / zoom_;
    return QPoint(qFloor(p.x()), qFloor(p.y()));
}

QRectF ViewTransform::pixelRectToWidget(const QRect& px) const
{
    return QRectF(offset_ + QPointF(px.topLeft()) * zoom_, QSizeF(px.size()) * zoom_);
}

void ViewTransform::zoomAt(QPointF anchor, int newZoom)
{
    const QPointF spritePos = (anchor - offset_) / zoom_;
    setZoom(newZoom);
    offset_ = anchor - spritePos * zoom_;
}

int ViewTransform::stepZoom(int direction) const
{
    if (direction > 0) {
        for (int step : kZoomSteps)
            if (step > zoom_)
                return step;
        return kZoomSteps.back();
    }
    for (auto it = kZoomSteps.rbegin(); it != kZoomSteps.rend(); ++it)
        if (*it < zoom_)
            return *it;
    return kZoomSteps.front();
}

void ViewTransform::fit(QSize sprite, QSize widget)
{
    const int availW = widget.width() - 2 * kFitMargin;
    const int availH = widget.height() - 2 * kFitMargin;
    int best = kZoomSteps.front();
    for (int step : kZoomSteps)
        if (sprite.width() * step <= availW && sprite.height() * step <= availH)
            best = step;
    setZoom(best);
    center(sprite, widget);
}

void ViewTransform::center(QSize sprite, QSize widget)
{
    offset_ = QPointF(std::floor((widget.width() - sprite.width() * zoom_) / 2.0),
                      std::floor((widget.height() - sprite.height() * zoom_) / 2.0));
}
