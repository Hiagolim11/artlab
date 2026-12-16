#pragma once

#include <QPoint>

#include <optional>

// Remove os cantos em "L" de um traço de 1 pixel, deixando as diagonais limpas.
// Recebe os pixels do caminho já interpolado, um por vez.
class PixelPerfectFilter
{
public:
    // Devolve o canto que deve ser desfeito, se o novo pixel formou um.
    // Um pixel igual ao último é ignorado.
    std::optional<QPoint> add(QPoint p);
    void reset();

private:
    std::optional<QPoint> a_; // penúltimo pixel mantido
    std::optional<QPoint> b_; // último pixel mantido
};
