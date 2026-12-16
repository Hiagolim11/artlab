#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include <optional>

class Sprite;

// Junta as camadas visíveis do quadro (ou todas, com includeHidden), de baixo para cima, com a
// opacidade de cada camada. Resultado em ARGB32 (não pré-multiplicado), do tamanho do sprite.
QImage compositeFrame(const Sprite& sprite, int frame, bool includeHidden = false);

// Refaz só `region` (recortada ao sprite) em target, que é ARGB32 do tamanho do sprite.
void compositeRegion(QImage& target, const Sprite& sprite, int frame, const QRect& region);

// Cor visível (composta) no pixel; nullopt fora do sprite.
std::optional<QRgb> colorAt(const Sprite& sprite, int frame, QPoint p);
