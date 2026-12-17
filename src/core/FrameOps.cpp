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
    shiftTagsForInsert(next.tags, index);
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
    shiftTagsForErase(next.tags, frame);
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

namespace {

// Valida a faixa e a sobreposição (ignorando a tag `self`). Mensagem em error.
bool validTag(const Document& doc, const FrameTag& tag, int self, QString* error)
{
    if (tag.from < 0 || tag.to < tag.from || tag.to >= doc.sprite().frameCount()) {
        if (error)
            *error = tr("Escolha quadros que existem.");
        return false;
    }
    const std::vector<FrameTag>& tags = doc.sprite().tags();
    const int other = overlappingTag(tags, tag.from, tag.to, self);
    if (other >= 0) {
        if (error)
            *error = tr("Esses quadros já têm a tag \"%1\".").arg(tags[size_t(other)].name);
        return false;
    }
    return true;
}

// Ordena por from e devolve onde a tag `name`/`from` foi parar.
int sortTags(std::vector<FrameTag>& tags, int from)
{
    std::stable_sort(tags.begin(), tags.end(), [](const FrameTag& a, const FrameTag& b) { return a.from < b.from; });
    for (int i = 0; i < int(tags.size()); ++i)
        if (tags[size_t(i)].from == from)
            return i;
    return -1;
}

} // namespace

int addTag(Document& doc, FrameTag tag, QString* error)
{
    if (!validTag(doc, tag, -1, error))
        return -1;
    if (tag.name.trimmed().isEmpty())
        tag.name = tr("Tag %1").arg(doc.sprite().tags().size() + 1);
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.tags.push_back(tag);
    const int index = sortTags(next.tags, tag.from);
    push(doc, std::move(before), std::move(next), tr("Nova tag"));
    return index;
}

bool setTag(Document& doc, int index, FrameTag tag, QString* error)
{
    const std::vector<FrameTag>& tags = doc.sprite().tags();
    if (index < 0 || index >= int(tags.size()) || !validTag(doc, tag, index, error))
        return false;
    if (tag.name.trimmed().isEmpty())
        tag.name = tags[size_t(index)].name;
    if (tags[size_t(index)] == tag)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.tags[size_t(index)] = tag;
    sortTags(next.tags, tag.from);
    push(doc, std::move(before), std::move(next), tr("Editar tag"));
    return true;
}

bool removeTag(Document& doc, int index)
{
    if (index < 0 || index >= int(doc.sprite().tags().size()))
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.tags.erase(next.tags.begin() + index);
    push(doc, std::move(before), std::move(next), tr("Apagar tag"));
    return true;
}
