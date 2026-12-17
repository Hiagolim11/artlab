#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRegion>

// Contas com a seleção de qualquer formato (QRegion de pixels).

// Máscara Grayscale8 do tamanho de `bounds`: 255 onde a região cobre, 0 fora.
QImage regionMask(const QRegion& region, const QRect& bounds);

// Região dos pixels ≠ 0 da máscara (Grayscale8, ou convertida), com o canto em topLeft.
// Monta por faixas (linhas iguais seguidas viram um retângulo só).
QRegion maskRegion(const QImage& mask, QPoint topLeft);

// Cópia do retângulo que envolve a região, com os pixels fora dela transparentes (ARGB32).
QImage maskedCopy(const QImage& img, const QRegion& region);
