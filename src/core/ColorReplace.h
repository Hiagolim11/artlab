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
    int tolerance = 0; // 0–255: maior diferença aceita entre os canais R, G, B e A
    ReplaceScope scope = ReplaceScope::Cel;

    bool operator==(const ColorReplaceOptions&) const = default;
};

// O pixel bate com `from` se a maior diferença de canal (R, G, B, A) for ≤ tolerance.
// Alfa 0 conta como (0,0,0,0), dos dois lados.
bool colorMatches(QRgb pixel, QRgb from, int tolerance);

// Troca, dentro de `area`, os pixels que batem com `from` por `to` (alfa 0 vira 0 puro).
// Devolve quantos pixels mudaram de valor.
int replaceColorIn(QImage& img, const QRect& area, QRgb from, QRgb to, int tolerance);
