#include "Sprite.h"

#include <QCoreApplication>
#include <QPainter>

#include <algorithm>
#include <map>
#include <set>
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
    , slices_(other.slices_)
    , paletteVariants_(other.paletteVariants_)
    , paletteLinked_(other.paletteLinked_)
    , tileset_(other.tileset_)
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
    const int frame = frameCount() - 1;
    const qint64 cycle = tilesetCycle(tileset_);
    for (size_t l = 0; l < cels_.size(); ++l) {
        auto& row = cels_[l];
        std::shared_ptr<QImage> cel;
        if (layers_[l].isTilemap()) {
            // A camada de tilemap divide a imagem com o quadro da mesma fase da animação das peças.
            if (qint64(frame) >= cycle)
                cel = row[size_t(qint64(frame) % cycle)];
            else
                cel = std::make_shared<QImage>(renderTilemap(*layers_[l].tilemap, tileset_, size_, frame));
        } else {
            cel = std::make_shared<QImage>();
        }
        row.push_back(std::move(cel));
    }
    return frame;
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
    if (!info.visible || info.locked || info.isReference() || info.group)
        return false;
    const int g = groupOf(layer);
    return g < 0 || (layers_[size_t(g)].visible && !layers_[size_t(g)].locked);
}

bool Sprite::isGroup(int layer) const
{
    return layer >= 0 && layer < layerCount() && layers_[size_t(layer)].group;
}

int Sprite::groupOf(int layer) const
{
    if (layer < 0 || layer >= layerCount() || layers_[size_t(layer)].group)
        return -1;
    const int id = layers_[size_t(layer)].groupId;
    if (id <= 0)
        return -1;
    for (int i = layer + 1; i < layerCount(); ++i) {
        const LayerInfo& above = layers_[size_t(i)];
        if (above.groupId != id)
            return -1;
        if (above.group)
            return i;
    }
    return -1;
}

int Sprite::groupBottom(int group) const
{
    if (!isGroup(group))
        return group;
    int bottom = group;
    while (bottom > 0 && !layers_[size_t(bottom - 1)].group
           && layers_[size_t(bottom - 1)].groupId == layers_[size_t(group)].groupId)
        --bottom;
    return bottom;
}

bool Sprite::layerShown(int layer) const
{
    if (layer < 0 || layer >= layerCount() || !layers_[size_t(layer)].visible)
        return false;
    const int g = groupOf(layer);
    return g < 0 || layers_[size_t(g)].visible;
}

namespace {

// De cima para baixo: cada grupo abre um número; as camadas seguintes com o mesmo número são dele e a primeira
// com outro número fecha. Números de grupo repetidos ou inválidos ganham um novo; o resto vira solto.
template <class Get>
void normalizeGroupList(int count, Get info)
{
    int highest = 0;
    for (int i = 0; i < count; ++i)
        highest = std::max(highest, info(i).groupId);
    std::set<int> used;
    int match = 0; // o número que as camadas abaixo do grupo aberto trazem
    int open = 0;  // o número do grupo aberto (outro, se o do arquivo era repetido)
    for (int i = count - 1; i >= 0; --i) {
        LayerInfo& l = info(i);
        if (l.group && l.isReference())
            l.group = false;
        if (l.group) {
            match = l.groupId;
            if (l.groupId <= 0 || used.count(l.groupId))
                l.groupId = ++highest;
            used.insert(l.groupId);
            open = l.groupId;
        } else if (open != 0 && match > 0 && l.groupId == match) {
            l.groupId = open;
        } else {
            l.groupId = 0;
            open = match = 0;
        }
    }
}

} // namespace

void Sprite::normalizeGroups()
{
    normalizeGroupList(layerCount(), [this](int i) -> LayerInfo& { return layers_[size_t(i)]; });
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
    normalizeGroupList(int(layers.size()), [&layers](int i) -> LayerInfo& { return layers[size_t(i)].info; });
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
    normalizeTilemaps();
}

void Sprite::normalizeTilemaps()
{
    // Peças e quadros delas sempre ARGB32 no tamanho do tileset (o Document lê as linhas delas direto).
    const auto fit = [this](QImage& tile) {
        if (!tileset_.hasTileSize() || (tile.size() == tileset_.tileSize && tile.format() == QImage::Format_ARGB32))
            return;
        QImage fitted(tileset_.tileSize, QImage::Format_ARGB32);
        fitted.fill(Qt::transparent);
        if (!tile.isNull()) {
            QPainter p(&fitted);
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.drawImage(QPoint(0, 0), tile.convertToFormat(QImage::Format_ARGB32));
        }
        tile = std::move(fitted);
    };
    for (QImage& tile : tileset_.tiles)
        fit(tile);
    auto& extra = tileset_.extraFrames;
    extra.resize(tileset_.tiles.size());
    bool animated = false;
    for (auto& frames : extra) {
        if (frames.size() > size_t(kMaxTileFrames - 1))
            frames.resize(size_t(kMaxTileFrames - 1));
        for (QImage& frame : frames)
            fit(frame);
        animated = animated || !frames.empty();
    }
    if (!animated)
        extra.clear();
    for (size_t l = 0; l < layers_.size(); ++l) {
        LayerInfo& info = layers_[l];
        if (!info.isTilemap())
            continue;
        if (!tileset_.hasTileSize() || info.group || info.isReference()) {
            info.tilemap.reset();
            continue;
        }
        TilemapGrid& grid = *info.tilemap;
        const QSize size = tilemapGridSize(size_, tileset_.tileSize);
        if (grid.columns != size.width() || grid.rows != size.height()
            || grid.cells.size() != size_t(grid.columns) * size_t(grid.rows)) {
            // Mantém o canto de cima à esquerda; o que sobra é vazio.
            TilemapGrid fixed;
            fixed.columns = size.width();
            fixed.rows = size.height();
            fixed.cells.assign(size_t(fixed.columns) * size_t(fixed.rows), -1);
            for (int r = 0; r < fixed.rows; ++r)
                for (int c = 0; c < fixed.columns; ++c)
                    if (c < grid.columns && r < grid.rows && grid.cells.size() > size_t(r * grid.columns + c))
                        fixed.cells[size_t(r * fixed.columns + c)] = grid.cells[size_t(r * grid.columns + c)];
            grid = std::move(fixed);
        }
        const int count = int(tileset_.tiles.size());
        for (int& cell : grid.cells)
            if (cell < 0 || cell >= count)
                cell = -1;
        layoutTilemapCels(int(l));
    }
}

void Sprite::layoutTilemapCels(int layer)
{
    // Uma imagem por fase (quadro mod ciclo), dividida entre os quadros dessa fase.
    const qint64 cycle = tilesetCycle(tileset_);
    auto& row = cels_[size_t(layer)];
    for (size_t f = 0; f < row.size(); ++f) {
        if (qint64(f) >= cycle)
            row[f] = row[size_t(qint64(f) % cycle)];
        else
            row[f] = std::make_shared<QImage>(renderTilemap(*layers_[size_t(layer)].tilemap, tileset_, size_, int(f)));
    }
}

void Sprite::refreshTilemap(int layer)
{
    if (layer < 0 || layer >= layerCount() || !layers_[size_t(layer)].isTilemap() || cels_[size_t(layer)].empty())
        return;
    // Com as cels ainda nas fases do tileset, redesenha cada imagem no lugar (vale para todos os quadros dela);
    // se a contagem de quadros de alguma peça mudou as fases, refaz a divisão.
    const qint64 cycle = tilesetCycle(tileset_);
    auto& row = cels_[size_t(layer)];
    std::set<const QImage*> seen;
    bool phases = true;
    for (size_t f = 0; f < row.size() && phases; ++f)
        phases = qint64(f) >= cycle ? row[f] == row[size_t(qint64(f) % cycle)] : seen.insert(row[f].get()).second;
    if (!phases) {
        layoutTilemapCels(layer);
        return;
    }
    for (size_t f = 0; f < row.size() && qint64(f) < cycle; ++f)
        *row[f] = renderTilemap(*layers_[size_t(layer)].tilemap, tileset_, size_, int(f));
}

SpriteStructure Sprite::structureSnapshot() const
{
    return SpriteStructure{layersSnapshot(), frames_, tags_, slices_, paletteVariants_, paletteLinked_, tileset_, skeleton_};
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
    slices_ = std::move(structure.slices);
    paletteVariants_ = std::move(structure.paletteVariants);
    paletteLinked_ = structure.paletteLinked;
    tileset_ = std::move(structure.tileset); // antes das camadas: elas são desenhadas com estas peças
    skeleton_ = std::move(structure.skeleton);
    normalizeSkeleton();
    restoreLayers(std::move(structure.layers));
}

void Sprite::normalizeSkeleton()
{
    if (skeleton_)
        clampSkeleton(*skeleton_, size_, frameCount());
}
