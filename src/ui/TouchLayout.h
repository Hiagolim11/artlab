#pragma once

#include <QSize>

// Arranjo da janela de toque, pelo tamanho da janela em pixels lógicos (dp no Android):
// Tablet se largura ≥ 900 e altura ≥ 600; senão Deitado se altura < 500 e largura ≥ 600;
// senão Em pé (inclusive qualquer tamanho estranho).
enum class TouchLayout { Portrait, Landscape, Tablet };

TouchLayout chooseTouchLayout(QSize windowSize);

// Alvo de toque mínimo e espaço entre alvos, em pixels lógicos.
constexpr int kTouchTarget = 48;
constexpr int kTouchSpacing = 8;
