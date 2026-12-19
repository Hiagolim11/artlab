#pragma once

#include <QImage>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QRgb>
#include <QString>

#include "Symmetry.h"

// Custom = pincel personalizado: um pedaço da arte (BrushOptions::image) é a ponta.
enum class BrushShape { Square, Round, Custom };

constexpr int kMaxBrushSize = 32;
constexpr int kMaxCustomBrushSide = 64;

struct BrushOptions
{
    int size = 1;
    BrushShape shape = BrushShape::Square;
    bool pixelPerfect = false; // só vale no Lápis com tamanho 1 e ponta quadrada ou redonda
    QImage image;               // ponta personalizada (ARGB32); fica guardada mesmo com outra forma escolhida
    bool imageUsesColor = false; // Custom: pinta o formato na cor dada em vez das cores da imagem

    bool operator==(const BrushOptions&) const = default;
};

// Deslocamentos do pincel em relação ao pixel central, de -(n-1)/2 até n/2 em cada eixo.
// O tamanho é limitado a 1–32. Custom aqui vale como Square.
QList<QPoint> brushFootprint(int size, BrushShape shape);
// O mesmo para as opções inteiras: com Custom, os pixels de alfa > 0 da imagem, com a mesma âncora
// (−(L−1)/2 … L/2); Custom sem imagem vale como Square do tamanho escolhido.
QList<QPoint> brushFootprint(const BrushOptions& brush);

// Um pixel pintado pelo pincel e a cor dele.
struct BrushDab
{
    QPoint pixel;
    QRgb color;
};

// Como brushPixels, com a cor de cada pixel: a da imagem (Custom sem imageUsesColor) ou `color`. As cópias
// espelhadas levam a cor do pixel de origem, então o desenho do pincel espelha junto.
QList<BrushDab> brushDabs(const QList<QPoint>& centers, const BrushOptions& brush, const SymmetryOptions& symmetry,
                          QSize bounds, bool wrap, QRgb color);

// A ponta personalizada tirada de `content` (o que a seleção copiou): sem as bordas transparentes.
// Nulo, com a mensagem em `error`, se não sobrar nada ou se passar de kMaxCustomBrushSide em algum lado.
QImage customBrushImage(const QImage& content, QString* error = nullptr);

// O pixel dobrado para dentro de `size` (modo ladrilho): x mod largura, y mod altura, sempre ≥ 0.
QPoint wrapPixel(QPoint p, QSize size);

// Pixels que o pincel cobre em cada centro, com as cópias espelhadas (pode repetir pixels). Sem
// `wrap`, só os de dentro de `bounds`; com `wrap`, os de fora são dobrados para dentro (wrapPixel).
QList<QPoint> brushPixels(const QList<QPoint>& centers, const BrushOptions& brush, const SymmetryOptions& symmetry,
                          QSize bounds, bool wrap = false);

// Pinta o pincel em cada centro e nas cópias espelhadas, recortado à imagem; pula pixels que
// já têm a cor. Devolve o retângulo dos pixels que mudaram (vazio se nenhum).
QRect stampPixels(QImage& image, const QList<QPoint>& centers, const BrushOptions& brush,
                  const SymmetryOptions& symmetry, QRgb color);
