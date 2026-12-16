#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>

struct GifFrame
{
    QImage image;
    int durationMs = 100;
};

// Atraso do GIF em centésimos de segundo: round(ms / 10), limitado a 1–65535.
int gifDelayCentiseconds(int ms);

// GIF89a com loop infinito (NETSCAPE2.0) e uma tabela de cores local por quadro, sempre com um
// índice transparente. Pixel com alfa < 128 vira transparente; o resto fica opaco. Até 255 cores
// opacas ficam exatas; acima disso, median cut. Cada quadro limpa o anterior (descarte 2).
// Vazio se a lista for vazia ou os quadros tiverem tamanhos diferentes.
QByteArray encodeGif(const QList<GifFrame>& frames);
