#pragma once

#include <QPoint>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QString>

#include <optional>

// Slice: região com nome e cor no sprite, igual em todos os quadros, para a engine (9-slice e pivô). bounds fica
// sempre dentro do sprite; center e pivot são relativos ao canto de bounds (o pivô vai de 0 até a largura/altura,
// inclusive: a borda de baixo é o "pé").
struct SpriteSlice
{
    QString name;
    QRgb color = qRgb(0x3A, 0x8F, 0xC0);
    QRect bounds;
    std::optional<QRect> center; // centro do 9-slice: o que fica fora dele não estica
    std::optional<QPoint> pivot;

    bool operator==(const SpriteSlice&) const = default;
};

constexpr int kMaxSlices = 256;

// Ajusta ao sprite: bounds cortado ao sprite (nullopt se ficar vazio), center cortado à slice (some se vazio),
// pivô entre 0 e a largura/altura.
std::optional<SpriteSlice> clampSlice(SpriteSlice slice, QSize spriteSize);
// Tamanho da tela: a slice anda offset e é cortada à tela nova; centro e pivô ficam no mesmo lugar do sprite,
// relativos ao canto novo. nullopt se sai inteira.
std::optional<SpriteSlice> moveSlice(const SpriteSlice& slice, QPoint offset, QSize newSize);
// Redimensionar sprite: cada borda vira borda × novo / antigo (divisão inteira), com no mínimo 1 px; o pivô idem.
// Não corta: passe o resultado por clampSlice.
SpriteSlice scaleSlice(const SpriteSlice& slice, QSize from, QSize to);
// Cor sugerida para a slice número n (8 cores em ciclo).
QRgb defaultSliceColor(int n);
