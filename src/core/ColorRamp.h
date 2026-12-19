#pragma once

#include <QList>
#include <QRgb>

// Rampa de cores para pixel art a partir de uma base: do escuro ao claro, com "hue shifting" (escurecer gira a
// matiz para o azul, 240°; clarear, para o amarelo, 60°, pelo caminho mais curto) e menos saturação nas pontas.
struct RampOptions
{
    QRgb base = qRgb(0xC0, 0x3A, 0x3A);
    int count = 5;          // 2–16
    int hueShift = 20;      // 0–90°: quanto as pontas giram (no máximo até o alvo)
    int saturationLoss = 10; // 0–50%: saturação a menos nas pontas
    int lightnessRange = 70; // 20–95%: distância de luminosidade entre as pontas

    bool operator==(const RampOptions&) const = default;
};

// Cores opacas, do escuro ao claro. Com número ímpar, a base fica exatamente no meio; cinza continua cinza.
QList<QRgb> colorRamp(const RampOptions& options);
