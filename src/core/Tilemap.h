#pragma once

#include <QImage>
#include <QPoint>
#include <QRgb>
#include <QSize>
#include <QString>

#include <array>
#include <vector>

// Tilemap: peças (tiles) de um tamanho só, guardadas no sprite, e camadas cuja imagem é uma grade de peças.
// Terrenos fazem o autotile por cantos: cada célula tem 4 cantos (TL=1, TR=2, BL=4, BR=8) e a máscara deles
// escolhe a peça (o modo "Match Corners" do Godot).

constexpr int kMaxTiles = 1024;
constexpr int kMaxTileSize = 256;
constexpr int kMaxTerrains = 32;
constexpr int kTilesetSheetColumns = 16; // folha das peças no .pxa

// Máscara de cada posição do molde 4×4 do terreno, linha a linha. Os cantos vizinhos batem: o bloco
// desenhado como uma imagem só não tem emendas. A máscara 0 (célula vazia) fica no canto de baixo à esquerda.
constexpr std::array<int, 16> kTerrainLayout = {8, 12, 6, 1, 14, 15, 13, 4, 3, 11, 7, 9, 0, 10, 5, 2};

struct TerrainInfo
{
    QString name;
    QRgb color = qRgb(0, 0, 0);
    // Peça de cada máscara; −1 = sem peça. tiles[0] é sempre −1 (sem nenhum canto, a célula fica vazia).
    std::array<int, 16> tiles = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

    bool operator==(const TerrainInfo&) const = default;
};

struct Tileset
{
    QSize tileSize;               // vazio = o sprite ainda não tem tileset
    std::vector<QImage> tiles;    // ARGB32, todas do tamanho tileSize
    std::vector<TerrainInfo> terrains;

    bool isEmpty() const { return tiles.empty(); }
    bool hasTileSize() const { return tileSize.width() > 0 && tileSize.height() > 0; }
};

struct TilemapGrid
{
    int columns = 0;
    int rows = 0;
    std::vector<int> cells; // linha a linha; −1 = vazia

    // −1 fora da grade.
    int at(int column, int row) const;
    bool contains(QPoint cell) const { return cell.x() >= 0 && cell.y() >= 0 && cell.x() < columns && cell.y() < rows; }

    bool operator==(const TilemapGrid&) const = default;
};

// Colunas e linhas que cobrem o sprite (arredonda para cima); 0×0 sem tamanho de peça.
QSize tilemapGridSize(QSize sprite, QSize tile);

// A grade desenhada no tamanho do sprite (ARGB32, fundo transparente). Células vazias ou com índice
// inválido ficam transparentes; peças que passam da borda são recortadas.
QImage renderTilemap(const TilemapGrid& grid, const Tileset& tileset, QSize sprite);

// O terreno e a máscara de uma peça; {−1, 0} para peça solta, −1 ou índice inválido.
struct TerrainCell
{
    int terrain = -1;
    int mask = 0;
};
TerrainCell terrainCellOf(const Tileset& tileset, int tile);

// Peça guia do molde: os quadrantes dos cantos da máscara preenchidos com a cor, o resto transparente.
// Num tamanho ímpar a metade da esquerda e a de cima ficam com o pixel a menos.
QImage terrainGuideTile(QSize tile, QRgb color, int mask);

// Pinta (ou apaga, com erase) o terreno numa célula: liga ou desliga os 4 cantos dela e acerta a peça dela e das
// 8 vizinhas. Só mudam células vazias ou do mesmo terreno; a célula pintada recebe o terreno mesmo que tenha
// outra peça. Uma máscara sem peça deixa a célula vazia. Devolve se alguma célula mudou.
bool paintTerrain(TilemapGrid& grid, const Tileset& tileset, int terrain, QPoint cell, bool erase);
