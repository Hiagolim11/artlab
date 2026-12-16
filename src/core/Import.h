#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>

#include <memory>

#include "Sprite.h"

// Ordem "natural": números comparados pelo valor ("f2" < "f10"), letras sem diferenciar maiúsculas.
bool naturalLess(const QString& a, const QString& b);

// Lê uma imagem para importar (até 2048×2048) em ARGB32. Em falha devolve imagem nula e a mensagem.
QImage loadImportImage(const QString& path, QString* error);

// Os sprites importados têm 1 camada, a paleta padrão e quadros de 100 ms; cel toda
// transparente fica nula. Em falha devolvem nullptr e a mensagem (pt-BR).
std::unique_ptr<Sprite> importPng(const QString& path, QString* error);
// Cada imagem vira um quadro, na ordem natural do nome do arquivo. Todas do mesmo tamanho.
// Recusa antes de ler tudo se quadros × tamanho passa de pixelBudget (o mesmo limite de abrir .pxa).
std::unique_ptr<Sprite> importPngSequence(QStringList paths, QString* error,
                                          qint64 pixelBudget = Sprite::kMaxProjectPixels);

struct SliceOptions
{
    int cellWidth = 16;
    int cellHeight = 16;
    int margin = 0;  // borda em volta da grade
    int spacing = 0; // entre as células
    bool dropEmptyAtEnd = true; // tira as células totalmente transparentes do fim

    bool operator==(const SliceOptions&) const = default;
};

// Quantas células inteiras cabem (colunas × linhas); 0 se nenhuma.
int sliceCount(QSize image, const SliceOptions& options);
// Quantos quadros a importação cria: as células, sem as totalmente transparentes do fim quando
// dropEmptyAtEnd (sobra pelo menos uma); 0 se nenhuma célula cabe.
int slicedFrameCount(const QImage& image, const SliceOptions& options);
// Fatia a imagem em células lidas linha a linha; cada célula vira um quadro.
std::unique_ptr<Sprite> importSpritesheet(const QString& path, const SliceOptions& options, QString* error);
