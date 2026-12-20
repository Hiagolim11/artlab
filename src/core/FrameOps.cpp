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

// Deixa `links` do tamanho de `cels` (0 = sem ligação), para editar os dois juntos.
void alignLinks(LayerData& layer)
{
    layer.links.resize(layer.cels.size(), 0);
}

int newLinkId(const LayerData& layer)
{
    return layer.links.empty() ? 1 : *std::max_element(layer.links.begin(), layer.links.end()) + 1;
}

// Quadros válidos, ordenados e sem repetir; vazio se algum for inválido.
QList<int> cleanFrames(const Document& doc, QList<int> frames)
{
    std::sort(frames.begin(), frames.end());
    frames.erase(std::unique(frames.begin(), frames.end()), frames.end());
    for (int f : frames)
        if (!validFrame(doc, f))
            return {};
    return frames;
}

} // namespace

SpriteStructure beginStructureEdit(Document& doc)
{
    return beginEdit(doc);
}

void pushStructureEdit(Document& doc, SpriteStructure before, SpriteStructure after, const QString& text)
{
    push(doc, std::move(before), std::move(after), text);
}

int addFrame(Document& doc, int after, bool duplicate)
{
    if (!validFrame(doc, after) || doc.sprite().frameCount() >= Sprite::kMaxFrames)
        return -1;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    const int index = after + 1;
    next.frames.insert(next.frames.begin() + index, next.frames[size_t(after)]);
    shiftTagsForInsert(next.tags, index);
    if (next.skeleton)
        next.skeleton->baseFrame = skeletonBaseAfterInsert(next.skeleton->baseFrame, index);
    for (LayerData& layer : next.layers) {
        alignLinks(layer);
        layer.cels.insert(layer.cels.begin() + index, duplicate ? layer.cels[size_t(after)] : QImage());
        layer.links.insert(layer.links.begin() + index, 0);
    }
    push(doc, std::move(before), std::move(next), duplicate ? tr("Duplicar quadro") : tr("Novo quadro"));
    return index;
}

int addLinkedFrame(Document& doc, int after)
{
    if (!validFrame(doc, after) || doc.sprite().frameCount() >= Sprite::kMaxFrames)
        return -1;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    const int index = after + 1;
    next.frames.insert(next.frames.begin() + index, next.frames[size_t(after)]);
    shiftTagsForInsert(next.tags, index);
    if (next.skeleton)
        next.skeleton->baseFrame = skeletonBaseAfterInsert(next.skeleton->baseFrame, index);
    for (LayerData& layer : next.layers) {
        alignLinks(layer);
        int& id = layer.links[size_t(after)];
        if (id == 0)
            id = newLinkId(layer);
        const int linkId = id;
        layer.cels.insert(layer.cels.begin() + index, layer.cels[size_t(after)]);
        layer.links.insert(layer.links.begin() + index, linkId);
    }
    push(doc, std::move(before), std::move(next), tr("Duplicar quadro ligado"));
    return index;
}

bool linkCels(Document& doc, int layer, const QList<int>& frames)
{
    const QList<int> list = cleanFrames(doc, frames);
    if (list.size() < 2 || !doc.sprite().isEditable(layer, list.first()))
        return false;
    bool allLinked = true;
    for (int f : list)
        allLinked = allLinked && doc.sprite().sameCel(layer, list.first(), f);
    if (allLinked)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    LayerData& data = next.layers[size_t(layer)];
    alignLinks(data);
    const int id = newLinkId(data);
    const QImage image = data.cels[size_t(list.first())];
    // Quadros que estavam ligados a um dos escolhidos (fora da lista) continuam no grupo antigo, com a imagem antiga.
    for (int f : list) {
        data.links[size_t(f)] = id;
        data.cels[size_t(f)] = image;
    }
    push(doc, std::move(before), std::move(next), tr("Ligar cels"));
    return true;
}

bool unlinkCels(Document& doc, int layer, const QList<int>& frames)
{
    const QList<int> list = cleanFrames(doc, frames);
    // A camada de tilemap tem uma imagem só para todos os quadros: não se desliga.
    if (list.isEmpty() || !doc.sprite().isEditable(layer, list.first()) || doc.sprite().layer(layer).isTilemap())
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    LayerData& data = next.layers[size_t(layer)];
    alignLinks(data);
    bool changed = false;
    for (int f : list)
        if (data.links[size_t(f)] != 0 && doc.sprite().linkedFrames(layer, f).size() > 1) {
            data.links[size_t(f)] = 0;
            changed = true;
        }
    if (!changed)
        return false;
    push(doc, std::move(before), std::move(next), tr("Desligar cels"));
    return true;
}

bool deleteFrame(Document& doc, int frame)
{
    if (!validFrame(doc, frame) || doc.sprite().frameCount() < 2)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.frames.erase(next.frames.begin() + frame);
    shiftTagsForErase(next.tags, frame);
    if (next.skeleton)
        next.skeleton->baseFrame =
            skeletonBaseAfterErase(next.skeleton->baseFrame, frame, int(next.frames.size()));
    for (LayerData& layer : next.layers) {
        alignLinks(layer);
        layer.cels.erase(layer.cels.begin() + frame);
        layer.links.erase(layer.links.begin() + frame);
    }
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
    if (next.skeleton)
        next.skeleton->baseFrame = skeletonBaseAfterMove(next.skeleton->baseFrame, from, to);
    for (LayerData& layer : next.layers) {
        alignLinks(layer);
        move(layer.cels);
        move(layer.links);
    }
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

bool setSlices(Document& doc, std::vector<SpriteSlice> slices, const QString& text)
{
    const QSize size = doc.sprite().size();
    std::vector<SpriteSlice> clean;
    for (SpriteSlice& slice : slices) {
        if (int(clean.size()) >= kMaxSlices)
            break;
        std::optional<SpriteSlice> s = clampSlice(std::move(slice), size);
        if (!s)
            continue;
        if (s->name.trimmed().isEmpty())
            s->name = tr("Slice %1").arg(clean.size() + 1);
        clean.push_back(std::move(*s));
    }
    if (clean == doc.sprite().slices())
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.slices = std::move(clean);
    push(doc, std::move(before), std::move(next), text);
    return true;
}

bool setSkeleton(Document& doc, std::optional<SpriteSkeleton> skeleton, const QString& text)
{
    if (skeleton)
        clampSkeleton(*skeleton, doc.sprite().size(), doc.sprite().frameCount());
    if (skeleton == doc.sprite().skeleton())
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.skeleton = std::move(skeleton);
    push(doc, std::move(before), std::move(next), text);
    return true;
}

bool setPaletteVariants(Document& doc, std::vector<PaletteVariant> variants, const QString& text)
{
    std::vector<PaletteVariant> clean;
    for (PaletteVariant& v : variants) {
        if (int(clean.size()) >= kMaxPaletteVariants)
            break;
        PaletteVariant c = cleanVariant(std::move(v));
        if (c.name.trimmed().isEmpty())
            c.name = tr("Variação %1").arg(clean.size() + 1);
        clean.push_back(std::move(c));
    }
    if (clean == doc.sprite().paletteVariants())
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.paletteVariants = std::move(clean);
    push(doc, std::move(before), std::move(next), text);
    return true;
}

bool setPaletteLinked(Document& doc, bool on)
{
    if (doc.sprite().paletteLinked() == on)
        return false;
    SpriteStructure before = beginEdit(doc);
    SpriteStructure next = before;
    next.paletteLinked = on;
    push(doc, std::move(before), std::move(next), tr("Paleta ligada ao desenho"));
    return true;
}
