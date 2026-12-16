#pragma once

#include <QList>
#include <QPoint>

// Linha de Bresenham em todos os octantes, incluindo as duas pontas.
QList<QPoint> linePoints(QPoint a, QPoint b);
