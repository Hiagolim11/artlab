#include "TilemapOps.h"

#include <QCoreApplication>
#include <QPainter>

#include <algorithm>
#include <cstring>
#include <set>

#include "Document.h"
#include "FrameOps.h"

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("TilemapOps", text);
}

// A imagem no tamanho da peça, ARGB32, presa no canto de cima à esquerda.
QImage fitTile(const QImage& image, QSize size)
{
    QImage out(size, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    if (!image.isNull()) {
        QPainter p(&out);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(QPoint(0, 0), image.convertToFormat(QImage::Format_ARGB32));
    }
    return out;
}

bool hasVisiblePixel(const QImage& image)
{
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(line[x]) != 0)
                return true;
    }
    return false;
}

bool validTileSize(QSize size)
{
    return size.width() >= 1 && size.height() >= 1 && size.width() <= kMaxTileSize && size.height() <= kMaxTileSize;
}

} // namespace

int addTilemapLayer(Document& doc, int above, QSize tileSize)
{
    const Sprite& s = doc.sprite();
    if (above < -1 || above >= s.layerCount() || s.layerCount() >= Sprite::kMaxLayers || !validTileSize(tileSize)
        || (!s.tileset().isEmpty() && s.tileset().tileSize != tileSize))
        return -1;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    after.tileset.tileSize = tileSize;
    int tilemaps = 0;
    for (const LayerData& l : after.layers)
        tilemaps += l.info.isTilemap() ? 1 : 0;
    LayerData data;
    data.info.name = tr("Tilemap %1").arg(tilemaps + 1);
    const QSize grid = tilemapGridSize(s.size(), tileSize);
    TilemapGrid g;
    g.columns = grid.width();
    g.rows = grid.height();
    g.cells.assign(size_t(g.columns) * size_t(g.rows), -1);
    data.info.tilemap = std::move(g);
    data.cels.resize(size_t(s.frameCount()));
    int index = above + 1;
    if (above >= 0 && s.isGroup(above)) {
        index = above; // com o grupo selecionado, entra no topo do grupo
        data.info.groupId = s.layer(above).groupId;
    } else if (above >= 0) {
        data.info.groupId = s.layer(above).groupId;
    }
    after.layers.insert(after.layers.begin() + index, std::move(data));
    pushStructureEdit(doc, std::move(before), std::move(after), tr("Nova camada de tilemap"));
    return index;
}

int addTile(Document& doc, const QImage& image)
{
    const Tileset& ts = doc.sprite().tileset();
    if (!ts.hasTileSize() || int(ts.tiles.size()) >= kMaxTiles)
        return -1;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    after.tileset.tiles.push_back(fitTile(image, ts.tileSize));
    const int index = int(after.tileset.tiles.size()) - 1;
    pushStructureEdit(doc, std::move(before), std::move(after), tr("Nova peça"));
    return index;
}

bool deleteTile(Document& doc, int tile)
{
    if (tile < 0 || tile >= int(doc.sprite().tileset().tiles.size()))
        return false;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    after.tileset.tiles.erase(after.tileset.tiles.begin() + tile);
    if (size_t(tile) < after.tileset.extraFrames.size())
        after.tileset.extraFrames.erase(after.tileset.extraFrames.begin() + tile);
    auto remap = [tile](int& index) {
        if (index == tile)
            index = -1;
        else if (index > tile)
            --index;
    };
    for (LayerData& l : after.layers)
        if (l.info.isTilemap())
            for (int& cell : l.info.tilemap->cells)
                remap(cell);
    for (TerrainInfo& terrain : after.tileset.terrains)
        for (int& slot : terrain.tiles)
            remap(slot);
    pushStructureEdit(doc, std::move(before), std::move(after), tr("Apagar peça"));
    return true;
}

int importTiles(Document& doc, const QImage& sheet, QSize tileSizeIfEmpty)
{
    const Tileset& ts = doc.sprite().tileset();
    const QSize size = ts.isEmpty() && validTileSize(tileSizeIfEmpty) ? tileSizeIfEmpty : ts.tileSize;
    if (sheet.isNull() || !validTileSize(size))
        return 0;
    const QImage image = sheet.convertToFormat(QImage::Format_ARGB32);
    std::vector<QImage> found;
    const int room = kMaxTiles - int(ts.tiles.size());
    for (int y = 0; y + size.height() <= image.height() && int(found.size()) < room; y += size.height()) {
        for (int x = 0; x + size.width() <= image.width() && int(found.size()) < room; x += size.width()) {
            QImage tile = image.copy(QRect(QPoint(x, y), size));
            if (hasVisiblePixel(tile))
                found.push_back(std::move(tile));
        }
    }
    if (found.empty())
        return 0;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    after.tileset.tileSize = size;
    for (QImage& tile : found)
        after.tileset.tiles.push_back(std::move(tile));
    pushStructureEdit(doc, std::move(before), std::move(after), tr("Importar tileset"));
    return int(found.size());
}

int addTerrain(Document& doc, int layer, const QString& name, QRgb color, bool* stamped)
{
    if (stamped)
        *stamped = false;
    const Sprite& s = doc.sprite();
    const Tileset& ts = s.tileset();
    if (!ts.hasTileSize() || int(ts.tiles.size()) + 15 > kMaxTiles || int(ts.terrains.size()) >= kMaxTerrains)
        return -1;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    TerrainInfo terrain;
    terrain.name = name.trimmed().isEmpty() ? tr("Terreno %1").arg(ts.terrains.size() + 1) : name.trimmed();
    terrain.color = color;
    for (int mask = 1; mask < 16; ++mask) {
        after.tileset.tiles.push_back(terrainGuideTile(ts.tileSize, color, mask));
        terrain.tiles[size_t(mask)] = int(after.tileset.tiles.size()) - 1;
    }
    after.tileset.terrains.push_back(terrain);
    const int index = int(after.tileset.terrains.size()) - 1;

    if (layer >= 0 && layer < s.layerCount() && s.layer(layer).isTilemap() && s.isEditable(layer, 0)) {
        TilemapGrid& g = *after.layers[size_t(layer)].info.tilemap;
        auto roomAt = [&g](int c0, int r0) {
            for (int r = r0; r < r0 + 4; ++r)
                for (int c = c0; c < c0 + 4; ++c)
                    if (g.at(c, r) >= 0)
                        return false;
            return true;
        };
        bool done = false;
        for (int r0 = 0; r0 + 4 <= g.rows && !done; ++r0) {
            for (int c0 = 0; c0 + 4 <= g.columns && !done; ++c0) {
                if (!roomAt(c0, r0))
                    continue;
                for (int i = 0; i < 16; ++i) {
                    const int mask = kTerrainLayout[size_t(i)];
                    g.cells[size_t((r0 + i / 4) * g.columns + c0 + i % 4)] =
                        mask == 0 ? -1 : terrain.tiles[size_t(mask)];
                }
                done = true;
            }
        }
        if (stamped)
            *stamped = done;
    }
    pushStructureEdit(doc, std::move(before), std::move(after), tr("Novo terreno"));
    return index;
}

namespace {

bool setFrameCounts(Document& doc, const std::vector<int>& tiles, int count, const QString& text)
{
    count = std::clamp(count, 1, kMaxTileFrames);
    const Tileset& ts = doc.sprite().tileset();
    std::vector<int> changing;
    for (int t : tiles)
        if (t >= 0 && t < int(ts.tiles.size()) && tileFrameCount(ts, t) != count)
            changing.push_back(t);
    if (changing.empty())
        return false;
    SpriteStructure before = beginStructureEdit(doc);
    SpriteStructure after = before;
    Tileset& next = after.tileset;
    next.extraFrames.resize(next.tiles.size());
    for (int t : changing) {
        auto& frames = next.extraFrames[size_t(t)];
        if (frames.size() > size_t(count - 1))
            frames.resize(size_t(count - 1)); // diminuir apaga do fim
        while (int(frames.size()) < count - 1)
            frames.push_back(frames.empty() ? next.tiles[size_t(t)] : frames.back()); // os novos copiam o último
    }
    // Linha do tempo curta demais para a animação: quadros ligados ao último, como Duplicar quadro ligado.
    const int missing = std::min(count, Sprite::kMaxFrames) - int(after.frames.size());
    if (missing > 0) {
        const size_t last = after.frames.size() - 1;
        for (LayerData& layer : after.layers) {
            layer.links.resize(layer.cels.size(), 0);
            int& id = layer.links[last];
            if (id == 0)
                id = *std::max_element(layer.links.begin(), layer.links.end()) + 1;
            const int linkId = id;
            const QImage image = layer.cels[last];
            layer.cels.insert(layer.cels.end(), size_t(missing), image);
            layer.links.insert(layer.links.end(), size_t(missing), linkId);
        }
        after.frames.insert(after.frames.end(), size_t(missing), after.frames[last]);
    }
    pushStructureEdit(doc, std::move(before), std::move(after), text);
    return true;
}

} // namespace

bool setTileFrameCount(Document& doc, int tile, int count)
{
    return setFrameCounts(doc, {tile}, count, count > 1 ? tr("Animar peça") : tr("Parar animação"));
}

bool setTerrainFrameCount(Document& doc, int terrain, int count)
{
    const Tileset& ts = doc.sprite().tileset();
    if (terrain < 0 || terrain >= int(ts.terrains.size()))
        return false;
    std::vector<int> tiles;
    for (int mask = 1; mask < 16; ++mask)
        tiles.push_back(ts.terrains[size_t(terrain)].tiles[size_t(mask)]);
    return setFrameCounts(doc, tiles, count, count > 1 ? tr("Animar terreno") : tr("Parar animação"));
}

TilemapStroke::TilemapStroke(Document& doc, int layer)
    : doc_(doc)
    , layer_(layer)
{
    const Sprite& s = doc.sprite();
    if (layer < 0 || layer >= s.layerCount() || !s.layer(layer).isTilemap() || !s.isEditable(layer, 0))
        return;
    before_ = beginStructureEdit(doc);
    active_ = true;
}

TilemapStroke::~TilemapStroke()
{
    if (active_)
        cancel();
}

void TilemapStroke::stampTile(QPoint cell, int tile)
{
    if (!active_)
        return;
    const Sprite& s = doc_.sprite();
    TilemapGrid next = *s.layer(layer_).tilemap;
    if (!next.contains(cell) || tile < -1 || tile >= int(s.tileset().tiles.size()))
        return;
    int& value = next.cells[size_t(cell.y() * next.columns + cell.x())];
    if (value == tile)
        return;
    value = tile;
    setCells(next);
}

void TilemapStroke::paintTerrain(QPoint cell, int terrain, bool erase)
{
    if (!active_)
        return;
    TilemapGrid next = *doc_.sprite().layer(layer_).tilemap;
    if (::paintTerrain(next, doc_.sprite().tileset(), terrain, cell, erase))
        setCells(next);
}

void TilemapStroke::setCells(const TilemapGrid& next)
{
    Sprite& s = doc_.sprite();
    TilemapGrid& grid = *s.layer(layer_).tilemap;
    const Tileset& ts = s.tileset();
    const int tw = ts.tileSize.width();
    const int th = ts.tileSize.height();
    // O primeiro quadro de cada imagem distinta da camada (com peças animadas, uma por fase): cada uma recebe o
    // quadro da peça que o quadro dela mostra.
    std::vector<int> frames;
    std::set<const QImage*> seen;
    for (int f = 0; f < s.frameCount(); ++f)
        if (seen.insert(&s.cel(layer_, f)).second)
            frames.push_back(f);
    QRect dirty;
    for (int f : frames) {
        QImage& cel = s.ensureCel(layer_, f);
        for (int r = 0; r < grid.rows; ++r) {
            for (int c = 0; c < grid.columns; ++c) {
                const size_t i = size_t(r * grid.columns + c);
                if (grid.cells[i] == next.cells[i])
                    continue;
                const QRect cellRect = QRect(c * tw, r * th, tw, th).intersected(cel.rect());
                const int tile = next.cells[i];
                for (int y = cellRect.top(); y <= cellRect.bottom(); ++y) {
                    uchar* out = cel.scanLine(y) + cellRect.left() * 4;
                    if (tile < 0)
                        std::memset(out, 0, size_t(cellRect.width()) * 4);
                    else
                        std::memcpy(out, tileFrameImage(ts, tile, f).constScanLine(y - r * th),
                                    size_t(cellRect.width()) * 4);
                }
                dirty |= cellRect;
            }
        }
    }
    grid = next;
    changed_ = true;
    for (int f : frames)
        doc_.notifyPixelsChanged(layer_, f, dirty);
}

bool TilemapStroke::finish(const QString& text)
{
    if (!active_)
        return false;
    active_ = false;
    if (!changed_)
        return false;
    pushStructureEdit(doc_, std::move(before_), doc_.sprite().structureSnapshot(), text);
    return true;
}

void TilemapStroke::cancel()
{
    if (!active_)
        return;
    active_ = false;
    if (!changed_)
        return;
    doc_.sprite().restoreStructure(before_);
    doc_.notifyLayersChanged();
}
