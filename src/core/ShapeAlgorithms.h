#pragma once

#include <QList>
#include <QPoint>
#include <QRect>

// Retângulo inclusivo entre dois cantos, normalizado.
QRect rectFromCorners(QPoint a, QPoint b);

// Contorno ou retângulo cheio, sem pontos repetidos.
QList<QPoint> rectanglePoints(const QRect& r, bool filled);

// Elipse inscrita em r (algoritmo de elipse em retângulo de A. Zingl), contorno ou cheia,
// sem pontos repetidos. Funciona com larguras e alturas pares e ímpares.
QList<QPoint> ellipsePoints(const QRect& r, bool filled);

// Fim da linha travado em 0°, 45°, 90° ou 2:1, no quadrante de to − from.
QPoint constrainLineEnd(QPoint from, QPoint to);

// Quadrado de lado max(|dx|, |dy|) + 1, a partir de from na direção de to.
QRect constrainSquare(QPoint from, QPoint to);
