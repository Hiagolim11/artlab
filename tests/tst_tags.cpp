#include <QtTest>

#include "Tags.h"

namespace {

FrameTag tag(int from, int to, TagDirection d = TagDirection::Forward)
{
    FrameTag t;
    t.from = from;
    t.to = to;
    t.direction = d;
    return t;
}

QList<QPair<int, int>> ranges(const std::vector<FrameTag>& tags)
{
    QList<QPair<int, int>> out;
    for (const FrameTag& t : tags)
        out.append({t.from, t.to});
    return out;
}

using R = QList<QPair<int, int>>;

} // namespace

class TstTags : public QObject
{
    Q_OBJECT

private slots:
    void sequenceByDirection()
    {
        QCOMPARE(tagSequence(tag(2, 4)), (QList<int>{2, 3, 4}));
        QCOMPARE(tagSequence(tag(2, 4, TagDirection::Reverse)), (QList<int>{4, 3, 2}));
        QCOMPARE(tagSequence(tag(2, 4, TagDirection::PingPong)), (QList<int>{2, 3, 4, 3}));
        QCOMPARE(tagSequence(tag(5, 5, TagDirection::PingPong)), (QList<int>{5}));
        QCOMPARE(tagSequence(tag(1, 2, TagDirection::PingPong)), (QList<int>{1, 2}));
    }

    void directionKeys()
    {
        for (TagDirection d : {TagDirection::Forward, TagDirection::Reverse, TagDirection::PingPong})
            QCOMPARE(tagDirectionFromKey(tagDirectionKey(d)), std::optional<TagDirection>(d));
        QCOMPARE(tagDirectionKey(TagDirection::Forward), QStringLiteral("forward"));
        QCOMPARE(tagDirectionKey(TagDirection::Reverse), QStringLiteral("reverse"));
        QCOMPARE(tagDirectionKey(TagDirection::PingPong), QStringLiteral("pingpong"));
        QVERIFY(!tagDirectionFromKey(QStringLiteral("x")));
    }

    void insertShifts()
    {
        std::vector<FrameTag> t{tag(1, 2), tag(4, 5)};
        shiftTagsForInsert(t, 3);
        QCOMPARE(ranges(t), (R{{1, 3}, {5, 6}}));
        std::vector<FrameTag> u{tag(1, 2)};
        shiftTagsForInsert(u, 1);
        QCOMPARE(ranges(u), (R{{2, 3}}));
        std::vector<FrameTag> v{tag(1, 2)};
        shiftTagsForInsert(v, 2);
        QCOMPARE(ranges(v), (R{{1, 3}}));
    }

    void eraseShrinksAndDrops()
    {
        std::vector<FrameTag> t{tag(1, 2), tag(4, 4)};
        shiftTagsForErase(t, 4);
        QCOMPARE(ranges(t), (R{{1, 2}}));
        shiftTagsForErase(t, 0);
        QCOMPARE(ranges(t), (R{{0, 1}}));
        std::vector<FrameTag> u{tag(1, 2)};
        shiftTagsForErase(u, 1);
        QCOMPARE(ranges(u), (R{{1, 1}}));
    }

    void overlap()
    {
        const std::vector<FrameTag> t{tag(1, 2), tag(5, 6)};
        QCOMPARE(overlappingTag(t, 2, 3), 0);
        QCOMPARE(overlappingTag(t, 3, 4), -1);
        QCOMPARE(overlappingTag(t, 6, 9), 1);
        QCOMPARE(overlappingTag(t, 1, 2, 0), -1);
        QCOMPARE(overlappingTag(t, 0, 9, 0), 1);
    }

    void defaultColorsCycle()
    {
        QVERIFY(defaultTagColor(0) != defaultTagColor(1));
        QCOMPARE(defaultTagColor(8), defaultTagColor(0));
        QCOMPARE(qAlpha(defaultTagColor(3)), 255);
    }
};

QTEST_MAIN(TstTags)
#include "tst_tags.moc"
