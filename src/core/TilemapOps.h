#pragma once

#include <QImage>
#include <QPoint>
#include <QRgb>
#include <QSize>
#include <QString>

#include "Sprite.h"

class Document;

// Operações de tilemap; cada uma é um passo de desfazer e devolve −1 (ou false/0) sem empilhar nada quando não há
// o que fazer. Os pixels das peças mudam pelo próprio mapa (Document::notifyPixelsChanged).

// Camada de tilemap nova acima de `above` (no mesmo grupo, como addLayer), chamada "Tilemap N". O tamanho da peça
// (1–kMaxTileSize) vale para o sprite todo: só pode ser diferente do atual enquanto não há peças. Passo
// "Nova camada de tilemap". Devolve o índice da camada.
int addTilemapLayer(Document& doc, int above, QSize tileSize);

// Peça nova no fim do tileset, com a imagem no canto de cima à esquerda (o resto transparente; o que passar é
// cortado). Recusa sem tamanho de peça ou com kMaxTiles peças. Passo "Nova peça". Devolve o índice.
int addTile(Document& doc, const QImage& image = {});

// Apaga a peça: as células com ela ficam vazias, os índices acima descem um e os encaixes de terreno com ela viram
// −1. Passo "Apagar peça".
bool deleteTile(Document& doc, int tile);

// Fatia a imagem em peças do tamanho atual (sem tileset ainda, do tamanho dado) e acrescenta as que têm algum pixel
// visível, até kMaxTiles. Sobras da borda que não formam uma peça inteira são ignoradas. Passo "Importar tileset".
// Devolve quantas entraram.
int importTiles(Document& doc, const QImage& sheet, QSize tileSizeIfEmpty = {});

// Terreno novo com 15 peças guia (terrainGuideTile, uma por máscara 1–15). Se `layer` é uma camada de tilemap
// editável com um espaço 4×4 vazio, carimba o molde (kTerrainLayout) no primeiro (de cima para baixo, da esquerda
// para a direita); `stamped` diz se carimbou. Passo "Novo terreno". Devolve o índice do terreno.
int addTerrain(Document& doc, int layer, const QString& name, QRgb color, bool* stamped = nullptr);

// Quantos quadros a peça tem (limitado a 1–kMaxTileFrames): os novos copiam o último, diminuir apaga do fim. Se a
// linha do tempo tem menos quadros que isso, acrescenta quadros ligados ao último (como addLinkedFrame) no mesmo
// passo. Passo "Animar peça" (count > 1) ou "Parar animação" (count 1); false sem mudança ou com peça inválida.
bool setTileFrameCount(Document& doc, int tile, int count);
// O mesmo em todas as peças do terreno, num passo "Animar terreno" ("Parar animação" com count 1).
bool setTerrainFrameCount(Document& doc, int terrain, int count);

// Um traço do pincel de peça ou de terreno: muda a grade e redesenha na hora; finish() empilha um único passo com
// o texto dado (nada se a grade não mudou). Destruir sem finish() desfaz o que o traço mudou.
class TilemapStroke
{
public:
    TilemapStroke(Document& doc, int layer); // inativo se a camada não é de tilemap ou não pode ser editada
    ~TilemapStroke();
    TilemapStroke(const TilemapStroke&) = delete;
    TilemapStroke& operator=(const TilemapStroke&) = delete;

    bool isActive() const { return active_; }
    // tile −1 esvazia a célula; célula fora da grade ou peça inválida não fazem nada.
    void stampTile(QPoint cell, int tile);
    void paintTerrain(QPoint cell, int terrain, bool erase);
    bool finish(const QString& text);
    void cancel();

private:
    void setCells(const TilemapGrid& next);

    Document& doc_;
    int layer_;
    bool active_ = false;
    bool changed_ = false;
    SpriteStructure before_;
};
