#pragma once

#include <QImage>
#include <QList>
#include <QRgb>

struct OnionSettings;

constexpr QRgb kOnionBefore = qRgb(0xe0, 0x43, 0x4f); // quadros anteriores: vermelho
constexpr QRgb kOnionAfter = qRgb(0x5c, 0xc8, 0xff);  // quadros seguintes: azul

struct OnionFrame
{
    int frame;
    QRgb tint;
    int opacityPercent;

    bool operator==(const OnionFrame&) const = default;
};

// Quadros do onion skin a desenhar, do mais longe para o mais perto (na mesma distância, o de
// antes primeiro). À distância d de n quadros daquele lado, a opacidade é
// round(opacidade × (n − d + 1) / n). Desligado → vazio. Não dá a volta.
QList<OnionFrame> onionFrames(const OnionSettings& settings, int current, int frameCount);

// Silhueta para o onion: cada pixel com a cor `tint` e o alfa original (ARGB32).
QImage onionSilhouette(const QImage& composite, QRgb tint);
