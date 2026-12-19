#include "GodotExport.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QImageWriter>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "Export.h"
#include "Sprite.h"

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("GodotExport", text);
}

int atlasColumns(const Tileset& ts)
{
    return std::max(8, 4 * int(ts.terrains.size()));
}

// Planos do atlas: o plano k (colunas k·W…) guarda o quadro k das peças animadas, no mesmo lugar do plano 0.
int framePlanes(const Tileset& ts)
{
    int planes = 1;
    for (int i = 0; i < int(ts.tiles.size()); ++i)
        planes = std::max(planes, tileFrameCount(ts, i));
    return planes;
}

// Texto entre aspas no formato de recurso do Godot.
QString quoted(const QString& text)
{
    QString out = text;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    out.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    return QLatin1Char('"') + out + QLatin1Char('"');
}

QString number(double v)
{
    return QString::number(std::round(v * 1000.0) / 1000.0);
}

// Nome de nó: letras, dígitos e "_" (o resto vira "_", sem repetir nem sobrar nas pontas).
QString nodeName(const QString& text, const QString& fallback)
{
    QString out;
    for (QChar c : text) {
        const bool keep = c.isLetterOrNumber();
        if (keep)
            out += c;
        else if (!out.isEmpty() && !out.endsWith(QLatin1Char('_')))
            out += QLatin1Char('_');
    }
    while (out.endsWith(QLatin1Char('_')))
        out.chop(1);
    return out.isEmpty() ? fallback : out;
}

void put16(QByteArray& out, int v)
{
    const quint16 u = quint16(v);
    out.append(char(u & 0xff));
    out.append(char(u >> 8));
}

QString byteList(const QByteArray& data)
{
    QStringList parts;
    parts.reserve(data.size());
    for (char c : data)
        parts.append(QString::number(quint8(c)));
    return parts.join(QStringLiteral(", "));
}

QString tilesetText(const Tileset& ts, const QList<QPoint>& coords, const QString& textureFile,
                    const std::vector<int>& durationsMs)
{
    static const char* const kCorners[4] = {"top_left_corner", "top_right_corner", "bottom_left_corner",
                                            "bottom_right_corner"};
    const QString size = QStringLiteral("Vector2i(%1, %2)").arg(ts.tileSize.width()).arg(ts.tileSize.height());
    QString t;
    t += QStringLiteral("[gd_resource type=\"TileSet\" load_steps=3 format=3]\n\n");
    t += QStringLiteral("[ext_resource type=\"Texture2D\" path=%1 id=\"1_tex\"]\n\n").arg(quoted(textureFile));
    t += QStringLiteral("[sub_resource type=\"TileSetAtlasSource\" id=\"TileSetAtlasSource_1\"]\n");
    t += QStringLiteral("texture = ExtResource(\"1_tex\")\n");
    t += QStringLiteral("texture_region_size = %1\n").arg(size);
    for (int i = 0; i < int(ts.tiles.size()); ++i) {
        const QString tile = QStringLiteral("%1:%2").arg(coords[i].x()).arg(coords[i].y());
        const int frames = tileFrameCount(ts, i);
        if (frames > 1) {
            // Antes da peça: o Godot confere o espaço dos quadros com a separação já posta.
            t += tile + QStringLiteral("/animation_separation = Vector2i(%1, 0)\n").arg(atlasColumns(ts) - 1);
            for (int k = 0; k < frames; ++k)
                t += tile + QStringLiteral("/animation_frame_%1/duration = %2\n")
                                .arg(k)
                                .arg(number(durationsMs[size_t(k) % durationsMs.size()] / 1000.0));
        }
        const QString key = tile + QStringLiteral("/0");
        t += key + QStringLiteral(" = 0\n");
        const TerrainCell cell = terrainCellOf(ts, i);
        if (cell.terrain < 0)
            continue;
        int corners = 0;
        for (int bit = 0; bit < 4; ++bit)
            corners += (cell.mask >> bit) & 1;
        t += key + QStringLiteral("/terrain_set = 0\n");
        t += key + QStringLiteral("/terrain = %1\n").arg(corners >= 3 ? cell.terrain : -1);
        for (int bit = 0; bit < 4; ++bit)
            if (cell.mask & (1 << bit))
                t += key + QStringLiteral("/terrains_peering_bit/%1 = %2\n")
                               .arg(QLatin1String(kCorners[bit]))
                               .arg(cell.terrain);
    }
    t += QStringLiteral("\n[resource]\n");
    t += QStringLiteral("tile_size = %1\n").arg(size);
    if (!ts.terrains.empty()) {
        t += QStringLiteral("terrain_set_0/mode = 1\n");
        for (int k = 0; k < int(ts.terrains.size()); ++k) {
            const TerrainInfo& terrain = ts.terrains[size_t(k)];
            const QString prefix = QStringLiteral("terrain_set_0/terrain_%1/").arg(k);
            t += prefix + QStringLiteral("name = %1\n").arg(quoted(terrain.name));
            t += prefix + QStringLiteral("color = Color(%1, %2, %3, 1)\n")
                              .arg(number(qRed(terrain.color) / 255.0))
                              .arg(number(qGreen(terrain.color) / 255.0))
                              .arg(number(qBlue(terrain.color) / 255.0));
        }
    }
    t += QStringLiteral("sources/0 = SubResource(\"TileSetAtlasSource_1\")\n");
    return t;
}

QString sceneText(const Sprite& sprite, const QList<QPoint>& coords, const QString& tilesetFile, const QString& root)
{
    QString t;
    t += QStringLiteral("[gd_scene load_steps=2 format=3]\n\n");
    t += QStringLiteral("[ext_resource type=\"TileSet\" path=%1 id=\"1_ts\"]\n\n").arg(quoted(tilesetFile));
    t += QStringLiteral("[node name=%1 type=\"Node2D\"]\n").arg(quoted(root));
    QSet<QString> used;
    // A camada 0 é a de baixo: no Godot, os primeiros filhos são desenhados primeiro.
    for (int l = 0; l < sprite.layerCount(); ++l) {
        const LayerInfo& info = sprite.layer(l);
        if (!info.isTilemap())
            continue;
        const QString base = nodeName(info.name, tr("Camada_%1").arg(l + 1));
        QString name = base;
        for (int n = 2; used.contains(name); ++n)
            name = QStringLiteral("%1_%2").arg(base).arg(n);
        used.insert(name);
        t += QStringLiteral("\n[node name=%1 type=\"TileMapLayer\" parent=\".\"]\n").arg(quoted(name));
        if (!sprite.layerShown(l))
            t += QStringLiteral("visible = false\n");
        if (info.opacityPercent < 100)
            t += QStringLiteral("modulate = Color(1, 1, 1, %1)\n").arg(number(info.opacityPercent / 100.0));
        t += QStringLiteral("tile_map_data = PackedByteArray(%1)\n").arg(byteList(godotTileMapData(*info.tilemap, coords)));
        t += QStringLiteral("tile_set = ExtResource(\"1_ts\")\n");
    }
    return t;
}

} // namespace

QList<QPoint> godotAtlasCoords(const Tileset& ts)
{
    const int count = int(ts.tiles.size());
    QList<QPoint> coords(count, QPoint(-1, -1));
    for (int k = 0; k < int(ts.terrains.size()); ++k) {
        for (int i = 0; i < 16; ++i) {
            const int tile = ts.terrains[size_t(k)].tiles[size_t(kTerrainLayout[size_t(i)])];
            if (tile >= 0 && tile < count && coords[tile].x() < 0)
                coords[tile] = QPoint(4 * k + i % 4, i / 4);
        }
    }
    const int columns = atlasColumns(ts);
    const int top = ts.terrains.empty() ? 0 : 4;
    int next = 0;
    for (int i = 0; i < count; ++i) {
        if (coords[i].x() >= 0)
            continue;
        coords[i] = QPoint(next % columns, top + next / columns);
        ++next;
    }
    return coords;
}

QImage godotAtlasImage(const Tileset& ts)
{
    if (ts.tiles.empty() || !ts.hasTileSize())
        return {};
    const QList<QPoint> coords = godotAtlasCoords(ts);
    int rows = 0;
    for (const QPoint& p : coords)
        rows = std::max(rows, p.y() + 1);
    const int tw = ts.tileSize.width();
    const int th = ts.tileSize.height();
    const int columns = atlasColumns(ts);
    QImage atlas(columns * framePlanes(ts) * tw, rows * th, QImage::Format_ARGB32);
    atlas.fill(Qt::transparent);
    for (int i = 0; i < coords.size(); ++i) {
        for (int k = 0; k < tileFrameCount(ts, i); ++k) {
            const QImage& frame = tileFrameImage(ts, i, k);
            const int x = (coords[i].x() + k * columns) * tw;
            for (int y = 0; y < th; ++y)
                std::memcpy(atlas.scanLine(coords[i].y() * th + y) + x * 4, frame.constScanLine(y), size_t(tw) * 4);
        }
    }
    return atlas;
}

QByteArray godotTileMapData(const TilemapGrid& grid, const QList<QPoint>& coords)
{
    QByteArray out;
    put16(out, 0);
    for (int r = 0; r < grid.rows; ++r) {
        for (int c = 0; c < grid.columns; ++c) {
            const int tile = grid.at(c, r);
            if (tile < 0 || tile >= coords.size())
                continue;
            put16(out, c);
            put16(out, r);
            put16(out, 0);
            put16(out, coords[tile].x());
            put16(out, coords[tile].y());
            put16(out, 0);
        }
    }
    return out;
}

QStringList godotExportPaths(const QString& basePath)
{
    const QFileInfo info(basePath);
    const QString prefix = basePath.left(basePath.size() - info.fileName().size());
    const QString base = prefix + info.completeBaseName();
    return {base + QStringLiteral("_tileset.png"), base + QStringLiteral("_tileset.tres"), base + QStringLiteral(".tscn")};
}

bool hasTilemapLayer(const Sprite& sprite)
{
    for (int l = 0; l < sprite.layerCount(); ++l)
        if (sprite.layer(l).isTilemap())
            return true;
    return false;
}

bool exportGodotTilemap(const Sprite& sprite, const QString& basePath, QString* error)
{
    const Tileset& ts = sprite.tileset();
    if (!hasTilemapLayer(sprite) || ts.tiles.empty()) {
        if (error)
            *error = tr("O sprite não tem camada de tilemap com peças.");
        return false;
    }
    const QStringList paths = godotExportPaths(basePath);
    const QList<QPoint> coords = godotAtlasCoords(ts);

    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter writer(&buffer, "png");
    if (!writer.write(godotAtlasImage(ts))) {
        if (error)
            *error = tr("Não foi possível salvar %1.").arg(QFileInfo(paths[0]).fileName());
        return false;
    }
    const QString root = nodeName(QFileInfo(paths[2]).completeBaseName(), QStringLiteral("Mapa"));
    // Quadro k de uma peça animada dura o quadro k mod F da linha do tempo.
    std::vector<int> durations;
    for (int f = 0; f < sprite.frameCount(); ++f)
        durations.push_back(std::max(1, sprite.frame(f).durationMs));
    return writeFileSafely(paths[0], png, error)
           && writeFileSafely(paths[1], tilesetText(ts, coords, QFileInfo(paths[0]).fileName(), durations).toUtf8(),
                              error)
           && writeFileSafely(paths[2], sceneText(sprite, coords, QFileInfo(paths[1]).fileName(), root).toUtf8(),
                              error);
}
