#include "FrameOps.h"

#include <QCoreApplication>
#include <QUndoCommand>

#include <algorithm>

#include "Document.h"
#include "Sprite.h"

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("FrameOps", text);
}

// Troca camadas, quadros e cels entre dois retratos.
class StructureCommand : public QUndoCommand
{
public:
    static constexpr int kDurationId = 0x46445531; // "FDU1"

    StructureCommand(Document* doc, SpriteStructure before, SpriteStructure after, const QString& text,
                     QList<int> durationFrames = {})
        : QUndoCommand(text)
        , doc_(doc)
        , before_(std::move(before))
        , after_(std::move(after))
        , durationFrames_(std::move(durationFrames))
    {
    }

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

    int id() const override { return durationFrames_.isEmpty() ? -1 : kDurationId; }

    bool mergeWith(const QUndoCommand* other) override
    {
        auto* o = static_cast<const StructureCommand*>(other);
        if (o->durationFrames_ != durationFrames_)
            return false;
        after_ = o->after_;
        return true;
    }

private:
    void apply(const SpriteStructure& s)
    {
        doc_->sprite().restoreStructure(s);
        doc_->notifyLayersChanged();
        doc_->notifyFramesChanged();
    }

    Document* doc_;
    SpriteStructure before_;
    SpriteStructure after_;
    QList<int> durationFrames_;
};

bool validFrame(const Document& doc, int frame)
{
    return frame >= 0 && frame < doc.sprite().frameCount();
}

SpriteStructure beginEdit(Document& doc)
{
    doc.notifyStructureAboutToChange();
    return doc.sprite().structureSnapshot();
}

void push(Document& doc, SpriteStructure before, SpriteStructure after, const QString& text,
          QList<int> durationFrames = {})
{
    doc.undoStack().push(
        new StructureCommand(&doc, std::move(before), std::move(after), text, std::move(durationFrames)));
}

} // namespace

int addFrame(Document& doc, int after, bool duplicate)
{
    if (!validFrame(doc, after) || doc.sprite().frameCount() >= Sprite::kMaxFrames)
        return -1;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    const int index = after + 1;
    next.frames.insert(next.frames.begin() + index, next.frames[size_t(after)]);
    for (LayerData& layer : next.layers)
        layer.cels.insert(layer.cels.begin() + index, duplicate ? layer.cels[size_t(after)] : QImage());
    push(doc, std::move(before), std::move(next), duplicate ? tr("Duplicar quadro") : tr("Novo quadro"));
    return index;
}

bool deleteFrame(Document& doc, int frame)
{
    if (!validFrame(doc, frame) || doc.sprite().frameCount() < 2)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.frames.erase(next.frames.begin() + frame);
    for (LayerData& layer : next.layers)
        layer.cels.erase(layer.cels.begin() + frame);
    push(doc, std::move(before), std::move(next), tr("Apagar quadro"));
    return true;
}

bool moveFrame(Document& doc, int from, int to)
{
    if (!validFrame(doc, from) || !validFrame(doc, to) || from == to)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    auto move = [from, to](auto& v) {
        auto item = std::move(v[size_t(from)]);
        v.erase(v.begin() + from);
        v.insert(v.begin() + to, std::move(item));
    };
    move(next.frames);
    for (LayerData& layer : next.layers)
        move(layer.cels);
    push(doc, std::move(before), std::move(next), tr("Mover quadro"));
    return true;
}

bool setFrameDuration(Document& doc, const QList<int>& frames, int ms)
{
    if (frames.isEmpty())
        return false;
    ms = std::clamp(ms, kMinFrameMs, kMaxFrameMs);
    bool changes = false;
    for (int f : frames) {
        if (!validFrame(doc, f))
            return false;
        changes = changes || doc.sprite().frame(f).durationMs != ms;
    }
    if (!changes)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    for (int f : frames)
        next.frames[size_t(f)].durationMs = ms;
    QList<int> sorted = frames;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    push(doc, std::move(before), std::move(next), tr("Duração do quadro"), sorted);
    return true;
}
