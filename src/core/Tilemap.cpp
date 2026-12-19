#include "Tilemap.h"

#include <QPainter>

#include <algorithm>
#include <numeric>

int TilemapGrid::at(int column, int row) const
{
    if (!contains(QPoint(column, row)) || cells.size() != size_t(columns) * size_t(rows))
        return -1;
    return cells[size_t(row) * size_t(columns) + size_t(column)];
}

QSize tilemapGridSize(QSize sprite, QSize tile)
{
    if (tile.width() <= 0 || tile.height() <= 0 || sprite.width() <= 0 || sprite.height() <= 0)
        return QSize(0, 0);
    return QSize((sprite.width() + tile.width() - 1) / tile.width(),
                 (sprite.height() + tile.height() - 1) / tile.height());
}

int tileFrameCount(const Tileset& tileset, int tile)
{
    if (tile < 0 || size_t(tile) >= tileset.tiles.size() || size_t(tile) >= tileset.extraFrames.size())
        return 1;
    return std::min(1 + int(tileset.extraFrames[size_t(tile)].size()), kMaxTileFrames);
}

const QImage& tileFrameImage(const Tileset& tileset, int tile, int frame)
{
    static const QImage none;
    if (tile < 0 || size_t(tile) >= tileset.tiles.size())
        return none;
    const int count = tileFrameCount(tileset, tile);
    const int k = ((frame % count) + count) % count;
    return k == 0 ? tileset.tiles[size_t(tile)] : tileset.extraFrames[size_t(tile)][size_t(k - 1)];
}

QImage* tileFrameImageRef(Tileset& tileset, int tile, int frame)
{
    if (tile < 0 || size_t(tile) >= tileset.tiles.size())
        return nullptr;
    return const_cast<QImage*>(&tileFrameImage(tileset, tile, frame));
}

qint64 tilesetCycle(const Tileset& tileset)
{
    qint64 cycle = 1;
    for (int t = 0; t < int(tileset.tiles.size()); ++t)
        cycle = std::lcm(cycle, qint64(tileFrameCount(tileset, t))); // contagens até 16: no máximo 720720
    return cycle;
}

QImage renderTilemap(const TilemapGrid& grid, const Tileset& tileset, QSize sprite, int frame)
{
    QImage out(sprite, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    if (!tileset.hasTileSize())
        return out;
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    const QSize t = tileset.tileSize;
    for (int r = 0; r < grid.rows; ++r) {
        for (int c = 0; c < grid.columns; ++c) {
            const QImage& image = tileFrameImage(tileset, grid.at(c, r), frame);
            if (image.isNull())
                continue;
            p.drawImage(QPoint(c * t.width(), r * t.height()), image);
        }
    }
    return out;
}

TerrainCell terrainCellOf(const Tileset& tileset, int tile)
{
    if (tile < 0)
        return {};
    for (size_t t = 0; t < tileset.terrains.size(); ++t)
        for (int mask = 1; mask < 16; ++mask)
            if (tileset.terrains[t].tiles[size_t(mask)] == tile)
                return {int(t), mask};
    return {};
}

QImage terrainGuideTile(QSize tile, QRgb color, int mask)
{
    QImage out(tile, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    const int left = tile.width() / 2;
    const int top = tile.height() / 2;
    const int right = tile.width() - left;
    const int bottom = tile.height() - top;
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    const QColor c = QColor::fromRgba(color);
    if (mask & 1)
        p.fillRect(QRect(0, 0, left, top), c);
    if (mask & 2)
        p.fillRect(QRect(left, 0, right, top), c);
    if (mask & 4)
        p.fillRect(QRect(0, top, left, bottom), c);
    if (mask & 8)
        p.fillRect(QRect(left, top, right, bottom), c);
    return out;
}

bool paintTerrain(TilemapGrid& grid, const Tileset& tileset, int terrain, QPoint cell, bool erase)
{
    if (terrain < 0 || size_t(terrain) >= tileset.terrains.size() || !grid.contains(cell)
        || grid.cells.size() != size_t(grid.columns) * size_t(grid.rows))
        return false;
    const TerrainInfo& info = tileset.terrains[size_t(terrain)];
    bool changed = false;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const QPoint n = cell + QPoint(dx, dy);
            if (!grid.contains(n))
                continue;
            const bool center = dx == 0 && dy == 0;
            int& value = grid.cells[size_t(n.y()) * size_t(grid.columns) + size_t(n.x())];
            const TerrainCell current = terrainCellOf(tileset, value);
            int mask = 0;
            if (current.terrain == terrain)
                mask = current.mask;
            else if (value >= 0 && !(center && !erase))
                continue; // peça solta ou de outro terreno: fica como está
            // Cantos da vizinha (TL, TR, BL, BR) que são cantos da célula pintada.
            const QPoint corners[4] = {n, n + QPoint(1, 0), n + QPoint(0, 1), n + QPoint(1, 1)};
            for (int bit = 0; bit < 4; ++bit) {
                const QPoint v = corners[bit];
                if (v.x() < cell.x() || v.x() > cell.x() + 1 || v.y() < cell.y() || v.y() > cell.y() + 1)
                    continue;
                if (erase)
                    mask &= ~(1 << bit);
                else
                    mask |= 1 << bit;
            }
            const int next = mask == 0 ? -1 : info.tiles[size_t(mask)];
            if (next != value) {
                value = next;
                changed = true;
            }
        }
    }
    return changed;
}
