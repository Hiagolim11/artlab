#pragma once

#include <QPainter>
#include <QString>

// Modo de mistura de uma camada (ou grupo) sobre o que está abaixo. Só modos separáveis, que o QPainter faz.
enum class BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    HardLight,
    SoftLight,
    Difference,
    Exclusion,
    Addition,
};

inline constexpr int kBlendModeCount = 13;

QPainter::CompositionMode compositionMode(BlendMode mode);
// Chave no .pxa ("multiply"…); blendFromKey devolve Normal para chave desconhecida.
QString blendKey(BlendMode mode);
BlendMode blendFromKey(const QString& key);
// Nome para a interface ("Multiplicar"…).
QString blendName(BlendMode mode);
