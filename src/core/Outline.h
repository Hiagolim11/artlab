#pragma once

#include <QImage>
#include <QRect>
#include <QRgb>

// Imagem › Contorno: contorno de 1 pixel.
struct OutlineOptions
{
    QRgb color = qRgba(0, 0, 0, 255);
    bool inside = false;  // false: pinta os transparentes encostados no desenho; true: a borda do desenho
    bool corners = false; // a diagonal também conta (8 vizinhos em vez de 4)

    bool operator==(const OutlineOptions&) const = default;
};

// Cópia de `source` com o contorno pintado nos pixels de `area` (recortada à imagem). Transparente =
// alfa 0; fora de `area` conta como transparente. Decide só pela imagem de antes.
QImage outlined(const QImage& source, const QRect& area, const OutlineOptions& o);
