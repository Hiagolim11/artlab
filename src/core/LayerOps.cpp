#include "LayerOps.h"

#include <QCoreApplication>
#include <QPainter>
#include <QRegularExpression>
#include <QUndoCommand>

#include <algorithm>
#include <map>
#include <utility>

#include "Document.h"
#include "Sprite.h"

namespace {

using Layers = std::vector<LayerData>;

QString tr(const char* text)
{
    return QCoreApplication::translate("LayerOps", text);
}

// Troca todas as camadas entre dois retratos.
class LayersCommand : public QUndoCommand
{
public:
    static constexpr int kOpacityId = 0x4c4f5031; // "LOP1"

    LayersCommand(Document* doc, Layers before, Layers after, const QString& text, int opacityLayer = -1)
        : QUndoCommand(text)
        , doc_(doc)
        , before_(std::move(before))
        , after_(std::move(after))
        , opacityLayer_(opacityLayer)
    {
    }

    void undo() override { apply(before_); }
    void redo() override { apply(after_); }

    int id() const override { return opacityLayer_ >= 0 ? kOpacityId : -1; }

    bool mergeWith(const QUndoCommand* other) override
    {
        auto* o = static_cast<const LayersCommand*>(other);
        if (o->opacityLayer_ != opacityLayer_)
            return false;
        after_ = o->after_;
        return true;
    }

private:
    void apply(const Layers& layers)
    {
        doc_->sprite().restoreLayers(layers);
        doc_->notifyLayersChanged();
    }

    Document* doc_;
    Layers before_;
    Layers after_;
    int opacityLayer_;
};

bool validLayer(const Document& doc, int layer)
{
    return layer >= 0 && layer < doc.sprite().layerCount();
}

// Avisa que a estrutura vai mudar (o canvas confirma o que estiver em andamento) e tira o retrato.
Layers beginEdit(Document& doc)
{
    doc.notifyStructureAboutToChange();
    return doc.sprite().layersSnapshot();
}

void push(Document& doc, Layers before, Layers after, const QString& text, int opacityLayer = -1)
{
    doc.undoStack().push(new LayersCommand(&doc, std::move(before), std::move(after), text, opacityLayer));
}

QString nextLayerName(const Sprite& sprite)
{
    const QString format = tr("Camada %1");
    const int at = format.indexOf(QStringLiteral("%1"));
    const QRegularExpression re(QStringLiteral("^%1(\\d+)%2$")
                                    .arg(QRegularExpression::escape(format.left(at)),
                                         QRegularExpression::escape(format.mid(at + 2))));
    int highest = 0;
    bool found = false;
    for (int i = 0; i < sprite.layerCount(); ++i) {
        const auto m = re.match(sprite.layer(i).name);
        if (!m.hasMatch())
            continue;
        bool ok = false;
        const int n = m.captured(1).toInt(&ok);
        if (ok) {
            highest = std::max(highest, n);
            found = true;
        }
    }
    return format.arg(found ? highest + 1 : sprite.layerCount() + 1);
}

// --- Grupos num retrato (sempre normalizado: as camadas do grupo logo abaixo da linha dele).

bool isGroupRow(const Layers& l, int i)
{
    return i >= 0 && i < int(l.size()) && l[size_t(i)].info.group;
}

bool isMember(const Layers& l, int i)
{
    return i >= 0 && i < int(l.size()) && !l[size_t(i)].info.group && l[size_t(i)].info.groupId > 0;
}

// Linha do grupo da camada i (membro), ou -1.
int headerOf(const Layers& l, int i)
{
    if (!isMember(l, i))
        return -1;
    for (int j = i + 1; j < int(l.size()); ++j)
        if (l[size_t(j)].info.group)
            return l[size_t(j)].info.groupId == l[size_t(i)].info.groupId ? j : -1;
    return -1;
}

// A unidade que se move junto: o grupo inteiro [mais baixa, linha] ou só a camada.
std::pair<int, int> unitOf(const Layers& l, int i)
{
    if (isMember(l, i)) {
        const int h = headerOf(l, i);
        if (h >= 0) {
            int b = h;
            while (b > 0 && isMember(l, b - 1) && l[size_t(b - 1)].info.groupId == l[size_t(h)].info.groupId)
                --b;
            return {b, h};
        }
    }
    if (isGroupRow(l, i)) {
        int b = i;
        while (b > 0 && isMember(l, b - 1) && l[size_t(b - 1)].info.groupId == l[size_t(i)].info.groupId)
            --b;
        return {b, i};
    }
    return {i, i};
}

int newGroupId(const Layers& l)
{
    int highest = 0;
    for (const LayerData& d : l)
        highest = std::max(highest, d.info.groupId);
    return highest + 1;
}

QString nextGroupName(const Layers& l)
{
    int groups = 0;
    for (const LayerData& d : l)
        groups += d.info.group ? 1 : 0;
    return tr("Grupo %1").arg(groups + 1);
}

bool hasGroups(const Layers& l)
{
    return std::any_of(l.begin(), l.end(), [](const LayerData& d) { return d.info.group; });
}

// Tira [b, t] de l e devolve os pedaços.
Layers takeRange(Layers& l, int b, int t)
{
    Layers out(std::make_move_iterator(l.begin() + b), std::make_move_iterator(l.begin() + t + 1));
    l.erase(l.begin() + b, l.begin() + t + 1);
    return out;
}

void insertRange(Layers& l, int at, Layers range)
{
    l.insert(l.begin() + at, std::make_move_iterator(range.begin()), std::make_move_iterator(range.end()));
}

// Mesmo conteúdo visível, camada por camada (imagens comparadas pela identidade dos dados): mover não mudou nada.
bool sameOrder(const Layers& a, const Layers& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        const LayerInfo& x = a[i].info;
        const LayerInfo& y = b[i].info;
        if (x.name != y.name || x.visible != y.visible || x.locked != y.locked || x.opacityPercent != y.opacityPercent
            || x.blend != y.blend || x.group != y.group || x.groupId != y.groupId
            || x.referenceImage.cacheKey() != y.referenceImage.cacheKey() || a[i].links != b[i].links
            || a[i].cels.size() != b[i].cels.size())
            return false;
        for (size_t f = 0; f < a[i].cels.size(); ++f)
            if (a[i].cels[f].cacheKey() != b[i].cels[f].cacheKey())
                return false;
    }
    return true;
}

} // namespace

int addLayer(Document& doc, int above)
{
    Sprite& s = doc.sprite();
    if (above < -1 || above >= s.layerCount() || s.layerCount() >= Sprite::kMaxLayers)
        return -1;
    Layers before = beginEdit(doc);
    Layers after = before;
    LayerData data;
    data.info.name = nextLayerName(s);
    data.cels.resize(size_t(s.frameCount()));
    int index = above + 1;
    if (isGroupRow(after, above)) {
        index = above; // com o grupo selecionado, entra no topo do grupo
        data.info.groupId = after[size_t(above)].info.groupId;
    } else if (isMember(after, above)) {
        data.info.groupId = after[size_t(above)].info.groupId;
    }
    after.insert(after.begin() + index, std::move(data));
    push(doc, std::move(before), std::move(after), tr("Nova camada"));
    return index;
}

int addGroup(Document& doc, int layer)
{
    Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || s.layerCount() >= Sprite::kMaxLayers || s.isGroup(layer)
        || s.layer(layer).groupId > 0)
        return -1;
    Layers before = beginEdit(doc);
    Layers after = before;
    LayerData header;
    header.info.name = nextGroupName(after);
    header.info.group = true;
    header.info.groupId = newGroupId(after);
    header.cels.resize(size_t(s.frameCount()));
    after[size_t(layer)].info.groupId = header.info.groupId;
    after.insert(after.begin() + layer + 1, std::move(header));
    push(doc, std::move(before), std::move(after), tr("Novo grupo"));
    return layer + 1;
}

int addReferenceLayer(Document& doc, const QImage& image, const QString& name)
{
    Sprite& s = doc.sprite();
    if (image.isNull() || s.layerCount() >= Sprite::kMaxLayers)
        return -1;
    Layers before = beginEdit(doc);
    Layers after = before;
    LayerData data;
    data.info.name = name.trimmed().isEmpty() ? tr("Referência") : name.trimmed();
    data.info.referenceImage = image.convertToFormat(QImage::Format_ARGB32);
    data.info.opacityPercent = 60;
    data.cels.resize(size_t(s.frameCount()));
    after.insert(after.begin(), std::move(data));
    push(doc, std::move(before), std::move(after), tr("Nova camada de referência"));
    return 0;
}

int duplicateLayer(Document& doc, int layer)
{
    if (!validLayer(doc, layer))
        return -1;
    Layers before = doc.sprite().layersSnapshot();
    const auto [b, t] = isGroupRow(before, layer) ? unitOf(before, layer) : std::pair{layer, layer};
    if (doc.sprite().layerCount() + (t - b + 1) > Sprite::kMaxLayers)
        return -1;
    before = beginEdit(doc);
    Layers after = before;
    Layers copy(after.begin() + b, after.begin() + t + 1);
    copy.back().info.name = tr("%1 cópia").arg(copy.back().info.name);
    if (b != t) { // o grupo inteiro, com outro número
        const int id = newGroupId(after);
        for (LayerData& d : copy)
            d.info.groupId = id;
    }
    insertRange(after, t + 1, std::move(copy));
    push(doc, std::move(before), std::move(after), tr("Duplicar camada"));
    return t + 1 + (t - b);
}

bool deleteLayer(Document& doc, int layer)
{
    if (!validLayer(doc, layer) || doc.sprite().layerCount() < 2)
        return false;
    const Sprite& s = doc.sprite();
    int drawable = 0; // sempre sobra ao menos uma camada que não é linha de grupo
    for (int i = 0; i < s.layerCount(); ++i)
        drawable += (!s.isGroup(i) && i != layer) ? 1 : 0;
    if (drawable == 0)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    if (isGroupRow(after, layer)) { // apagar o grupo desfaz o grupo; as camadas ficam
        const auto [b, t] = unitOf(after, layer);
        for (int i = b; i < t; ++i)
            after[size_t(i)].info.groupId = 0;
    }
    after.erase(after.begin() + layer);
    push(doc, std::move(before), std::move(after), tr("Apagar camada"));
    return true;
}

bool renameLayer(Document& doc, int layer, const QString& name)
{
    const QString trimmed = name.trimmed();
    if (!validLayer(doc, layer) || trimmed.isEmpty() || trimmed == doc.sprite().layer(layer).name)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    after[size_t(layer)].info.name = trimmed;
    push(doc, std::move(before), std::move(after), tr("Renomear camada"));
    return true;
}

int moveLayerTo(Document& doc, int from, int to)
{
    if (!validLayer(doc, from) || !validLayer(doc, to) || from == to)
        return -1;
    Layers after = doc.sprite().layersSnapshot();
    const Layers original = after;
    int result = to;
    if (!hasGroups(after)) {
        LayerData moved = std::move(after[size_t(from)]);
        after.erase(after.begin() + from);
        after.insert(after.begin() + to, std::move(moved));
    } else if (isGroupRow(after, from)) {
        // O grupo vai inteiro. Subindo, a linha fica onde estava `to`; descendo, o grupo fica logo abaixo dele.
        const auto [b, t] = unitOf(after, from);
        if (to >= b && to <= t)
            return -1;
        const int size = t - b + 1;
        Layers block = takeRange(after, b, t);
        int at = to > t ? to - size + 1 : to;
        at = std::clamp(at, 0, int(after.size()));
        // Não entra noutro grupo: pula ele inteiro.
        if (isMember(after, at - 1) && (isMember(after, at) || isGroupRow(after, at))
            && after[size_t(at - 1)].info.groupId == after[size_t(at)].info.groupId) {
            const auto [ob, ot] = unitOf(after, at - 1);
            at = to > t ? ot + 1 : ob;
        }
        insertRange(after, at, std::move(block));
        result = at + size - 1;
    } else {
        LayerData moved = std::move(after[size_t(from)]);
        const int oldGroup = moved.info.groupId;
        after.erase(after.begin() + from);
        const int at = std::clamp(to, 0, int(after.size()));
        const bool aboveInGroup = isGroupRow(after, at) || isMember(after, at);
        const int aboveId = aboveInGroup ? after[size_t(at)].info.groupId : 0;
        int id = 0;
        if (aboveInGroup) {
            if (isMember(after, at - 1) && after[size_t(at - 1)].info.groupId == aboveId)
                id = aboveId; // entre camadas do grupo
            else if (isGroupRow(after, at))
                id = aboveId; // logo abaixo de um grupo vazio
            else
                id = oldGroup == aboveId ? aboveId : 0; // na borda de baixo: fica como estava
        }
        moved.info.groupId = id;
        after.insert(after.begin() + at, std::move(moved));
        result = at;
    }
    if (sameOrder(original, after))
        return -1;
    Layers before = beginEdit(doc);
    push(doc, std::move(before), std::move(after), tr("Mover camada"));
    return result;
}

bool moveLayer(Document& doc, int from, int to)
{
    return moveLayerTo(doc, from, to) >= 0;
}

int moveLayerStep(Document& doc, int layer, int delta)
{
    if (!validLayer(doc, layer) || (delta != 1 && delta != -1))
        return -1;
    Layers after = doc.sprite().layersSnapshot();
    const int n = int(after.size());
    int result = -1;
    if (isGroupRow(after, layer)) {
        const auto [b, t] = unitOf(after, layer);
        const int neighbor = delta > 0 ? t + 1 : b - 1;
        if (neighbor < 0 || neighbor >= n)
            return -1;
        const auto [ob, ot] = unitOf(after, neighbor); // a camada vizinha, ou o grupo vizinho inteiro
        const int otherSize = ot - ob + 1;
        if (delta > 0) {
            Layers other = takeRange(after, ob, ot);
            insertRange(after, b, std::move(other));
            result = t + otherSize;
        } else {
            Layers block = takeRange(after, b, t);
            insertRange(after, ob, std::move(block));
            result = t - otherSize;
        }
    } else if (isMember(after, layer)) {
        const auto [b, t] = unitOf(after, layer);
        if (delta > 0) {
            if (layer + 1 == t) { // logo abaixo da linha do grupo: sai por cima
                after[size_t(layer)].info.groupId = 0;
                std::swap(after[size_t(layer)], after[size_t(t)]);
            } else {
                std::swap(after[size_t(layer)], after[size_t(layer + 1)]);
            }
            result = layer + 1;
        } else if (layer == b) { // a mais baixa: sai por baixo, no mesmo lugar
            after[size_t(layer)].info.groupId = 0;
            result = layer;
        } else {
            std::swap(after[size_t(layer)], after[size_t(layer - 1)]);
            result = layer - 1;
        }
    } else {
        const int neighbor = layer + delta;
        if (neighbor < 0 || neighbor >= n)
            return -1;
        if (delta > 0 && (isMember(after, neighbor) || isGroupRow(after, neighbor))) {
            after[size_t(layer)].info.groupId = after[size_t(neighbor)].info.groupId; // entra por baixo
            result = layer;
        } else if (delta < 0 && isGroupRow(after, neighbor)) {
            after[size_t(layer)].info.groupId = after[size_t(neighbor)].info.groupId; // entra por cima
            std::swap(after[size_t(layer)], after[size_t(neighbor)]);
            result = neighbor;
        } else {
            std::swap(after[size_t(layer)], after[size_t(neighbor)]);
            result = neighbor;
        }
    }
    Layers before = beginEdit(doc);
    push(doc, std::move(before), std::move(after), tr("Mover camada"));
    return result;
}

bool setLayerVisible(Document& doc, int layer, bool visible)
{
    if (!validLayer(doc, layer) || doc.sprite().layer(layer).visible == visible)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    after[size_t(layer)].info.visible = visible;
    push(doc, std::move(before), std::move(after), visible ? tr("Mostrar camada") : tr("Ocultar camada"));
    return true;
}

bool setLayerLocked(Document& doc, int layer, bool locked)
{
    if (!validLayer(doc, layer) || doc.sprite().layer(layer).locked == locked)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    after[size_t(layer)].info.locked = locked;
    push(doc, std::move(before), std::move(after), locked ? tr("Travar camada") : tr("Destravar camada"));
    return true;
}

bool setLayerOpacity(Document& doc, int layer, int percent)
{
    percent = std::clamp(percent, 0, 100);
    if (!validLayer(doc, layer) || doc.sprite().layer(layer).opacityPercent == percent)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    after[size_t(layer)].info.opacityPercent = percent;
    push(doc, std::move(before), std::move(after), tr("Opacidade da camada"), layer);
    return true;
}

namespace {

// Depois de mesclar, dois quadros da camada de baixo só continuam ligados se já eram ligados e
// receberam a mesma coisa de cima (a mesma cel ligada, ou nada).
std::vector<int> mergedLinks(const LayerData& lower, const LayerData& upper)
{
    const size_t n = lower.cels.size();
    if (lower.links.size() != n)
        return {};
    const bool upperLinked = upper.links.size() == n;
    std::map<std::pair<int, long long>, int> groups;
    std::vector<int> links(n, 0);
    for (size_t f = 0; f < n; ++f) {
        if (lower.links[f] <= 0)
            continue;
        long long key;
        if (upperLinked && upper.links[f] > 0)
            key = upper.links[f];
        else if (upper.cels[f].isNull())
            key = 0;
        else
            key = -1 - static_cast<long long>(f); // cel própria em cima: só combina com ela mesma
        auto [it, added] = groups.try_emplace({lower.links[f], key}, int(groups.size()) + 1);
        links[f] = it->second;
    }
    return links;
}

} // namespace

bool setLayerBlend(Document& doc, int layer, BlendMode mode)
{
    if (!validLayer(doc, layer) || doc.sprite().layer(layer).blend == mode)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    after[size_t(layer)].info.blend = mode;
    push(doc, std::move(before), std::move(after), tr("Modo de mistura"));
    return true;
}

bool mergeLayerDown(Document& doc, int layer)
{
    const Sprite& s = doc.sprite();
    if (!validLayer(doc, layer) || layer == 0 || s.layer(layer).locked || s.layer(layer - 1).locked
        || s.layer(layer).isReference() || s.layer(layer - 1).isReference() || s.isGroup(layer)
        || s.isGroup(layer - 1) || s.layer(layer).groupId != s.layer(layer - 1).groupId
        || s.layer(layer).isTilemap() || s.layer(layer - 1).isTilemap())
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    const LayerData& upper = after[size_t(layer)];
    LayerData& lower = after[size_t(layer - 1)];
    for (size_t f = 0; f < upper.cels.size(); ++f) {
        const QImage& top = upper.cels[f];
        if (top.isNull())
            continue;
        QImage& bottom = lower.cels[f];
        if (bottom.isNull()) {
            bottom = QImage(s.size(), QImage::Format_ARGB32);
            bottom.fill(Qt::transparent);
        }
        QPainter p(&bottom);
        p.setCompositionMode(compositionMode(upper.info.blend));
        p.setOpacity(upper.info.opacityPercent / 100.0);
        p.drawImage(0, 0, top);
    }
    lower.links = mergedLinks(lower, upper);
    after.erase(after.begin() + layer);
    push(doc, std::move(before), std::move(after), tr("Mesclar com a de baixo"));
    return true;
}
