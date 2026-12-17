#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRegion>
#include <QSize>
#include <QVector>

// Contas com a seleção de qualquer formato (QRegion de pixels).

// Máscara Grayscale8 do tamanho de `bounds`: 255 onde a região cobre, 0 fora.
QImage regionMask(const QRegion& region, const QRect& bounds);

// Região dos pixels ≠ 0 da máscara (Grayscale8, ou convertida), com o canto em topLeft.
// Monta por faixas (linhas iguais seguidas viram um retângulo só).
QRegion maskRegion(const QImage& mask, QPoint topLeft);

// Varinha mágica: pixels que combinam com o da semente (regra e tolerância do balde), contíguos
// (vizinhança 4) ou em toda a cel. Cel nula = tudo transparente. Semente fora do sprite → vazia.
QRegion wandRegion(const QImage& cel, QSize spriteSize, QPoint seed, int tolerancePercent, bool contiguous);

// Laço: o contorno (fechado do último ponto ao primeiro) seleciona os pixels com o centro dentro dele,
// pela regra não-zero (laços que se cruzam ficam cheios), mais os pixels por onde a linha passa.
// Recortado ao sprite.
QRegion lassoRegion(const QVector<QPoint>& points, QSize spriteSize);

// Shift soma, Alt tira; sem tecla, a forma nova substitui a seleção.
enum class SelectionMode { Replace, Add, Subtract };
QRegion combineSelection(const QRegion& current, const QRegion& shape, SelectionMode mode);

// Cópia do retângulo que envolve a região, com os pixels fora dela transparentes (ARGB32).
QImage maskedCopy(const QImage& img, const QRegion& region);
