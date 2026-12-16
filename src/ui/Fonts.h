#pragma once

#include <QStringList>

// Registra as fontes embutidas (Pixelify Sans, Jacquard 24, Jacquarda Bastarda 9; licença OFL)
// uma vez por processo e devolve as famílias. Chamadas seguintes devolvem a mesma lista.
// Precisa de um QGuiApplication já criado.
QStringList registerBundledFonts();
