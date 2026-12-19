#pragma once

#include <QImage>
#include <QPoint>

// Girar em qualquer ângulo sem borrar nem criar cores novas.
enum class RotateMethod {
    RotSprite, // amplia 8× com Scale2x, gira por vizinho mais próximo e volta ao tamanho (linhas ficam limpas)
    Nearest,   // "Pixel a pixel": vizinho mais próximo direto
};

// Scale2x (EPX): cada pixel vira 2×2; um canto pega a cor de dois vizinhos iguais que formam uma diagonal.
// Fora da imagem conta como transparente; transparentes são todos iguais. Devolve ARGB32 com 2× o tamanho.
QImage scale2x(const QImage& image);

// Gira `image` `degrees` graus (positivo = horário) em torno do centro. O resultado cobre o retângulo girado
// (arredondado para fora); `offset` recebe a posição do canto dele em relação ao canto de `image`.
// Múltiplos de 90° são exatos e ±90° usa o deslocamento de "Girar 90°" ((w−h)/2, (h−w)/2).
// Só aparecem cores de `image` e transparente.
QImage rotatedImage(const QImage& image, int degrees, RotateMethod method, QPoint* offset = nullptr);
