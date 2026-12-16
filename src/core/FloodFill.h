#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

class Document;

// Duas cores combinam se a maior diferença entre os canais RGBA não passa de
// round(tolerância × 255 / 100). Pixels com alfa 0 contam todos como (0, 0, 0, 0).
bool colorsMatch(QRgb a, QRgb b, int tolerancePercent);

// Preenche a partir da semente: contíguo (vizinhança 4, por linhas, sem recursão) ou global.
// A imagem precisa ser ARGB32. Devolve o retângulo dos pixels que mudaram.
QRect floodFill(QImage& image, QPoint seed, QRgb color, int tolerancePercent, bool contiguous);

// Balde na cel (layer, frame): um passo "Preencher". false se a camada não pode ser editada,
// a semente está fora do sprite ou nada mudou.
bool fillAt(Document& doc, int layer, int frame, QPoint seed, QRgb color, int tolerancePercent, bool contiguous);
