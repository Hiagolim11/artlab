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
    const int index = above + 1;
    after.insert(after.begin() + index, std::move(data));
    push(doc, std::move(before), std::move(after), tr("Nova camada"));
    return index;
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
    if (!validLayer(doc, layer) || doc.sprite().layerCount() >= Sprite::kMaxLayers)
        return -1;
    Layers before = beginEdit(doc);
    Layers after = before;
    LayerData copy = after[size_t(layer)];
    copy.info.name = tr("%1 cópia").arg(copy.info.name);
    after.insert(after.begin() + layer + 1, std::move(copy));
    push(doc, std::move(before), std::move(after), tr("Duplicar camada"));
    return layer + 1;
}

bool deleteLayer(Document& doc, int layer)
{
    if (!validLayer(doc, layer) || doc.sprite().layerCount() < 2)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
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

bool moveLayer(Document& doc, int from, int to)
{
    if (!validLayer(doc, from) || !validLayer(doc, to) || from == to)
        return false;
    Layers before = beginEdit(doc);
    Layers after = before;
    LayerData moved = std::move(after[size_t(from)]);
    after.erase(after.begin() + from);
    after.insert(after.begin() + to, std::move(moved));
    push(doc, std::move(before), std::move(after), tr("Mover camada"));
    return true;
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
        || s.layer(layer).isReference() || s.layer(layer - 1).isReference())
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
