#include "Sprite.h"

#include <QCoreApplication>

Sprite::Sprite(QSize size)
    : size_(size)
    , palette_(Palette::defaultPalette())
{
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
    cels_.emplace_back(frames_.size());
    return layerCount() - 1;
}

int Sprite::addFrame(int durationMs)
{
    frames_.push_back(FrameInfo{durationMs});
    for (auto& row : cels_)
        row.emplace_back();
    return frameCount() - 1;
}

bool Sprite::validCel(int layer, int frame) const
{
    return layer >= 0 && layer < layerCount() && frame >= 0 && frame < frameCount();
}

const QImage& Sprite::cel(int layer, int frame) const
{
    Q_ASSERT(validCel(layer, frame));
    return cels_[size_t(layer)][size_t(frame)];
}

QImage& Sprite::ensureCel(int layer, int frame)
{
    Q_ASSERT(validCel(layer, frame));
    QImage& img = cels_[size_t(layer)][size_t(frame)];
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
    cels_[size_t(layer)][size_t(frame)] = std::move(image);
    return true;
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
    for (size_t i = 0; i < layers_.size(); ++i)
        out.push_back(LayerData{layers_[i], cels_[i]});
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
        layers_.push_back(std::move(l.info));
        cels_.push_back(std::move(l.cels));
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
