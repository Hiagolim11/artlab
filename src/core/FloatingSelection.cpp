#include "FloatingSelection.h"

#include <QCoreApplication>
#include <QPainter>

#include "Document.h"
#include "PaintCommand.h"
#include "RegionOps.h"
#include "SelectionShapes.h"
#include "Sprite.h"

FloatingSelection::FloatingSelection(Document& doc, int layer, int frame)
    : doc_(doc)
    , layer_(layer)
    , frame_(frame)
    , selectionBefore_(doc.selection())
{
}

std::unique_ptr<FloatingSelection> FloatingSelection::lift(Document& doc, int layer, int frame)
{
    const Sprite& sprite = doc.sprite();
    if (!sprite.isEditable(layer, frame) || sprite.cel(layer, frame).isNull())
        return nullptr;
    std::unique_ptr<FloatingSelection> f(new FloatingSelection(doc, layer, frame));
    const QRegion region = doc.selection().isEmpty() ? QRegion(QRect(QPoint(0, 0), sprite.size())) : doc.selection();
    const QRect area = region.boundingRect();
    f->original_ = sprite.cel(layer, frame);
    f->content_ = maskedCopy(f->original_, region);
    f->base_ = f->original_;
    for (const QRect& r : region) {
        QImage hole(r.size(), QImage::Format_ARGB32);
        hole.fill(0);
        copyPixels(f->base_, hole, r.topLeft());
    }
    f->source_ = area;
    f->pos_ = area.topLeft();
    f->shape_ = region.translated(-area.topLeft());
    f->trackSelection_ = !doc.selection().isEmpty();
    f->render(area);
    return f;
}

std::unique_ptr<FloatingSelection> FloatingSelection::paste(Document& doc, int layer, int frame, const QImage& image,
                                                            QPoint topLeft)
{
    const Sprite& sprite = doc.sprite();
    if (!sprite.isEditable(layer, frame) || image.isNull())
        return nullptr;
    std::unique_ptr<FloatingSelection> f(new FloatingSelection(doc, layer, frame));
    f->isPaste_ = true;
    f->hadCel_ = !sprite.cel(layer, frame).isNull();
    if (f->hadCel_) {
        f->original_ = sprite.cel(layer, frame);
    } else {
        f->original_ = QImage(sprite.size(), QImage::Format_ARGB32);
        f->original_.fill(0);
    }
    f->base_ = f->original_;
    f->content_ = image.convertToFormat(QImage::Format_ARGB32);
    f->pos_ = topLeft;
    f->shape_ = QRegion(f->content_.rect());
    f->trackSelection_ = true;
    f->render(QRect());
    return f;
}

FloatingSelection::~FloatingSelection()
{
    if (!done_)
        commit();
}

void FloatingSelection::render(const QRect& previous)
{
    const QRect bounds(QPoint(0, 0), doc_.sprite().size());
    QImage& cel = doc_.sprite().ensureCel(layer_, frame_);
    const QRect old = previous.intersected(bounds);
    if (!old.isEmpty())
        copyPixels(cel, base_.copy(old), old.topLeft());
    const QRect now = rect().intersected(bounds);
    if (!now.isEmpty()) {
        QPainter p(&cel);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.drawImage(pos_, content_);
    }
    if (trackSelection_)
        doc_.setSelection(shape_.translated(pos_)); // recortada ao sprite; a original fica em shape_
    const QRect changed = old | now;
    if (!changed.isEmpty())
        doc_.notifyPixelsChanged(layer_, frame_, changed);
}

void FloatingSelection::moveTo(QPoint topLeft)
{
    if (done_ || topLeft == pos_)
        return;
    const QRect previous = rect();
    pos_ = topLeft;
    render(previous);
}

bool FloatingSelection::commit()
{
    if (done_)
        return false;
    done_ = true;
    const QRect bounds(QPoint(0, 0), doc_.sprite().size());
    const QImage after = doc_.sprite().cel(layer_, frame_);
    const QRegion selectionAfter = doc_.selection();
    // A cel volta ao original e o comando, ao ser empilhado, reaplica o resultado.
    copyPixels(doc_.sprite().ensureCel(layer_, frame_), original_, QPoint(0, 0));
    doc_.setSelection(selectionBefore_);
    const QString text = isPaste_ ? QCoreApplication::translate("FloatingSelection", "Colar")
                                  : QCoreApplication::translate("FloatingSelection", "Mover");
    const bool pushed = pushRegionEdit(doc_, layer_, frame_, original_, after, (source_ | rect()).intersected(bounds),
                                       selectionBefore_, selectionAfter, text);
    if (!pushed && !hadCel_)
        doc_.sprite().setCel(layer_, frame_, QImage());
    doc_.notifyPixelsChanged(layer_, frame_, (source_ | rect()).intersected(bounds));
    return pushed;
}

void FloatingSelection::cancel()
{
    if (done_)
        return;
    done_ = true;
    const QRect bounds(QPoint(0, 0), doc_.sprite().size());
    if (hadCel_)
        copyPixels(doc_.sprite().ensureCel(layer_, frame_), original_, QPoint(0, 0));
    else
        doc_.sprite().setCel(layer_, frame_, QImage());
    doc_.setSelection(selectionBefore_);
    doc_.notifyPixelsChanged(layer_, frame_, (source_ | rect()).intersected(bounds));
}
