#pragma once

#include <QImage>
#include <QRgb>
#include <QString>

#include <vector>

// Troca de uma cor por outra numa variação de paleta (cor exata, com o alfa).
struct ColorSwap
{
    QRgb from = 0;
    QRgb to = 0;

    bool operator==(const ColorSwap&) const = default;
};

// Variação de paleta: o mesmo desenho com algumas cores trocadas (slime verde → vermelho). Só para mostrar e
// exportar: o desenho não muda. Guarda só as cores que mudam.
struct PaletteVariant
{
    QString name;
    std::vector<ColorSwap> swaps;

    bool operator==(const PaletteVariant&) const = default;
};

constexpr int kMaxPaletteVariants = 64;

// A cor que `color` vira na variação (ela mesma se não há troca).
QRgb variantColor(const PaletteVariant& variant, QRgb color);
// Tira trocas sem efeito (from == to), de cor totalmente transparente e com from repetido (fica a primeira).
PaletteVariant cleanVariant(PaletteVariant variant);
// Cópia ARGB32 da imagem com as cores trocadas; pixel com alfa 0 nunca troca. Imagem nula volta nula.
QImage applyPaletteVariant(const QImage& image, const PaletteVariant& variant);
