#pragma once

#include <QPoint>
#include <QSize>
#include <QString>

class Document;

// Onde a arte atual fica na tela nova: coluna 0 = esquerda, 1 = centro, 2 = direita; linha 0 = topo,
// 1 = centro, 2 = baixo.
struct CanvasAnchor
{
    int column = 1;
    int row = 1;
};

// Posição do canto da arte antiga na tela nova: (novo − antigo) × coluna / 2, idem para a linha
// (divisão inteira; negativo ao diminuir).
QPoint canvasOffset(QSize from, QSize to, CanvasAnchor anchor);

// Imagem › Tamanho da tela: todas as camadas e quadros ganham o tamanho novo, com a arte na âncora
// (o que sai da tela é cortado). Um passo de Desfazer ("Tamanho da tela"); limpa a seleção.
// false sem mudar nada: tamanho igual ao atual, fora de 1–Sprite::kMaxSize ou projeto grande demais
// (a mensagem vai para error, menos no tamanho igual).
bool resizeCanvas(Document& doc, QSize size, CanvasAnchor anchor, QString* error = nullptr);

// Imagem › Redimensionar sprite: amplia ou reduz a arte pelo vizinho mais próximo. Mesmas regras;
// passo "Redimensionar sprite".
bool scaleSprite(Document& doc, QSize size, QString* error = nullptr);
