#pragma once

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>

#include <array>

// Zoom inteiro (1×–64×) e deslocamento do canvas na tela.
class ViewTransform
{
public:
    static constexpr std::array<int, 12> kZoomSteps{1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
    static constexpr int kFitMargin = 16;

    int zoom() const { return zoom_; }
    QPointF offset() const { return offset_; } // posição na tela do canto do pixel (0, 0)
    void setZoom(int z);
    void setOffset(QPointF o) { offset_ = o; }

    QPoint widgetToPixel(QPointF w) const;
    QRectF pixelRectToWidget(const QRect& px) const;

    void zoomAt(QPointF anchor, int newZoom);
    int stepZoom(int direction) const;
    void fit(QSize sprite, QSize widget);
    void center(QSize sprite, QSize widget);

private:
    int zoom_ = 8;
    QPointF offset_;
};
