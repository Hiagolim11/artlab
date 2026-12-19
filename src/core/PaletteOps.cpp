#include "PaletteOps.h"

#include <QUndoCommand>

#include "Document.h"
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
