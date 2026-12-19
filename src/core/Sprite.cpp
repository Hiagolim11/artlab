#include "Sprite.h"

#include <QCoreApplication>

#include <map>
#include <unordered_map>

Sprite::Sprite(QSize size)
    : size_(size)
    , palette_(Palette::defaultPalette())
{
}

Sprite::Sprite(const Sprite& other)
    : size_(other.size_)
    , layers_(other.layers_)
    , frames_(other.frames_)
    , palette_(other.palette_)
    , onion_(other.onion_)
    , tags_(other.tags_)
{
    restoreLayers(other.layersSnapshot());
}

Sprite& Sprite::operator=(const Sprite& other)
{
    if (this != &other) {
        Sprite copy(other);
        *this = std::move(copy);
    }
    return *this;
}

std::unique_ptr<Sprite> Sprite::create(int width, int height)
{
    if (width < 1 || height < 1 || width > kMaxSize || height > kMaxSize)
        return nullptr;
    std::unique_ptr<Sprite> s(new Sprite(QSize(width, height)));
    s->frames_.push_back(FrameInfo{});
    s->addLayer(QCoreApplication::translate("Sprite", "Camada 1"));
    return s;
}

LayerInfo& Sprite::layer(int i)
{
    Q_ASSERT(i >= 0 && i < layerCount());
    return layers_[size_t(i)];
}

const LayerInfo& Sprite::layer(int i) const
{
    Q_ASSERT(i >= 0 && i < layerCount());
    return layers_[size_t(i)];
}

FrameInfo& Sprite::frame(int i)
{
    Q_ASSERT(i >= 0 && i < frameCount());
    return frames_[size_t(i)];
}

const FrameInfo& Sprite::frame(int i) const
{
    Q_ASSERT(i >= 0 && i < frameCount());
    return frames_[size_t(i)];
}

int Sprite::addLayer(const QString& name)
{
    LayerInfo info;
    info.name = name;
    layers_.push_back(info);
    std::vector<std::shared_ptr<QImage>> row;
    for (size_t f = 0; f < frames_.size(); ++f)
        row.push_back(std::make_shared<QImage>());
    cels_.push_back(std::move(row));
    return layerCount() - 1;
}

int Sprite::addFrame(int durationMs)
{
    frames_.push_back(FrameInfo{durationMs});
    for (auto& row : cels_)
        row.push_back(std::make_shared<QImage>());
    return frameCount() - 1;
}

bool Sprite::validCel(int layer, int frame) const
{
    return layer >= 0 && layer < layerCount() && frame >= 0 && frame < frameCount();
}

const QImage& Sprite::cel(int layer, int frame) const
{
    Q_ASSERT(validCel(layer, frame));
    return *cels_[size_t(layer)][size_t(frame)];
}

QImage& Sprite::ensureCel(int layer, int frame)
{
    Q_ASSERT(validCel(layer, frame));
    QImage& img = *cels_[size_t(layer)][size_t(frame)];
    if (img.isNull()) {
        img = QImage(size_, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
    }
    return img;
}

bool Sprite::setCel(int layer, int frame, QImage image)
{
    if (!validCel(layer, frame))
        return false;
    if (!image.isNull()) {
        if (image.size() != size_)
            return false;
        if (image.format() != QImage::Format_ARGB32)
            image = image.convertToFormat(QImage::Format_ARGB32);
    }
    *cels_[size_t(layer)][size_t(frame)] = std::move(image);
    return true;
}

QList<int> Sprite::linkedFrames(int layer, int frame) const
{
    if (!validCel(layer, frame))
        return {};
    const auto& row = cels_[size_t(layer)];
    const QImage* mine = row[size_t(frame)].get();
    QList<int> out;
    for (size_t f = 0; f < row.size(); ++f)
        if (row[f].get() == mine)
            out.append(int(f));
    return out;
}

bool Sprite::sameCel(int layer, int a, int b) const
{
    return validCel(layer, a) && validCel(layer, b)
           && cels_[size_t(layer)][size_t(a)] == cels_[size_t(layer)][size_t(b)];
}

bool Sprite::isEditable(int layer, int frame) const
{
    if (!validCel(layer, frame))
        return false;
    const LayerInfo& info = layers_[size_t(layer)];
    return info.visible && !info.locked && !info.isReference();
}

std::vector<LayerData> Sprite::layersSnapshot() const
{
    std::vector<LayerData> out;
    out.reserve(layers_.size());
    for (size_t i = 0; i < layers_.size(); ++i) {
        const auto& row = cels_[i];
        LayerData data{layers_[i], {}, {}};
        data.cels.reserve(row.size());
        std::unordered_map<const QImage*, int> uses;
        for (const auto& cel : row) {
            data.cels.push_back(*cel);
            ++uses[cel.get()];
        }
        // Um número por grupo de quadros que dividem a imagem, na ordem em que aparecem.
        std::unordered_map<const QImage*, int> ids;
        bool any = false;
        data.links.assign(row.size(), 0);
        for (size_t f = 0; f < row.size(); ++f) {
            const QImage* key = row[f].get();
            if (uses[key] < 2)
                continue;
            auto [it, added] = ids.try_emplace(key, int(ids.size()) + 1);
            data.links[f] = it->second;
            any = true;
        }
        if (!any)
            data.links.clear();
        out.push_back(std::move(data));
    }
    return out;
}

void Sprite::restoreLayers(std::vector<LayerData> layers)
{
    Q_ASSERT(!layers.empty());
    layers_.clear();
    cels_.clear();
    for (auto& l : layers) {
        Q_ASSERT(l.cels.size() == frames_.size());
        l.cels.resize(frames_.size());
        const bool linked = l.links.size() == l.cels.size();
        std::map<int, std::shared_ptr<QImage>> groups;
        std::vector<std::shared_ptr<QImage>> row;
        row.reserve(l.cels.size());
        for (size_t f = 0; f < l.cels.size(); ++f) {
            const int id = linked ? l.links[f] : 0;
            if (id <= 0) {
                row.push_back(std::make_shared<QImage>(std::move(l.cels[f])));
                continue;
            }
            auto& shared = groups[id];
            if (!shared)
                shared = std::make_shared<QImage>(std::move(l.cels[f])); // o primeiro quadro do grupo manda
            row.push_back(shared);
        }
        layers_.push_back(std::move(l.info));
        cels_.push_back(std::move(row));
    }
}

SpriteStructure Sprite::structureSnapshot() const
{
    return SpriteStructure{layersSnapshot(), frames_, tags_};
}

void Sprite::restoreSized(QSize size, SpriteStructure structure)
{
    Q_ASSERT(size.width() >= 1 && size.height() >= 1 && size.width() <= kMaxSize && size.height() <= kMaxSize);
    size_ = size;
    restoreStructure(std::move(structure));
}

void Sprite::restoreStructure(SpriteStructure structure)
{
    Q_ASSERT(!structure.frames.empty());
    frames_ = std::move(structure.frames);
    tags_ = std::move(structure.tags);
    restoreLayers(std::move(structure.layers));
}
