#include "RegionOps.h"

#include "ColorReplace.h"
#include "Outline.h"
#include "Rotate.h"
#include "SelectionShapes.h"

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

// A seleção (já recortada ao sprite) ou o sprite inteiro, sem seleção.
QRegion regionOf(const Document& doc)
{
    return doc.selection().isEmpty() ? QRegion(spriteRect(doc)) : doc.selection();
}

QImage transparent(QSize size)
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(0);
    return img;
}

void clearRegion(QImage& img, const QRegion& region)
{
    for (const QRect& r : region)
        copyPixels(img, transparent(r.size()), r.topLeft());
}

// Copia de `content` (cujo canto fica em `origin`) só os pixels dentro de `region`.
void copyInside(QImage& dst, const QImage& content, QPoint origin, const QRegion& region)
{
    for (const QRect& r : region)
        copyPixels(dst, content.copy(r.translated(-origin)), r.topLeft());
}

// Máscara Grayscale8 (255 onde o alfa > 0) de uma imagem ARGB32.
QImage alphaMask(const QImage& img)
{
    QImage mask(img.size(), QImage::Format_Grayscale8);
    for (int y = 0; y < img.height(); ++y) {
        const QRgb* src = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        uchar* dst = mask.scanLine(y);
        for (int x = 0; x < img.width(); ++x)
            dst[x] = qAlpha(src[x]) > 0 ? 255 : 0;
    }
    return mask;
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
                    const QRegion& selectionBefore, const QRegion& selectionAfter, const QString& text)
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
    const QRegion region = regionOf(doc);
    const Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || frame < 0 || frame >= s.frameCount() || s.cel(layer, frame).isNull())
        return transparent(region.boundingRect().size());
    return maskedCopy(s.cel(layer, frame), region);
}

bool deleteSelection(Document& doc, int layer, int frame)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    QImage after = before;
    const QRegion region = regionOf(doc);
    clearRegion(after, region);
    return pushRegionEdit(doc, layer, frame, before, after, region.boundingRect(), doc.selection(), doc.selection(),
                          tr("Apagar"));
}

bool cutSelection(Document& doc, int layer, int frame, QImage* copied)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    if (copied)
        *copied = copySelection(doc, layer, frame);
    const QImage before = doc.sprite().cel(layer, frame);
    QImage after = before;
    const QRegion region = regionOf(doc);
    clearRegion(after, region);
    return pushRegionEdit(doc, layer, frame, before, after, region.boundingRect(), doc.selection(), doc.selection(),
                          tr("Recortar"));
}

bool flipSelection(Document& doc, int layer, int frame, Qt::Orientation o)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRegion region = regionOf(doc);
    const QRect r = region.boundingRect();
    const bool h = o == Qt::Horizontal;
    const QImage content = maskedCopy(before, region).mirrored(h, !h);
    const QRegion flipped = maskRegion(regionMask(region, r).mirrored(h, !h), r.topLeft());
    QImage after = before;
    clearRegion(after, region);
    copyInside(after, content, r.topLeft(), flipped);
    const QRegion selectionAfter = doc.selection().isEmpty() ? QRegion() : flipped;
    return pushRegionEdit(doc, layer, frame, before, after, r, doc.selection(), selectionAfter,
                          h ? tr("Espelhar horizontal") : tr("Espelhar vertical"));
}

bool rotateSelection(Document& doc, int layer, int frame, bool clockwise)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRegion region = regionOf(doc);
    const QRect r = region.boundingRect();
    const QRect rotatedRect(r.x() + (r.width() - r.height()) / 2, r.y() + (r.height() - r.width()) / 2, r.height(),
                            r.width());
    const QTransform turn = QTransform().rotate(clockwise ? 90 : -90);
    const QImage rotated = maskedCopy(before, region).transformed(turn);
    const QRegion rotatedRegion =
        maskRegion(regionMask(region, r).transformed(turn), rotatedRect.topLeft()).intersected(spriteRect(doc));

    QImage after = before;
    clearRegion(after, region);
    {
        // Por cima (SourceOver): onde o conteúdo girado é transparente, o que estava ali fica.
        QPainter p(&after);
        p.setClipRegion(rotatedRegion);
        p.drawImage(rotatedRect.topLeft(), rotated);
    }
    const QRegion selectionAfter = doc.selection().isEmpty() ? QRegion() : rotatedRegion;
    return pushRegionEdit(doc, layer, frame, before, after, (r | rotatedRect).intersected(spriteRect(doc)),
                          doc.selection(), selectionAfter,
                          clockwise ? tr("Girar 90° horário") : tr("Girar 90° anti-horário"));
}

bool rotateSelectionBy(Document& doc, int layer, int frame, int degrees, RotateMethod method)
{
    if (degrees % 360 == 0 || !doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRegion region = regionOf(doc);
    const QRect r = region.boundingRect();
    if (r.isEmpty())
        return false;
    QPoint offset;
    const QImage rotated = rotatedImage(maskedCopy(before, region), degrees, method, &offset);
    // A forma gira por vizinho mais próximo, com a mesma conta (mesmo tamanho e deslocamento).
    QImage shape(r.size(), QImage::Format_ARGB32);
    shape.fill(0);
    {
        QPainter p(&shape);
        for (const QRect& part : region)
            p.fillRect(part.translated(-r.topLeft()), Qt::white);
    }
    const QPoint origin = r.topLeft() + offset;
    const QRegion rotatedRegion =
        maskRegion(alphaMask(rotatedImage(shape, degrees, RotateMethod::Nearest)), origin).intersected(spriteRect(doc));

    QImage after = before;
    clearRegion(after, region);
    {
        QPainter p(&after);
        p.setClipRegion(rotatedRegion);
        p.drawImage(origin, rotated);
    }
    const QRegion selectionAfter = doc.selection().isEmpty() ? QRegion() : rotatedRegion;
    return pushRegionEdit(doc, layer, frame, before, after,
                          (r | QRect(origin, rotated.size())).intersected(spriteRect(doc)), doc.selection(),
                          selectionAfter, tr("Girar %1°").arg(degrees));
}

bool outlineSelection(Document& doc, int layer, int frame, const OutlineOptions& o)
{
    if (!doc.sprite().isEditable(layer, frame) || doc.sprite().cel(layer, frame).isNull())
        return false;
    const QImage before = doc.sprite().cel(layer, frame);
    const QRegion region = regionOf(doc);
    const QRect area = region.boundingRect();
    if (area.isEmpty())
        return false;
    // Fora do formato conta como transparente, como fora do retângulo.
    QImage source = before.copy();
    clearRegion(source, QRegion(area).subtracted(region));
    const QImage drawn = outlined(source, area, o);
    QImage after = before;
    copyInside(after, drawn, QPoint(0, 0), region);
    return pushRegionEdit(doc, layer, frame, before, after, area, doc.selection(), doc.selection(), tr("Contorno"));
}

int replaceColor(Document& doc, int layer, int frame, const ColorReplaceOptions& o)
{
    const Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || frame < 0 || frame >= s.frameCount())
        return 0;
    const QRegion region = regionOf(doc);
    const QRect area = region.boundingRect();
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
            int n = 0;
            for (const QRect& r : region)
                n += replaceColorIn(after, r, o.from, o.to, o.tolerance);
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
