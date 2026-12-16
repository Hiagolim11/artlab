#include "PaintCommand.h"

#include <cstring>

#include "Document.h"
#include "Sprite.h"

void copyPixels(QImage& dst, const QImage& patch, QPoint at)
{
    Q_ASSERT(dst.format() == QImage::Format_ARGB32 && patch.format() == QImage::Format_ARGB32);
    const QRect target = QRect(at, patch.size()).intersected(dst.rect());
    if (target.isEmpty())
        return;
    const int sx = target.x() - at.x();
    const int bytes = target.width() * 4;
    for (int y = target.top(); y <= target.bottom(); ++y) {
        const uchar* src = patch.constScanLine(y - at.y()) + sx * 4;
        uchar* out = dst.scanLine(y) + target.x() * 4;
        std::memcpy(out, src, size_t(bytes));
    }
}

PaintCommand::PaintCommand(Document* doc, int layer, int frame, const QRect& rect, QImage before, QImage after,
                           const QString& text, QUndoCommand* parent)
    : QUndoCommand(text, parent)
    , doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , rect_(rect)
    , before_(std::move(before))
    , after_(std::move(after))
{
}

void PaintCommand::undo()
{
    apply(before_);
}

void PaintCommand::redo()
{
    apply(after_);
}

void PaintCommand::apply(const QImage& patch)
{
    QImage& cel = doc_->sprite().ensureCel(layer_, frame_);
    copyPixels(cel, patch, rect_.topLeft());
    doc_->notifyPixelsChanged(layer_, frame_, rect_);
}
