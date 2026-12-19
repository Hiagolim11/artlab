#include "CanvasOps.h"

#include "Document.h"
#include "Sprite.h"

#include <QCoreApplication>
#include <QPainter>
#include <QUndoCommand>

#include <functional>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("CanvasOps", text);
}

struct SizedStructure
{
    QSize size;
    SpriteStructure structure;
};

// Troca tamanho, camadas e quadros entre dois retratos.
class SizedCommand : public QUndoCommand
{
public:
    SizedCommand(Document* doc, SizedStructure before, SizedStructure after, const QString& text)
        : QUndoCommand(text)
        , doc_(doc)
        , before_(std::move(before))
        , after_(std::move(after))
    {
    }

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

private:
    void apply(const SizedStructure& s)
    {
        doc_->sprite().restoreSized(s.size, s.structure);
        doc_->setSelection(QRect());
        doc_->notifySizeChanged();
        doc_->notifyLayersChanged();
        doc_->notifyFramesChanged();
    }

    Document* doc_;
    SizedStructure before_;
    SizedStructure after_;
};

bool validSize(QSize size)
{
    return size.width() >= 1 && size.height() >= 1 && size.width() <= Sprite::kMaxSize
           && size.height() <= Sprite::kMaxSize;
}

// Aplica convert a cada cel não nula e convertSlice a cada slice (nullopt = some), e empurra o comando.
// Valida o tamanho e o limite de pixels antes.
bool transform(Document& doc, QSize size, const QString& text, QString* error,
               const std::function<QImage(const QImage&)>& convert,
               const std::function<std::optional<SpriteSlice>(const SpriteSlice&)>& convertSlice)
{
    const Sprite& sprite = doc.sprite();
    if (size == sprite.size())
        return false;
    if (!validSize(size)) {
        if (error)
            *error = tr("Tamanho inválido: use de 1 a %1 px.").arg(Sprite::kMaxSize);
        return false;
    }
    qint64 cels = 0;
    for (int l = 0; l < sprite.layerCount(); ++l)
        for (int f = 0; f < sprite.frameCount(); ++f)
            cels += sprite.cel(l, f).isNull() ? 0 : 1;
    if (cels * size.width() * size.height() > Sprite::kMaxProjectPixels) {
        if (error)
            *error = tr("O projeto ficaria grande demais (mais de %1 milhões de pixels).")
                         .arg(Sprite::kMaxProjectPixels / 1000000);
        return false;
    }

    doc.notifyStructureAboutToChange();
    SizedStructure before{doc.sprite().size(), doc.sprite().structureSnapshot()};
    SizedStructure after{size, before.structure};
    for (LayerData& layer : after.structure.layers)
        for (QImage& cel : layer.cels)
            if (!cel.isNull())
                cel = convert(cel);
    std::vector<SpriteSlice> slices;
    for (const SpriteSlice& slice : after.structure.slices)
        if (std::optional<SpriteSlice> s = convertSlice(slice))
            slices.push_back(std::move(*s));
    after.structure.slices = std::move(slices);
    doc.undoStack().push(new SizedCommand(&doc, std::move(before), std::move(after), text));
    return true;
}

} // namespace

QPoint canvasOffset(QSize from, QSize to, CanvasAnchor anchor)
{
    return QPoint((to.width() - from.width()) * anchor.column / 2, (to.height() - from.height()) * anchor.row / 2);
}

bool resizeCanvas(Document& doc, QSize size, CanvasAnchor anchor, QString* error)
{
    const QPoint offset = canvasOffset(doc.sprite().size(), size, anchor);
    return transform(doc, size, tr("Tamanho da tela"), error, [&](const QImage& cel) {
        QImage out(size, QImage::Format_ARGB32);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(offset, cel);
        return out;
    }, [&](const SpriteSlice& slice) { return moveSlice(slice, offset, size); });
}

bool scaleSprite(Document& doc, QSize size, QString* error)
{
    return transform(doc, size, tr("Redimensionar sprite"), error, [&](const QImage& cel) {
        return cel.scaled(size, Qt::IgnoreAspectRatio, Qt::FastTransformation).convertToFormat(QImage::Format_ARGB32);
    }, [&, from = doc.sprite().size()](const SpriteSlice& slice) {
        return clampSlice(scaleSlice(slice, from, size), size);
    });
}
