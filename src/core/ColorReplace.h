#pragma once

#include <QImage>
#include <QRect>
#include <QRgb>

// Imagem › Trocar cor.
enum class ReplaceScope { Cel, Layer, Sprite };

struct ColorReplaceOptions
{
    QRgb from = qRgba(0, 0, 0, 255);
    QRgb to = qRgba(255, 255, 255, 255);
    int tolerance = 0; // 0–100%, a mesma regra do balde (colorsMatch em FloodFill.h)
    ReplaceScope scope = ReplaceScope::Cel;

    bool operator==(const ColorReplaceOptions&) const = default;
};

// Troca, dentro de `area`, os pixels que combinam com `from` (colorsMatch, tolerância em %) por `to`
// (alfa 0 vira 0 puro). Devolve quantos pixels mudaram de valor.
int replaceColorIn(QImage& img, const QRect& area, QRgb from, QRgb to, int tolerancePercent);
