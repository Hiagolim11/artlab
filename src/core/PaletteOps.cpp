#include "PaletteOps.h"

#include <QCoreApplication>
#include <QSet>
#include <QUndoCommand>

#include "ColorReplace.h"
#include "Document.h"
#include "FrameOps.h"
#include "PaintCommand.h"
#include "Sprite.h"

namespace {

class PaletteCommand : public QUndoCommand
{
public:
    PaletteCommand(Document* doc, QList<QRgb> before, QList<QRgb> after, const QString& text)
        : QUndoCommand(text)
        , doc_(doc)
        , before_(std::move(before))
        , after_(std::move(after))
    {
    }

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

private:
    void apply(const QList<QRgb>& colors)
    {
        doc_->sprite().palette().setColors(colors);
        doc_->notifyPaletteChanged();
    }

    Document* doc_;
    QList<QRgb> before_;
    QList<QRgb> after_;
};

// Retângulo dos pixels diferentes entre duas imagens do mesmo tamanho (vazio se iguais).
QRect changedRect(const QImage& a, const QImage& b)
{
    QRect r;
    for (int y = 0; y < a.height(); ++y) {
        const auto* la = reinterpret_cast<const QRgb*>(a.constScanLine(y));
        const auto* lb = reinterpret_cast<const QRgb*>(b.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            if (la[x] != lb[x])
                r |= QRect(x, y, 1, 1);
    }
    return r;
}

} // namespace

bool setPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text)
{
    const QList<QRgb>& current = doc.sprite().palette().colors();
    if (colors.size() > kMaxPaletteColors || colors == current)
        return false;
    doc.undoStack().push(new PaletteCommand(&doc, current, colors, text));
    return true;
}

int addPaletteColors(Document& doc, const QList<QRgb>& colors, const QString& text)
{
    QList<QRgb> next = doc.sprite().palette().colors();
    int added = 0;
    for (QRgb c : colors) {
        if (next.size() >= kMaxPaletteColors)
            break;
        if (next.contains(c))
            continue;
        next.append(c);
        ++added;
    }
    if (added > 0)
        setPaletteColors(doc, next, text);
    return added;
}

bool editPaletteColor(Document& doc, int index, QRgb color)
{
    const QString text = QCoreApplication::translate("PaletteOps", "Editar cor");
    const Sprite& sprite = doc.sprite();
    const QList<QRgb>& colors = sprite.palette().colors();
    if (index < 0 || index >= colors.size() || colors.at(index) == color)
        return false;
    const QRgb old = colors.at(index);
    QList<QRgb> next = colors;
    next[index] = color;
    // Sem ligação, ou cor transparente (o vazio do desenho não é dessa cor; alfa 0 nunca troca): só a paleta.
    if (!sprite.paletteLinked() || qAlpha(old) == 0)
        return setPaletteColors(doc, next, text);

    // Cels a trocar, uma vez cada (quadros ligados apontam para a mesma imagem), antes de mudar qualquer uma.
    QList<QPair<int, int>> cels;
    QSet<const QImage*> seen;
    for (int l = 0; l < sprite.layerCount(); ++l) {
        if (sprite.isGroup(l) || sprite.layer(l).isReference())
            continue;
        for (int f = 0; f < sprite.frameCount(); ++f) {
            const QImage& cel = sprite.cel(l, f);
            if (cel.isNull() || seen.contains(&cel))
                continue;
            seen.insert(&cel);
            cels.append({l, f});
        }
    }
    std::vector<PaletteVariant> variants = sprite.paletteVariants();
    for (PaletteVariant& v : variants)
        for (ColorSwap& s : v.swaps)
            if (s.from == old)
                s.from = color;

    doc.undoStack().beginMacro(text);
    for (const auto& [l, f] : cels) {
        const QImage before = doc.sprite().cel(l, f).convertToFormat(QImage::Format_ARGB32);
        QImage after = before.copy();
        if (replaceColorIn(after, after.rect(), old, color, 0) == 0)
            continue;
        const QRect rect = changedRect(before, after);
        doc.undoStack().push(new PaintCommand(&doc, l, f, rect, before.copy(rect), after.copy(rect), text));
    }
    setPaletteVariants(doc, std::move(variants), text);
    setPaletteColors(doc, next, text);
    doc.undoStack().endMacro();
    return true;
}
