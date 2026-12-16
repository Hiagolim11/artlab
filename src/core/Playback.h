#pragma once

#include <QList>
#include <QtGlobal>

class Sprite;

QList<int> frameDurations(const Sprite& sprite);
// Instante em que o quadro começa: soma das durações antes dele.
qint64 frameStartMs(const QList<int>& durations, int frame);
// Quadro mostrado no instante `ms` desde o começo do quadro 0. Com loop, o tempo dá a volta;
// sem loop, para no último quadro. Lista vazia ou ms negativo → 0.
int frameAtMs(const QList<int>& durations, qint64 ms, bool loop);
