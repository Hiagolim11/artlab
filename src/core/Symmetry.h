#pragma once

#include <QList>
#include <QPoint>
#include <QSize>

// Espelhamento das ferramentas de desenho.
// horizontal = esquerda↔direita (eixo vertical em x = axisX2 / 2);
// vertical = cima↔baixo (eixo horizontal em y = axisY2 / 2).
// Os eixos são guardados em meios-pixels; -1 = centro do sprite.
struct SymmetryOptions
{
    bool horizontal = false;
    bool vertical = false;
    int axisX2 = -1;
    int axisY2 = -1;

    bool operator==(const SymmetryOptions&) const = default;
};

// O pixel e suas cópias espelhadas: p primeiro, sem repetidos.
QList<QPoint> symmetricPixels(QPoint p, const SymmetryOptions& s, QSize sprite);
