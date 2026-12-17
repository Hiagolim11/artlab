#include "RegionOps.h"

#include "ColorReplace.h"
#include "Outline.h"

#include <QCoreApplication>
#include <QPainter>
#include <QTransform>

#include "Document.h"
#include "PaintCommand.h"
#include "SelectionCommand.h"
#include "Sprite.h"

namespace {
QString tr(const char* text)
{
    return QCoreApplication::translate("RegionOps", text);
}

QRect spriteRect(const Document& doc)
{
    return QRect(QPoint(0, 0), doc.sprite().size());
}

QRect regionOf(const Document& doc)
{
    return doc.selection().isEmpty() ? spriteRect(doc) : doc.selection();
}

QImage transparent(QSize size)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(0);
    return img;
}

void clearArea(QImage& img, const QRect& area)
{
    copyPixels(img, transparent(area.size()), area.topLeft());
}

QRect diffRect(const QImage& a, const QImage& b, const QRect& area)
{
    QRect changed;
    const QRect r = area.intersected(a.rect());
    for (int y = r.top(); y <= r.bottom(); ++y) {
        const QRgb* la = reinterpret_cast<const QRgb*>(a.constScanLine(y));
        const QRgb* lb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for (int x = r.left(); x <= r.right(); ++x)
            if (la[x] != lb[x])
                changed |= QRect(x, y, 1, 1);
    }
    return changed;
}
} // namespace

bool pushRegionEdit(Document& doc, int layer, int frame, const QImage& before, const QImage& after, const QRect& area,
                    const QRect& selectionBefore, const QRect& selectionAfter, const QString& text)
{
    const QRect changed = diffRect(before, after, area);
    if (changed.isEmpty() && selectionBefore == selectionAfter)
        return false;
    auto* cmd = new QUndoCommand(text);
    if (!changed.isEmpty())
        new PaintCommand(&doc, layer, frame, changed, before.copy(changed), after.copy(changed), text, cmd);
    if (selectionBefore != selectionAfter)
        new SelectionCommand(&doc, selectionBefore, selectionAfter, cmd);
    doc.undoStack().push(cmd);
    return true;
}

QImage copySelection(const Document& doc, int layer, int frame)
{
    const QRect area = regionOf(doc);
    const Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || frame < 0 || frame >= s.frameCount() || s.cel(layer, frame).isNull())
        return transparent(area.size());
    return s.cel(layer, frame).copy(area);
}

bool deleteSelection(Document& doc, int layer, int frame)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    QImage after = before;
    const QRect area = regionOf(doc);
    clearArea(after, area);
    return pushRegionEdit(doc, layer, frame, before, after, area, doc.selection(), doc.selection(), tr("Apagar"));
}

bool cutSelection(Document& doc, int layer, int frame, QImage* copied)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    if (copied)
        *copied = copySelection(doc, layer, frame);
    const QImage before = doc.sprite().cel(layer, frame);
    QImage after = before;
    const QRect area = regionOf(doc);
    clearArea(after, area);
    return pushRegionEdit(doc, layer, frame, before, after, area, doc.selection(), doc.selection(), tr("Recortar"));
}

bool flipSelection(Document& doc, int layer, int frame, Qt::Orientation o)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRect area = regionOf(doc);
    QImage after = before;
    copyPixels(after, before.copy(area).mirrored(o == Qt::Horizontal, o == Qt::Vertical), area.topLeft());
    return pushRegionEdit(doc, layer, frame, before, after, area, doc.selection(), doc.selection(),
                          o == Qt::Horizontal ? tr("Espelhar horizontal") : tr("Espelhar vertical"));
}

bool rotateSelection(Document& doc, int layer, int frame, bool clockwise)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRect r = regionOf(doc);
    const QRect rotatedRect(r.x() + (r.width() - r.height()) / 2, r.y() + (r.height() - r.width()) / 2, r.height(),
                            r.width());
    const QImage rotated = before.copy(r).transformed(QTransform().rotate(clockwise ? 90 : -90));

    QImage after = before;
    clearArea(after, r);
    {
        QPainter p(&after);
        p.drawImage(rotatedRect.topLeft(), rotated);
    }
    const QRect selectionAfter =
        doc.selection().isEmpty() ? QRect() : rotatedRect.intersected(spriteRect(doc));
    return pushRegionEdit(doc, layer, frame, before, after, (r | rotatedRect).intersected(spriteRect(doc)),
                          doc.selection(), selectionAfter,
                          clockwise ? tr("Girar 90° horário") : tr("Girar 90° anti-horário"));
}

bool outlineSelection(Document& doc, int layer, int frame, const OutlineOptions& o)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRect area = regionOf(doc).intersected(spriteRect(doc));
    if (area.isEmpty())
        return false;
    const QImage after = outlined(before, area, o);
    return pushRegionEdit(doc, layer, frame, before, after, area, doc.selection(), doc.selection(), tr("Contorno"));
}

int replaceColor(Document& doc, int layer, int frame, const ColorReplaceOptions& o)
{
    const Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || frame < 0 || frame >= s.frameCount())
        return 0;
    const QRect area = regionOf(doc).intersected(spriteRect(doc));
    if (area.isEmpty())
        return 0;

    const int firstLayer = o.scope == ReplaceScope::Sprite ? 0 : layer;
    const int lastLayer = o.scope == ReplaceScope::Sprite ? s.layerCount() - 1 : layer;
    const int firstFrame = o.scope == ReplaceScope::Cel ? frame : 0;
    const int lastFrame = o.scope == ReplaceScope::Cel ? frame : s.frameCount() - 1;

    const QString text = tr("Trocar cor");
    auto* cmd = new QUndoCommand(text);
    int total = 0;
    for (int l = firstLayer; l <= lastLayer; ++l) {
        for (int f = firstFrame; f <= lastFrame; ++f) {
            if (!s.isEditable(l, f) || s.cel(l, f).isNull())
                continue;
            const QImage before = s.cel(l, f);
            QImage after = before.copy();
            const int n = replaceColorIn(after, area, o.from, o.to, o.tolerance);
            if (n == 0)
                continue;
            const QRect changed = diffRect(before, after, area);
            new PaintCommand(&doc, l, f, changed, before.copy(changed), after.copy(changed), text, cmd);
            total += n;
        }
    }
    if (total == 0) {
        delete cmd;
        return 0;
    }
    doc.undoStack().push(cmd);
    return total;
}
