#pragma once

#include <QList>
#include <QPoint>
#include <QRgb>

#include <optional>

// Tinta do Lápis. Normal: pinta a cor. Shade: troca o pixel pela cor vizinha na paleta.
// Dither: só pinta as casas (x + y) pares de um xadrez fixo na imagem.
enum class Ink { Normal, Shade, Dither };

// A cor `step` posições adiante na paleta (limitada às pontas), a partir da primeira ocorrência de
// `pixel`. nullopt se o pixel é transparente ou a cor não está na paleta.
std::optional<QRgb> shadeColor(QRgb pixel, const QList<QRgb>& palette, int step);

// Casa "pintável" do pontilhado: (x + y) par.
bool ditherHit(QPoint p);
