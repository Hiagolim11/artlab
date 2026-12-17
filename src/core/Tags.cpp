#include "Tags.h"

#include <algorithm>
#include <array>

QString tagDirectionKey(TagDirection direction)
{
    switch (direction) {
    case TagDirection::Reverse:
        return QStringLiteral("reverse");
    case TagDirection::PingPong:
        return QStringLiteral("pingpong");
    case TagDirection::Forward:
        break;
    }
    return QStringLiteral("forward");
}

std::optional<TagDirection> tagDirectionFromKey(const QString& key)
{
    for (TagDirection d : {TagDirection::Forward, TagDirection::Reverse, TagDirection::PingPong})
        if (key == tagDirectionKey(d))
            return d;
    return std::nullopt;
}

QList<int> tagSequence(const FrameTag& tag)
{
    QList<int> frames;
    for (int f = tag.from; f <= tag.to; ++f)
        frames.append(f);
    if (tag.direction == TagDirection::Reverse)
        std::reverse(frames.begin(), frames.end());
    else if (tag.direction == TagDirection::PingPong)
        for (int f = tag.to - 1; f > tag.from; --f)
            frames.append(f);
    return frames;
}

void shiftTagsForInsert(std::vector<FrameTag>& tags, int index)
{
    for (FrameTag& t : tags) {
        if (index <= t.from) {
            ++t.from;
            ++t.to;
        } else if (index <= t.to + 1) {
            ++t.to;
        }
    }
}

void shiftTagsForErase(std::vector<FrameTag>& tags, int index)
{
    for (FrameTag& t : tags) {
        if (index < t.from) {
            --t.from;
            --t.to;
        } else if (index <= t.to) {
            --t.to;
        }
    }
    std::erase_if(tags, [](const FrameTag& t) { return t.to < t.from; });
}

int overlappingTag(const std::vector<FrameTag>& tags, int from, int to, int ignore)
{
    for (int i = 0; i < int(tags.size()); ++i)
        if (i != ignore && tags[size_t(i)].from <= to && from <= tags[size_t(i)].to)
            return i;
    return -1;
}

QRgb defaultTagColor(int n)
{
    static constexpr std::array<QRgb, 8> kColors{
        0xFFC03A3A, 0xFFD9822B, 0xFFD4C23A, 0xFF4FA34F, 0xFF3A8FC0, 0xFF7B4FC0, 0xFFC04F9A, 0xFF8A8A8A,
    };
    return kColors[size_t(((n % 8) + 8) % 8)];
}
