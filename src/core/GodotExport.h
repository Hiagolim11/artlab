#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QPoint>
#include <QString>
#include <QStringList>

#include "Tilemap.h"

class Sprite;

// Exportação do tilemap para o Godot 4.3+: a folha de peças (atlas), um TileSet (.tres) com os terrenos no modo
// "Match Corners" e uma cena (.tscn) com um TileMapLayer por camada de tilemap.

// Posição de cada peça no atlas: cada terreno é um bloco 4×4 no layout kTerrainLayout, lado a lado; as outras peças
// vêm embaixo, em linhas de W = max(8, 4 × terrenos) colunas.
QList<QPoint> godotAtlasCoords(const Tileset& tileset);
// Nula sem peças. Com peças animadas, W × (maior número de quadros) colunas: o quadro k de uma peça fica em
// coords + (k·W, 0), o que no .tres é animation_separation = Vector2i(W − 1, 0).
QImage godotAtlasImage(const Tileset& tileset);

// tile_map_data de um TileMapLayer: uint16 versão 0 e, por célula com peça, int16 x, int16 y, uint16 fonte 0,
// uint16 atlas x, uint16 atlas y, uint16 alternativa 0 (little-endian).
QByteArray godotTileMapData(const TilemapGrid& grid, const QList<QPoint>& coords);

// <pasta>/<base>_tileset.png, <base>_tileset.tres e <base>.tscn (a extensão de basePath é ignorada).
QStringList godotExportPaths(const QString& basePath);

bool hasTilemapLayer(const Sprite& sprite);

// Grava os três arquivos. Recusa (com a mensagem em error) sem camada de tilemap ou sem peças.
bool exportGodotTilemap(const Sprite& sprite, const QString& basePath, QString* error);
