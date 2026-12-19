#include "Document.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

#include "FileIO.h"

#include "Sprite.h"

Document::Document(std::unique_ptr<Sprite> sprite, QObject* parent)
    : QObject(parent)
    , sprite_(std::move(sprite))
{
    Q_ASSERT(sprite_);
    connect(&undoStack_, &QUndoStack::cleanChanged, this, [this](bool clean) { emit modifiedChanged(!clean); });
}

Document::~Document() = default;

void Document::setFilePath(const QString& path)
{
    if (path == filePath_)
        return;
    filePath_ = path;
    emit filePathChanged(path);
}

QString Document::displayName() const
{
    if (filePath_.isEmpty())
        return tr("Sem título");
    return displayFileName(filePath_);
}

void Document::notifyPixelsChanged(int layer, int frame, const QRect& rect)
{
    if (layer >= 0 && layer < sprite_->layerCount() && sprite_->layer(layer).isTilemap()
        && frame >= 0 && frame < sprite_->frameCount())
        syncTilemap(layer, frame, rect);
    emitPixelsChanged(layer, frame, rect);
}

void Document::syncTilemap(int layer, int frame, const QRect& area)
{
    Sprite& s = *sprite_;
    Tileset& tileset = s.tileset();
    const QRect rect = area.intersected(QRect(QPoint(0, 0), s.size()));
    if (rect.isEmpty() || !tileset.hasTileSize())
        return;
    const TilemapGrid& grid = *s.layer(layer).tilemap;
    QImage& cel = s.ensureCel(layer, frame);
    const int tw = tileset.tileSize.width();
    const int th = tileset.tileSize.height();
    const int count = int(tileset.tiles.size());

    // Quadros de peça mudados ({peça, quadro da peça}): cópia de trabalho. Compara com o quadro da peça como era
    // antes deste aviso, então um pixel pintado (diferente da peça) vence uma cópia que ainda mostra a peça antiga.
    std::map<std::pair<int, int>, QImage> changed;
    bool discarded = false;
    for (int r = rect.top() / th; r <= rect.bottom() / th; ++r) {
        for (int c = rect.left() / tw; c <= rect.right() / tw; ++c) {
            const QRect cellRect(c * tw, r * th, tw, th);
            const QRect part = rect.intersected(cellRect);
            const int tile = grid.at(c, r);
            if (tile < 0 || tile >= count) {
                for (int y = part.top(); y <= part.bottom(); ++y) {
                    auto* line = reinterpret_cast<QRgb*>(cel.scanLine(y));
                    for (int x = part.left(); x <= part.right(); ++x) {
                        discarded = discarded || qAlpha(line[x]) != 0;
                        line[x] = 0;
                    }
                }
                continue;
            }
            const std::pair<int, int> key(tile, frame % tileFrameCount(tileset, tile));
            const QImage& original = tileFrameImage(tileset, tile, frame);
            for (int y = part.top(); y <= part.bottom(); ++y) {
                const auto* line = reinterpret_cast<const QRgb*>(cel.constScanLine(y));
                const auto* ref = reinterpret_cast<const QRgb*>(original.constScanLine(y - cellRect.top()));
                for (int x = part.left(); x <= part.right(); ++x) {
                    const int lx = x - cellRect.left();
                    if (line[x] == ref[lx])
                        continue;
                    auto [it, added] = changed.try_emplace(key);
                    if (added)
                        it->second = original.copy();
                    it->second.setPixel(lx, y - cellRect.top(), line[x]);
                }
            }
        }
    }
    if (discarded)
        emit tilePixelsDiscarded();
    if (changed.empty())
        return;
    for (auto& [key, image] : changed)
        *tileFrameImageRef(tileset, key.first, key.second) = std::move(image);

    // Redesenha as células com os quadros de peça mudados em cada imagem distinta de cada camada de tilemap (com
    // peças animadas, uma camada tem uma imagem por fase; a do quadro f mostra o quadro f mod N de cada peça).
    for (int l = 0; l < s.layerCount(); ++l) {
        if (!s.layer(l).isTilemap())
            continue;
        const TilemapGrid& g = *s.layer(l).tilemap;
        std::set<const QImage*> seen;
        for (int f = 0; f < s.frameCount(); ++f) {
            if (!seen.insert(&s.cel(l, f)).second)
                continue;
            QImage& image = s.ensureCel(l, f);
            QRect dirty;
            for (int r = 0; r < g.rows; ++r) {
                for (int c = 0; c < g.columns; ++c) {
                    const int tile = g.at(c, r);
                    if (tile < 0 || tile >= count || !changed.count({tile, f % tileFrameCount(tileset, tile)}))
                        continue;
                    const QRect cellRect = QRect(c * tw, r * th, tw, th).intersected(image.rect());
                    const QImage& src = tileFrameImage(tileset, tile, f);
                    for (int y = cellRect.top(); y <= cellRect.bottom(); ++y)
                        std::memcpy(image.scanLine(y) + cellRect.left() * 4, src.constScanLine(y - r * th),
                                    size_t(cellRect.width()) * 4);
                    dirty |= cellRect;
                }
            }
            // A cel pintada já é avisada pelo chamador com `rect`.
            if (!dirty.isEmpty() && (l != layer || !s.sameCel(l, f, frame) || !rect.contains(dirty)))
                emitPixelsChanged(l, f, dirty);
        }
    }
}

void Document::emitPixelsChanged(int layer, int frame, const QRect& rect)
{
    // Quadros com a cel ligada mudaram junto.
    const QList<int> frames = sprite_->linkedFrames(layer, frame);
    if (frames.size() <= 1) {
        emit pixelsChanged(layer, frame, rect);
        return;
    }
    for (int f : frames)
        emit pixelsChanged(layer, f, rect);
}

void Document::setSelection(const QRegion& region)
{
    QRegion clipped = region.intersected(QRect(QPoint(0, 0), sprite_->size()));
    if (clipped.isEmpty())
        clipped = QRegion();
    if (clipped == selection_)
        return;
    selection_ = clipped;
    emit selectionChanged(selection_);
}

void Document::setOnion(const OnionSettings& onion)
{
    OnionSettings o = onion;
    o.before = std::clamp(o.before, 0, 10);
    o.after = std::clamp(o.after, 0, 10);
    o.opacityPercent = std::clamp(o.opacityPercent, 0, 100);
    if (o == sprite_->onion())
        return;
    sprite_->onion() = o;
    emit onionChanged();
}
