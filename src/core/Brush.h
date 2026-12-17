#pragma once

#include <QImage>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include "Symmetry.h"

enum class BrushShape { Square, Round };

constexpr int kMaxBrushSize = 32;

struct BrushOptions
{
    int size = 1;
    BrushShape shape = BrushShape::Square;
    bool pixelPerfect = false; // só vale no Lápis com tamanho 1

    bool operator==(const BrushOptions&) const = default;
};

// Deslocamentos do pincel em relação ao pixel central, de -(n-1)/2 até n/2 em cada eixo.
// O tamanho é limitado a 1–32.
QList<QPoint> brushFootprint(int size, BrushShape shape);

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
