#pragma once

#include <QImage>

class Sprite;

// Junta as camadas visíveis do quadro, de baixo para cima, com a opacidade de cada camada.
// Resultado em ARGB32 (não pré-multiplicado), do tamanho do sprite.
QImage compositeFrame(const Sprite& sprite, int frame);
