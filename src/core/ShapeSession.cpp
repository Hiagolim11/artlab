#include "ShapeSession.h"

#include <QCoreApplication>

#include "Brush.h"
#include "Document.h"
#include "LineAlgorithms.h"
#include "PaintCommand.h"
#include "ShapeAlgorithms.h"
#include "Sprite.h"

ShapeSession::ShapeSession(Document& doc, int layer, int frame, QRgb color, const ShapeOptions& options)
    : doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , color_(color)
    , options_(options)
    , active_(doc.sprite().isEditable(layer, frame))
{
    if (active_) {
        hadCel_ = !doc.sprite().cel(layer, frame).isNull();
        original_ = doc.sprite().cel(layer, frame);
    }
}

ShapeSession::~ShapeSession()
{
    cancel();
}

QList<QPoint> ShapeSession::shapePoints(QPoint from, QPoint to, bool constrain) const
{
    switch (options_.kind) {
    case ShapeKind::Line:
        return linePoints(from, constrain ? constrainLineEnd(from, to) : to);
    case ShapeKind::Rectangle:
        return rectanglePoints(constrain ? constrainSquare(from, to) : rectFromCorners(from, to), options_.filled);
    case ShapeKind::Ellipse:
        return ellipsePoints(constrain ? constrainSquare(from, to) : rectFromCorners(from, to), options_.filled);
    }
    return {};
}

void ShapeSession::restorePreview()
{
    if (preview_.isEmpty())
        return;
    QImage& cel = doc_.sprite().ensureCel(layer_, frame_);
    for (int y = preview_.top(); y <= preview_.bottom(); ++y)
        for (int x = preview_.left(); x <= preview_.right(); ++x)
            cel.setPixel(x, y, original_.isNull() ? 0u : original_.pixel(x, y));
}

void ShapeSession::update(QPoint from, QPoint to, bool constrain)
{
    if (!active_ || done_)
        return;
    Sprite& sprite = doc_.sprite();
    const QRect old = preview_;
    restorePreview();
    preview_ = QRect();

    const QList<BrushDab> targets = brushDabs(shapePoints(from, to, constrain), options_.stroke.brush,
                                              options_.stroke.symmetry, sprite.size(), options_.stroke.wrap, color_);
    if (!targets.isEmpty()) {
        QImage& cel = sprite.ensureCel(layer_, frame_);
        for (const BrushDab& d : targets) {
            cel.setPixel(d.pixel, d.color);
            preview_ |= QRect(d.pixel, QSize(1, 1));
        }
    }
    const QRect changed = old | preview_;
    if (!changed.isEmpty())
        doc_.notifyPixelsChanged(layer_, frame_, changed);
}

bool ShapeSession::commit()
{
    if (!active_ || done_)
        return false;
    done_ = true;
    if (preview_.isEmpty())
        return false;

    const QImage& cel = doc_.sprite().cel(layer_, frame_);
    QRect changed;
    for (int y = preview_.top(); y <= preview_.bottom(); ++y)
        for (int x = preview_.left(); x <= preview_.right(); ++x)
            if (cel.pixel(x, y) != (original_.isNull() ? 0u : original_.pixel(x, y)))
                changed |= QRect(x, y, 1, 1);
    if (changed.isEmpty())
        return false;

    QImage before = original_.isNull() ? QImage(changed.size(), QImage::Format_ARGB32) : original_.copy(changed);
    if (original_.isNull())
        before.fill(0);
    const char* text = options_.kind == ShapeKind::Line        ? "Linha"
                       : options_.kind == ShapeKind::Rectangle ? "Retângulo"
                                                               : "Elipse";
    doc_.undoStack().push(new PaintCommand(&doc_, layer_, frame_, changed, before, cel.copy(changed),
                                           QCoreApplication::translate("ShapeSession", text)));
    return true;
}

void ShapeSession::cancel()
{
    if (!active_ || done_)
        return;
    done_ = true;
    const QRect old = preview_;
    restorePreview();
    preview_ = QRect();
    if (!hadCel_)
        doc_.sprite().setCel(layer_, frame_, QImage());
    if (!old.isEmpty())
        doc_.notifyPixelsChanged(layer_, frame_, old);
}
