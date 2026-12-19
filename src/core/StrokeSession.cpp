#include "StrokeSession.h"

#include <QCoreApplication>

#include "Document.h"
#include "LineAlgorithms.h"
#include "PaintCommand.h"
#include "Sprite.h"

StrokeSession::StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode,
                             const StrokeOptions& options)
    : doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , color_(mode == Mode::Erase ? 0u : color)
    , mode_(mode)
    , options_(options)
    , pixelPerfect_(mode == Mode::Paint && options.brush.pixelPerfect && options.brush.size == 1
                    && options.brush.shape != BrushShape::Custom)
{
    active_ = doc.sprite().isEditable(layer, frame);
}

StrokeSession::~StrokeSession()
{
    // Um traço interrompido ainda entra no histórico, para poder ser desfeito.
    if (!finished_)
        finish();
}

void StrokeSession::addPoint(QPoint pixel)
{
    if (!active_ || finished_)
        return;
    const QList<QPoint> points = hasLast_ ? linePoints(last_, pixel) : QList<QPoint>{pixel};
    hasLast_ = true;
    last_ = pixel;

    Sprite& sprite = doc_.sprite();
    QRect changed;
    QImage* cel = nullptr;
    auto celForWriting = [&]() -> QImage& {
        if (!cel) {
            if (before_.isNull())
                hadCel_ = !sprite.cel(layer_, frame_).isNull();
            cel = &sprite.ensureCel(layer_, frame_);
            if (before_.isNull())
                before_ = *cel; // compartilhamento implícito: a cel se separa na primeira escrita
        }
        return *cel;
    };

    const Ink ink = mode_ == Mode::Erase ? Ink::Normal : options_.ink;
    BrushOptions brush = options_.brush;
    if (mode_ == Mode::Erase)
        brush.imageUsesColor = true; // a borracha apaga o formato do pincel personalizado
    for (const QPoint& p : points) {
        if (pixelPerfect_) {
            if (const std::optional<QPoint> corner = filter_.add(p); corner && !before_.isNull()) {
                // Desfaz o canto em "L": o pixel (e as cópias espelhadas) volta ao que era antes do traço.
                for (const QPoint& q : brushPixels({*corner}, options_.brush, options_.symmetry, sprite.size(), options_.wrap)) {
                    QImage& img = celForWriting();
                    const QRgb original = before_.pixel(q);
                    if (img.pixel(q) != original) {
                        img.setPixel(q, original);
                        changed |= QRect(q, QSize(1, 1));
                    }
                }
            }
        }
        for (const BrushDab& dab : brushDabs({p}, brush, options_.symmetry, sprite.size(), options_.wrap, color_)) {
            const QPoint q = dab.pixel;
            QRgb target = dab.color;
            if (ink == Ink::Dither && !ditherHit(q))
                continue;
            if (ink == Ink::Shade) {
                // Parte da cor de antes do traço: cada pixel anda uma vez só, e cel vazia não muda.
                const QImage& current = sprite.cel(layer_, frame_);
                const QRgb original = !before_.isNull() ? before_.pixel(q) : current.isNull() ? 0u : current.pixel(q);
                const std::optional<QRgb> shaded = shadeColor(original, sprite.palette().colors(), options_.shadeStep);
                if (!shaded || current.pixel(q) == *shaded)
                    continue;
                target = *shaded;
            }
            QImage& img = celForWriting();
            if (img.pixel(q) == target)
                continue;
            img.setPixel(q, target);
            changed |= QRect(q, QSize(1, 1));
        }
    }
    if (!changed.isEmpty()) {
        dirty_ |= changed;
        doc_.notifyPixelsChanged(layer_, frame_, changed);
    }
}

void StrokeSession::cancel()
{
    if (finished_)
        return;
    finished_ = true;
    if (!active_ || before_.isNull())
        return;
    doc_.sprite().setCel(layer_, frame_, hadCel_ ? before_ : QImage());
    if (!dirty_.isEmpty())
        doc_.notifyPixelsChanged(layer_, frame_, dirty_);
}

bool StrokeSession::finish()
{
    if (finished_)
        return false;
    finished_ = true;
    if (!active_ || dirty_.isEmpty())
        return false;
    const QImage& cel = doc_.sprite().cel(layer_, frame_);
    const QString text = mode_ == Mode::Erase       ? QCoreApplication::translate("StrokeSession", "Apagar")
                         : options_.ink == Ink::Shade ? QCoreApplication::translate("StrokeSession", "Sombrear")
                                                      : QCoreApplication::translate("StrokeSession", "Pintar");
    doc_.undoStack().push(
        new PaintCommand(&doc_, layer_, frame_, dirty_, before_.copy(dirty_), cel.copy(dirty_), text));
    return true;
}
