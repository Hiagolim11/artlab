#include "StrokeSession.h"

#include <QCoreApplication>

#include "Document.h"
#include "LineAlgorithms.h"
#include "PaintCommand.h"
#include "Sprite.h"

StrokeSession::StrokeSession(Document& doc, int layer, int frame, QRgb color, Mode mode)
    : doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , color_(mode == Mode::Erase ? 0u : color)
    , mode_(mode)
{
    const Sprite& s = doc.sprite();
    active_ = layer >= 0 && layer < s.layerCount() && frame >= 0 && frame < s.frameCount()
              && s.layer(layer).visible && !s.layer(layer).locked;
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
    const QRect bounds(QPoint(0, 0), sprite.size());
    QRect changed;
    QImage* cel = nullptr;
    for (const QPoint& p : points) {
        if (!bounds.contains(p))
            continue;
        if (!cel) {
            cel = &sprite.ensureCel(layer_, frame_);
            if (before_.isNull())
                before_ = *cel; // compartilhamento implícito: a cel se separa no primeiro setPixel
        }
        if (cel->pixel(p) == color_)
            continue;
        cel->setPixel(p, color_);
        changed |= QRect(p, QSize(1, 1));
    }
    if (!changed.isEmpty()) {
        dirty_ |= changed;
        doc_.notifyPixelsChanged(layer_, frame_, changed);
    }
}

bool StrokeSession::finish()
{
    if (finished_)
        return false;
    finished_ = true;
    if (!active_ || dirty_.isEmpty())
        return false;
    const QImage& cel = doc_.sprite().cel(layer_, frame_);
    const QString text = mode_ == Mode::Erase ? QCoreApplication::translate("StrokeSession", "Apagar")
                                              : QCoreApplication::translate("StrokeSession", "Pintar");
    doc_.undoStack().push(
        new PaintCommand(&doc_, layer_, frame_, dirty_, before_.copy(dirty_), cel.copy(dirty_), text));
    return true;
}
