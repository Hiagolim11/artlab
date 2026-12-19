#include "Gradient.h"

#include "Document.h"
#include "FloodFill.h"
#include "PaintCommand.h"
#include "SelectionShapes.h"
#include "ShapeAlgorithms.h"
#include "Sprite.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>

namespace {

// Valor da matriz de Bayer size×size (size potência de 2) no ponto: 0 … size² − 1.
int bayerValue(int x, int y, int size)
{
    if (size <= 1)
        return 0;
    const int half = size / 2;
    const int qx = (x % size) / half;
    const int qy = (y % size) / half;
    static const int corner[2][2] = {{0, 2}, {3, 1}}; // [qy][qx]
    return 4 * bayerValue(x % half, y % half, half) + corner[qy][qx];
}

int ditherSize(GradientDither dither)
{
    switch (dither) {
    case GradientDither::Bayer2:
        return 2;
    case GradientDither::Bayer4:
        return 4;
    case GradientDither::Bayer8:
        return 8;
    case GradientDither::Smooth:
        break;
    }
    return 0;
}

int mix(int a, int b, double t)
{
    return std::clamp(int(std::lround(a + (b - a) * t)), 0, 255);
}

} // namespace

double gradientPosition(QPoint pixel, QPoint from, QPoint to, GradientShape shape)
{
    // Os centros dos pixels somam 0,5 a todos e se cancelam nas diferenças.
    const double dx = to.x() - from.x();
    const double dy = to.y() - from.y();
    const double length2 = dx * dx + dy * dy;
    if (length2 <= 0)
        return 0;
    const double px = pixel.x() - from.x();
    const double py = pixel.y() - from.y();
    const double t = shape == GradientShape::Linear ? (px * dx + py * dy) / length2
                                                    : std::sqrt((px * px + py * py) / length2);
    return std::clamp(t, 0.0, 1.0);
}

QRgb gradientColor(double position, QPoint pixel, QRgb a, QRgb b, GradientDither dither)
{
    const int size = ditherSize(dither);
    if (size == 0)
        return qRgba(mix(qRed(a), qRed(b), position), mix(qGreen(a), qGreen(b), position),
                     mix(qBlue(a), qBlue(b), position), mix(qAlpha(a), qAlpha(b), position));
    const int x = ((pixel.x() % size) + size) % size;
    const int y = ((pixel.y() % size) + size) % size;
    const double threshold = (bayerValue(x, y, size) + 0.5) / (size * size);
    return position > threshold ? b : a;
}

GradientSession::GradientSession(Document& doc, int layer, int frame, QPoint start, QRgb a, QRgb b,
                                 const GradientOptions& options)
    : doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , start_(start)
    , a_(a)
    , b_(b)
    , options_(options)
{
    const Sprite& sprite = doc.sprite();
    const QRect bounds(QPoint(0, 0), sprite.size());
    if (!sprite.isEditable(layer, frame) || !bounds.contains(start))
        return;
    hadCel_ = !sprite.cel(layer, frame).isNull();
    original_ = sprite.cel(layer, frame);
    QImage source = original_;
    if (source.isNull()) {
        source = QImage(sprite.size(), QImage::Format_ARGB32);
        source.fill(0);
    }
    mask_ = fillMask(source, start, options.tolerance, options.contiguous);
    const QRegion selection = doc.selection();
    const QImage selected = selection.isEmpty() ? QImage() : regionMask(selection, bounds);
    const int w = sprite.width();
    for (int y = 0; y < sprite.height(); ++y) {
        const uchar* inside = selected.isNull() ? nullptr : selected.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            uint8_t& m = mask_[size_t(y) * size_t(w) + size_t(x)];
            if (m && inside && !inside[x])
                m = 0;
            if (m)
                area_ |= QRect(x, y, 1, 1);
        }
    }
    active_ = !area_.isEmpty();
}

GradientSession::~GradientSession()
{
    cancel();
}

QRgb GradientSession::originalPixel(int x, int y) const
{
    return original_.isNull() ? 0u : original_.pixel(x, y);
}

void GradientSession::update(QPoint end, bool constrain)
{
    if (!active_ || done_)
        return;
    if (constrain)
        end = constrainLineEnd(start_, end);
    QImage& cel = doc_.sprite().ensureCel(layer_, frame_);
    const int w = cel.width();
    const bool drawing = end != start_;
    for (int y = area_.top(); y <= area_.bottom(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(cel.scanLine(y));
        for (int x = area_.left(); x <= area_.right(); ++x) {
            if (!mask_[size_t(y) * size_t(w) + size_t(x)])
                continue;
            const QPoint p(x, y);
            line[x] = drawing ? gradientColor(gradientPosition(p, start_, end, options_.shape), p, a_, b_, options_.dither)
                              : originalPixel(x, y);
        }
    }
    doc_.notifyPixelsChanged(layer_, frame_, area_);
}

void GradientSession::restore()
{
    if (doc_.sprite().cel(layer_, frame_).isNull())
        return;
    if (!hadCel_) {
        doc_.sprite().setCel(layer_, frame_, QImage());
        return;
    }
    QImage& cel = doc_.sprite().ensureCel(layer_, frame_);
    for (int y = area_.top(); y <= area_.bottom(); ++y)
        for (int x = area_.left(); x <= area_.right(); ++x)
            cel.setPixel(x, y, originalPixel(x, y));
}

bool GradientSession::commit()
{
    if (!active_ || done_)
        return false;
    done_ = true;
    const QImage& cel = doc_.sprite().cel(layer_, frame_);
    QRect changed;
    if (!cel.isNull())
        for (int y = area_.top(); y <= area_.bottom(); ++y)
            for (int x = area_.left(); x <= area_.right(); ++x)
                if (cel.pixel(x, y) != originalPixel(x, y))
                    changed |= QRect(x, y, 1, 1);
    if (changed.isEmpty()) {
        restore();
        doc_.notifyPixelsChanged(layer_, frame_, area_);
        return false;
    }
    QImage before = original_.isNull() ? QImage(changed.size(), QImage::Format_ARGB32) : original_.copy(changed);
    if (original_.isNull())
        before.fill(0);
    doc_.undoStack().push(new PaintCommand(&doc_, layer_, frame_, changed, before, cel.copy(changed),
                                           QCoreApplication::translate("GradientSession", "Degradê")));
    return true;
}

void GradientSession::cancel()
{
    if (!active_ || done_)
        return;
    done_ = true;
    restore();
    doc_.notifyPixelsChanged(layer_, frame_, area_);
}
