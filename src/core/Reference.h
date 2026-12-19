#pragma once

#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QRgb>
#include <QSize>
#include <QString>

#include <optional>

class Sprite;

// Camada de referência: uma imagem guardada na camada (as cels dela ficam vazias), mostrada só no editor.
// Nunca é exportada, não entra na prévia e não se pinta nela.

// Lado máximo da imagem de referência; maior é reduzida ao abrir.
constexpr int kMaxReferenceSide = 4096;

// Onde a imagem aparece, em pixels do sprite: inteira, sem distorcer, centralizada (amplia ou reduz).
QRectF referenceRect(QSize image, QSize sprite);

// Cor da referência visível mais de cima cujo pixel em spritePoint tem alfa > 0 (a cor da imagem, sem a
// opacidade da camada); nullopt se nenhuma.
std::optional<QRgb> referenceColorAt(const Sprite& sprite, QPointF spritePoint);

// Referência abaixo de todas as camadas normais: aparece por trás do desenho; senão, por cima.
bool referenceBehind(const Sprite& sprite, int layer);

// Lê a imagem em ARGB32, reduzida para caber em kMaxReferenceSide. Nula e a mensagem (pt-BR) se falhar.
QImage loadReferenceImage(const QString& path, QString* error);
