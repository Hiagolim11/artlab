#include <QtTest>

#include <QJsonArray>
#include <set>

#include "CanvasOps.h"
#include "Document.h"
#include "FrameOps.h"
#include "Skeleton.h"
#include "Sprite.h"

namespace {

using J = SkeletonJoint;

QPoint at(const SpriteSkeleton& s, SkeletonJoint j)
{
    return s.joints[size_t(j)];
}

int partAt(const QImage& parts, int x, int y)
{
    return parts.constScanLine(y)[x];
}

int nonZero(const QImage& parts)
{
    int n = 0;
    for (int y = 0; y < parts.height(); ++y)
        for (int x = 0; x < parts.width(); ++x)
            n += partAt(parts, x, y) != 0 ? 1 : 0;
    return n;
}

QImage opaque(int w, int h)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(qRgba(120, 80, 60, 255));
    return img;
}

QPoint mid(QPoint a, QPoint b)
{
    return QPoint((a.x() + b.x()) / 2, (a.y() + b.y()) / 2);
}

BodyPart partOf(const QImage& parts, QPoint p)
{
    return BodyPart(partAt(parts, p.x(), p.y()));
}

} // namespace

class TstSkeleton : public QObject
{
    Q_OBJECT

private slots:
    void labelsMatchPixelLab()
    {
        QCOMPARE(skeletonLabel(J::Nose), QStringLiteral("NOSE"));
        QCOMPARE(skeletonLabel(J::RightArm), QStringLiteral("RIGHT ARM"));
        QCOMPARE(skeletonLabel(J::LeftEar), QStringLiteral("LEFT EAR"));
        std::set<QString> labels;
        for (int i = 0; i < kSkeletonJoints; ++i)
            labels.insert(skeletonLabel(SkeletonJoint(i)));
        QCOMPARE(int(labels.size()), kSkeletonJoints);
        QCOMPARE(skeletonJointFromLabel(QStringLiteral("RIGHT KNEE")), std::optional(J::RightKnee));
        QVERIFY(!skeletonJointFromLabel(QStringLiteral("TAIL")).has_value());
    }

    void namesInPortuguese()
    {
        QCOMPARE(skeletonJointName(J::RightArm), QStringLiteral("pulso dir."));
        QCOMPARE(skeletonJointName(J::Neck), QStringLiteral("pescoço"));
        QCOMPARE(bodyPartName(BodyPart::RightForearm), QStringLiteral("antebraço dir."));
        QCOMPARE(bodyPartName(BodyPart::Item), QStringLiteral("item"));
    }

    void sides()
    {
        QVERIFY(isRightSide(J::RightKnee));
        QVERIFY(!isLeftSide(J::RightKnee));
        QVERIFY(isLeftSide(J::LeftEye));
        QVERIFY(!isRightSide(J::LeftEye));
        QVERIFY(!isRightSide(J::Nose) && !isLeftSide(J::Nose));
        QVERIFY(!isRightSide(J::Neck) && !isLeftSide(J::Neck));
    }

    void defaultFrontInsideBounds()
    {
        const QRect bounds(10, 4, 21, 41);
        const SpriteSkeleton s = defaultSkeleton(bounds, SkeletonView::Front, false);
        for (const QPoint& p : s.joints)
            QVERIFY2(bounds.contains(p), qPrintable(QStringLiteral("%1,%2").arg(p.x()).arg(p.y())));
        QVERIFY(at(s, J::Nose).y() < at(s, J::Neck).y());
        QVERIFY(at(s, J::Neck).y() < at(s, J::RightHip).y());
        QVERIFY(at(s, J::RightHip).y() < at(s, J::RightKnee).y());
        QVERIFY(at(s, J::RightKnee).y() < at(s, J::RightLeg).y());
        QVERIFY(at(s, J::RightShoulder).x() < at(s, J::LeftShoulder).x());
        QCOMPARE(at(s, J::RightShoulder).x() - 10, 30 - at(s, J::LeftShoulder).x());
        QCOMPARE(s.view, SkeletonView::Front);
    }

    void defaultSideFacing()
    {
        const QRect bounds(10, 4, 21, 41);
        const SpriteSkeleton right = defaultSkeleton(bounds, SkeletonView::Side, false);
        const SpriteSkeleton left = defaultSkeleton(bounds, SkeletonView::Side, true);
        QVERIFY(at(right, J::Nose).x() > at(right, J::Neck).x());
        QVERIFY(at(left, J::Nose).x() < at(left, J::Neck).x());
        for (int i = 0; i < kSkeletonJoints; ++i) {
            QCOMPARE(left.joints[size_t(i)].x(), 10 + 30 - right.joints[size_t(i)].x());
            QCOMPARE(left.joints[size_t(i)].y(), right.joints[size_t(i)].y());
        }
        QVERIFY(left.facingLeft);
        QVERIFY(!right.facingLeft);
    }

    void defaultTinyBounds()
    {
        const SpriteSkeleton one = defaultSkeleton(QRect(5, 5, 1, 1), SkeletonView::Front, false);
        for (const QPoint& p : one.joints)
            QCOMPARE(p, QPoint(5, 5));
        const QRect small(0, 0, 3, 2);
        for (SkeletonView view : {SkeletonView::Front, SkeletonView::Side})
            for (bool facingLeft : {false, true})
                for (const QPoint& p : defaultSkeleton(small, view, facingLeft).joints)
                    QVERIFY(small.contains(p));
    }

    void partsNearestBone()
    {
        const QImage base = opaque(40, 60);
        const SpriteSkeleton s = defaultSkeleton(QRect(0, 0, 40, 60), SkeletonView::Front, false);
        const QImage parts = skeletonParts(base, s);
        QCOMPARE(parts.size(), base.size());
        QCOMPARE(parts.format(), QImage::Format_Grayscale8);
        QCOMPARE(partOf(parts, mid(at(s, J::RightElbow), at(s, J::RightArm))), BodyPart::RightForearm);
        QCOMPARE(partOf(parts, mid(at(s, J::Neck), at(s, J::Nose))), BodyPart::Head);
        QCOMPARE(partOf(parts, mid(at(s, J::RightHip), at(s, J::RightKnee))), BodyPart::RightThigh);
        const QPoint hips = mid(at(s, J::RightHip), at(s, J::LeftHip));
        QCOMPARE(partOf(parts, mid(at(s, J::Neck), hips)), BodyPart::Torso);
        QCOMPARE(partOf(parts, at(s, J::RightArm) + QPoint(0, 2)), BodyPart::RightForearm);
        for (int y = 0; y < parts.height(); ++y)
            for (int x = 0; x < parts.width(); ++x) {
                QVERIFY(partAt(parts, x, y) != int(BodyPart::Item));
                QVERIFY(partAt(parts, x, y) != int(BodyPart::None));
            }
    }

    void manualPartsWin()
    {
        QImage base = opaque(40, 60);
        base.setPixel(5, 5, qRgba(0, 0, 0, 0));
        SpriteSkeleton s = defaultSkeleton(QRect(0, 0, 40, 60), SkeletonView::Front, false);
        paintManualParts(s, base.size(), QPoint(20, 30), 1, BodyPart::Item);
        paintManualParts(s, base.size(), QPoint(5, 5), 1, BodyPart::Head);
        const QImage parts = skeletonParts(base, s);
        QCOMPARE(partOf(parts, QPoint(20, 30)), BodyPart::Item);
        QCOMPARE(partAt(parts, 5, 5), 0);
    }

    void brushSquare()
    {
        const QSize size(32, 32);
        SpriteSkeleton s;
        QVERIFY(s.manualParts.isNull());
        paintManualParts(s, size, QPoint(10, 10), 3, BodyPart::Head);
        QCOMPARE(s.manualParts.size(), size);
        QCOMPARE(s.manualParts.format(), QImage::Format_Grayscale8);
        QCOMPARE(nonZero(s.manualParts), 9);
        QCOMPARE(partAt(s.manualParts, 9, 9), int(BodyPart::Head));
        QCOMPARE(partAt(s.manualParts, 11, 11), int(BodyPart::Head));
        QCOMPARE(partAt(s.manualParts, 12, 10), 0);

        SpriteSkeleton two;
        paintManualParts(two, size, QPoint(10, 10), 2, BodyPart::Torso);
        QCOMPARE(nonZero(two.manualParts), 4);
        QCOMPARE(partAt(two.manualParts, 9, 9), int(BodyPart::Torso));
        QCOMPARE(partAt(two.manualParts, 10, 10), int(BodyPart::Torso));
        QCOMPARE(partAt(two.manualParts, 11, 10), 0);

        SpriteSkeleton zero;
        paintManualParts(zero, size, QPoint(10, 10), 0, BodyPart::Item);
        QCOMPARE(nonZero(zero.manualParts), 1);
        QCOMPARE(partAt(zero.manualParts, 10, 10), int(BodyPart::Item));

        SpriteSkeleton nine;
        paintManualParts(nine, size, QPoint(10, 10), 9, BodyPart::Item);
        QCOMPARE(nonZero(nine.manualParts), 64);
        QCOMPARE(partAt(nine.manualParts, 6, 6), int(BodyPart::Item));
        QCOMPARE(partAt(nine.manualParts, 13, 13), int(BodyPart::Item));
        QCOMPARE(partAt(nine.manualParts, 14, 10), 0);

        SpriteSkeleton corner;
        paintManualParts(corner, size, QPoint(0, 0), 4, BodyPart::Item);
        QCOMPARE(corner.manualParts.size(), size);
        QCOMPARE(nonZero(corner.manualParts), 4);
        QCOMPARE(partAt(corner.manualParts, 1, 1), int(BodyPart::Item));

        paintManualParts(s, size, QPoint(10, 10), 1, BodyPart::None);
        QCOMPARE(partAt(s.manualParts, 10, 10), 0);
        QCOMPARE(nonZero(s.manualParts), 8);
    }

    void moveAndScale()
    {
        SpriteSkeleton s;
        s.joints.fill(QPoint(3, 3));
        s.joints[size_t(J::LeftLeg)] = QPoint(38, 1);
        paintManualParts(s, QSize(40, 40), QPoint(1, 1), 1, BodyPart::Item);
        const SpriteSkeleton moved = moveSkeleton(s, QPoint(5, -2), QSize(40, 40));
        QCOMPARE(at(moved, J::Nose), QPoint(8, 1));
        QCOMPARE(at(moved, J::LeftLeg), QPoint(39, 0));
        QVERIFY(moved.manualParts.isNull() || moved.manualParts.size() == QSize(40, 40));
        QCOMPARE(nonZero(moved.manualParts), 0);

        SpriteSkeleton small;
        small.joints.fill(QPoint(10, 10));
        paintManualParts(small, QSize(32, 32), QPoint(10, 10), 1, BodyPart::Head);
        const SpriteSkeleton big = scaleSkeleton(small, QSize(32, 32), QSize(64, 64));
        QCOMPARE(at(big, J::Neck), QPoint(21, 21));
        QCOMPARE(big.manualParts.size(), QSize(64, 64));
        QCOMPARE(nonZero(big.manualParts), 4);
        for (int y = 20; y <= 21; ++y)
            for (int x = 20; x <= 21; ++x)
                QCOMPARE(partAt(big.manualParts, x, y), int(BodyPart::Head));
    }

    void baseFollowsFrames()
    {
        QCOMPARE(skeletonBaseAfterInsert(3, 2), 4);
        QCOMPARE(skeletonBaseAfterInsert(3, 4), 3);
        QCOMPARE(skeletonBaseAfterErase(3, 1, 5), 2);
        QCOMPARE(skeletonBaseAfterErase(3, 3, 5), 3);
        QCOMPARE(skeletonBaseAfterErase(3, 3, 3), 2);
        QCOMPARE(skeletonBaseAfterErase(3, 5, 5), 3);
        QCOMPARE(skeletonBaseAfterMove(3, 3, 0), 0);
        QCOMPARE(skeletonBaseAfterMove(3, 0, 5), 2);
        QCOMPARE(skeletonBaseAfterMove(3, 5, 0), 4);
        QCOMPARE(skeletonBaseAfterMove(3, 1, 2), 3);
    }

    void jsonRoundTrip()
    {
        SpriteSkeleton s = defaultSkeleton(QRect(2, 3, 20, 30), SkeletonView::Front, false);
        s.baseFrame = 2;
        s.facingLeft = true;
        s.joints[size_t(J::LeftEar)] = QPoint(0, 0);
        s.itemLeftHand = true;
        s.itemInFront = false;
        const QJsonObject json = skeletonToJson(s);
        QCOMPARE(json.value(QStringLiteral("view")).toString(), QStringLiteral("front"));
        QCOMPARE(json.value(QStringLiteral("joints")).toArray().size(), kSkeletonJoints);
        const std::optional<SpriteSkeleton> back = skeletonFromJson(json, QSize(32, 40), 5);
        QVERIFY(back.has_value());
        QVERIFY(*back == s);

        QJsonObject missing = json;
        QJsonArray joints = missing.value(QStringLiteral("joints")).toArray();
        joints.removeLast();
        missing.insert(QStringLiteral("joints"), joints);
        QVERIFY(!skeletonFromJson(missing, QSize(32, 40), 5).has_value());

        QJsonObject unknown = json;
        QJsonArray renamed = unknown.value(QStringLiteral("joints")).toArray();
        QJsonObject first = renamed.at(0).toObject();
        first.insert(QStringLiteral("label"), QStringLiteral("TAIL"));
        renamed.replace(0, first);
        unknown.insert(QStringLiteral("joints"), renamed);
        QVERIFY(!skeletonFromJson(unknown, QSize(32, 40), 5).has_value());

        SpriteSkeleton far = s;
        far.joints[size_t(J::Nose)] = QPoint(500, 500);
        far.baseFrame = 9;
        const std::optional<SpriteSkeleton> clamped = skeletonFromJson(skeletonToJson(far), QSize(32, 32), 3);
        QVERIFY(clamped.has_value());
        QCOMPARE(at(*clamped, J::Nose), QPoint(31, 31));
        QCOMPARE(clamped->baseFrame, 2);
    }
    void setSkeletonUndo()
    {
        Document doc(Sprite::create(32, 32));
        QImage cel(32, 32, QImage::Format_ARGB32);
        cel.fill(Qt::transparent);
        cel.setPixel(4, 4, qRgba(200, 10, 10, 255));
        QVERIFY(doc.sprite().setCel(0, 0, cel));
        const QImage before = doc.sprite().cel(0, 0);
        const SpriteSkeleton s = defaultSkeleton(QRect(0, 0, 32, 32), SkeletonView::Front, false);
        QVERIFY(!doc.sprite().skeleton().has_value());
        QVERIFY(setSkeleton(doc, s, QStringLiteral("Esqueleto padrão")));
        QVERIFY(doc.sprite().skeleton().has_value());
        QVERIFY(*doc.sprite().skeleton() == s);
        QCOMPARE(doc.undoStack().undoText(), QStringLiteral("Esqueleto padrão"));
        doc.undoStack().undo();
        QVERIFY(!doc.sprite().skeleton().has_value());
        doc.undoStack().redo();
        QVERIFY(*doc.sprite().skeleton() == s);
        const int count = doc.undoStack().count();
        QVERIFY(!setSkeleton(doc, s, QStringLiteral("Esqueleto padrão")));
        QCOMPARE(doc.undoStack().count(), count);
        QCOMPARE(doc.sprite().cel(0, 0), before);
    }

    void frameOpsMoveBase()
    {
        Document doc(Sprite::create(16, 16));
        QCOMPARE(addFrame(doc, 0, false), 1);
        QCOMPARE(addFrame(doc, 1, false), 2);
        doc.undoStack().clear();
        SpriteSkeleton s = defaultSkeleton(QRect(0, 0, 16, 16), SkeletonView::Side, false);
        s.baseFrame = 1;
        doc.sprite().skeleton() = s;
        QCOMPARE(addFrame(doc, 0, false), 1);
        QCOMPARE(doc.sprite().skeleton()->baseFrame, 2);
        QVERIFY(deleteFrame(doc, 0));
        QCOMPARE(doc.sprite().skeleton()->baseFrame, 1);
        QVERIFY(moveFrame(doc, 1, 2));
        QCOMPARE(doc.sprite().skeleton()->baseFrame, 2);
        QCOMPARE(addLinkedFrame(doc, 0), 1);
        QCOMPARE(doc.sprite().skeleton()->baseFrame, 3);
        while (doc.undoStack().canUndo())
            doc.undoStack().undo();
        QCOMPARE(doc.sprite().skeleton()->baseFrame, 1);
    }

    void canvasOpsMoveSkeleton()
    {
        Document doc(Sprite::create(32, 32));
        SpriteSkeleton s;
        s.joints.fill(QPoint(10, 10));
        paintManualParts(s, QSize(32, 32), QPoint(10, 10), 1, BodyPart::Head);
        doc.sprite().skeleton() = s;
        QVERIFY(resizeCanvas(doc, QSize(40, 40), CanvasAnchor{1, 1}));
        QCOMPARE(at(*doc.sprite().skeleton(), J::Neck), QPoint(14, 14));
        QCOMPARE(doc.sprite().skeleton()->manualParts.size(), QSize(40, 40));
        QCOMPARE(partAt(doc.sprite().skeleton()->manualParts, 14, 14), int(BodyPart::Head));
        QCOMPARE(nonZero(doc.sprite().skeleton()->manualParts), 1);
        doc.undoStack().undo();
        QCOMPARE(at(*doc.sprite().skeleton(), J::Neck), QPoint(10, 10));
        QVERIFY(*doc.sprite().skeleton() == s);
        QVERIFY(scaleSprite(doc, QSize(64, 64)));
        QCOMPARE(at(*doc.sprite().skeleton(), J::Neck), QPoint(21, 21));
        QCOMPARE(nonZero(doc.sprite().skeleton()->manualParts), 4);
    }
};

QTEST_MAIN(TstSkeleton)
#include "tst_skeleton.moc"
