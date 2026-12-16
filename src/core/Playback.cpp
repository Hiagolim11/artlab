#include "Playback.h"

#include "Sprite.h"

#include <algorithm>

QList<int> frameDurations(const Sprite& sprite)
{
    QList<int> out;
    out.reserve(sprite.frameCount());
    for (int f = 0; f < sprite.frameCount(); ++f)
        out.append(sprite.frame(f).durationMs);
    return out;
}

qint64 frameStartMs(const QList<int>& durations, int frame)
{
    qint64 start = 0;
    const int end = std::clamp(frame, 0, int(durations.size()));
    for (int i = 0; i < end; ++i)
        start += std::max(durations.at(i), 1);
    return start;
}

int frameAtMs(const QList<int>& durations, qint64 ms, bool loop)
{
    if (durations.isEmpty() || ms < 0)
        return 0;
    const qint64 total = frameStartMs(durations, int(durations.size()));
    if (loop)
        ms %= total;
    else if (ms >= total)
        return int(durations.size()) - 1;
    qint64 end = 0;
    for (int i = 0; i < durations.size(); ++i) {
        end += std::max(durations.at(i), 1);
        if (ms < end)
            return i;
    }
    return int(durations.size()) - 1;
}
