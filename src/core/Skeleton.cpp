#include "Skeleton.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QPointF>

#include <algorithm>
#include <cmath>

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("Skeleton", text);
}

using J = SkeletonJoint;

struct JointInfo {
    const char* label;
    const char* name;
    double frontX, frontY;
    double sideX, sideY; // olhando à direita
};

// Ordem do enum (a do PixelLab).
constexpr std::array<JointInfo, kSkeletonJoints> kJoints{{
    {"NOSE", QT_TRANSLATE_NOOP("Skeleton", "nariz"), .50, .12, .64, .12},
    {"NECK", QT_TRANSLATE_NOOP("Skeleton", "pescoço"), .50, .24, .48, .24},
    {"RIGHT SHOULDER", QT_TRANSLATE_NOOP("Skeleton", "ombro dir."), .32, .27, .46, .28},
    {"RIGHT ELBOW", QT_TRANSLATE_NOOP("Skeleton", "cotovelo dir."), .24, .41, .42, .42},
    {"RIGHT ARM", QT_TRANSLATE_NOOP("Skeleton", "pulso dir."), .20, .54, .50, .54},
    {"LEFT SHOULDER", QT_TRANSLATE_NOOP("Skeleton", "ombro esq."), .68, .27, .52, .28},
    {"LEFT ELBOW", QT_TRANSLATE_NOOP("Skeleton", "cotovelo esq."), .76, .41, .56, .42},
    {"LEFT ARM", QT_TRANSLATE_NOOP("Skeleton", "pulso esq."), .80, .54, .62, .53},
    {"RIGHT HIP", QT_TRANSLATE_NOOP("Skeleton", "quadril dir."), .40, .55, .46, .55},
    {"RIGHT KNEE", QT_TRANSLATE_NOOP("Skeleton", "joelho dir."), .38, .76, .50, .76},
    {"RIGHT LEG", QT_TRANSLATE_NOOP("Skeleton", "tornozelo dir."), .37, .95, .46, .95},
    {"LEFT HIP", QT_TRANSLATE_NOOP("Skeleton", "quadril esq."), .60, .55, .52, .55},
    {"LEFT KNEE", QT_TRANSLATE_NOOP("Skeleton", "joelho esq."), .62, .76, .56, .75},
    {"LEFT LEG", QT_TRANSLATE_NOOP("Skeleton", "tornozelo esq."), .63, .95, .54, .95},
    {"RIGHT EYE", QT_TRANSLATE_NOOP("Skeleton", "olho dir."), .44, .09, .58, .09},
    {"LEFT EYE", QT_TRANSLATE_NOOP("Skeleton", "olho esq."), .56, .09, .62, .09},
    {"RIGHT EAR", QT_TRANSLATE_NOOP("Skeleton", "orelha dir."), .36, .10, .44, .11},
    {"LEFT EAR", QT_TRANSLATE_NOOP("Skeleton", "orelha esq."), .64, .10, .48, .11},
}};

constexpr std::array<const char*, kBodyParts> kPartNames{
    QT_TRANSLATE_NOOP("Skeleton", "cabeça"),
    QT_TRANSLATE_NOOP("Skeleton", "tronco"),
    QT_TRANSLATE_NOOP("Skeleton", "braço dir."),
    QT_TRANSLATE_NOOP("Skeleton", "antebraço dir."),
    QT_TRANSLATE_NOOP("Skeleton", "braço esq."),
    QT_TRANSLATE_NOOP("Skeleton", "antebraço esq."),
    QT_TRANSLATE_NOOP("Skeleton", "coxa dir."),
    QT_TRANSLATE_NOOP("Skeleton", "canela dir."),
    QT_TRANSLATE_NOOP("Skeleton", "coxa esq."),
    QT_TRANSLATE_NOOP("Skeleton", "canela esq."),
    QT_TRANSLATE_NOOP("Skeleton", "item"),
};

QPoint clampTo(QPoint p, QSize size)
{
    return QPoint(std::clamp(p.x(), 0, std::max(0, size.width() - 1)),
                  std::clamp(p.y(), 0, std::max(0, size.height() - 1)));
}

bool usable(const QImage& parts, QSize size)
{
    return !parts.isNull() && parts.size() == size && parts.format() == QImage::Format_Grayscale8;
}

QImage emptyParts(QSize size)
{
    QImage img(size, QImage::Format_Grayscale8);
    img.fill(0);
    return img;
}

double segmentDistance2(QPointF p, QPointF a, QPointF b)
{
    const QPointF ab = b - a;
    const double len2 = QPointF::dotProduct(ab, ab);
    double t = len2 > 0 ? QPointF::dotProduct(p - a, ab) / len2 : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    const QPointF d = p - (a + ab * t);
    return QPointF::dotProduct(d, d);
}

int floorScale(int p, int to, int from)
{
    return int(std::floor((p + 0.5) * double(to) / double(from)));
}

} // namespace

QString skeletonLabel(SkeletonJoint j)
{
    return QString::fromLatin1(kJoints[size_t(j)].label);
}

std::optional<SkeletonJoint> skeletonJointFromLabel(const QString& label)
{
    for (int i = 0; i < kSkeletonJoints; ++i)
        if (label == QLatin1String(kJoints[size_t(i)].label))
            return SkeletonJoint(i);
    return std::nullopt;
}

QString skeletonJointName(SkeletonJoint j)
{
    return tr(kJoints[size_t(j)].name);
}

QString bodyPartName(BodyPart p)
{
    if (p == BodyPart::None)
        return {};
    return tr(kPartNames[size_t(p) - 1]);
}

bool isRightSide(SkeletonJoint j)
{
    switch (j) {
    case J::RightShoulder:
    case J::RightElbow:
    case J::RightArm:
    case J::RightHip:
    case J::RightKnee:
    case J::RightLeg:
    case J::RightEye:
    case J::RightEar:
        return true;
    default:
        return false;
    }
}

bool isLeftSide(SkeletonJoint j)
{
    switch (j) {
    case J::LeftShoulder:
    case J::LeftElbow:
    case J::LeftArm:
    case J::LeftHip:
    case J::LeftKnee:
    case J::LeftLeg:
    case J::LeftEye:
    case J::LeftEar:
        return true;
    default:
        return false;
    }
}

const std::vector<SkeletonBone>& skeletonBones()
{
    static const std::vector<SkeletonBone> bones{
        {J::Neck, J::Nose, BodyPart::Head},
        {J::Nose, J::RightEye, BodyPart::Head},
        {J::Nose, J::LeftEye, BodyPart::Head},
        {J::RightEye, J::RightEar, BodyPart::Head},
        {J::LeftEye, J::LeftEar, BodyPart::Head},
        {J::RightShoulder, J::LeftShoulder, BodyPart::Torso},
        {J::RightHip, J::LeftHip, BodyPart::Torso},
        {J::Neck, J::RightHip, BodyPart::Torso},
        {J::Neck, J::LeftHip, BodyPart::Torso},
        {J::RightShoulder, J::RightHip, BodyPart::Torso},
        {J::LeftShoulder, J::LeftHip, BodyPart::Torso},
        {J::RightShoulder, J::RightElbow, BodyPart::RightUpperArm},
        {J::LeftShoulder, J::LeftElbow, BodyPart::LeftUpperArm},
        {J::RightElbow, J::RightArm, BodyPart::RightForearm},
        {J::LeftElbow, J::LeftArm, BodyPart::LeftForearm},
        {J::RightHip, J::RightKnee, BodyPart::RightThigh},
        {J::LeftHip, J::LeftKnee, BodyPart::LeftThigh},
        {J::RightKnee, J::RightLeg, BodyPart::RightShin},
        {J::LeftKnee, J::LeftLeg, BodyPart::LeftShin},
    };
    return bones;
}

SpriteSkeleton defaultSkeleton(const QRect& bounds, SkeletonView view, bool facingLeft)
{
    SpriteSkeleton s;
    s.view = view;
    s.facingLeft = view == SkeletonView::Side && facingLeft;
    const int spanX = std::max(0, bounds.width() - 1);
    const int spanY = std::max(0, bounds.height() - 1);
    for (int i = 0; i < kSkeletonJoints; ++i) {
        const JointInfo& info = kJoints[size_t(i)];
        const bool front = view == SkeletonView::Front;
        int dx = int(std::lround((front ? info.frontX : info.sideX) * spanX));
        const int dy = int(std::lround((front ? info.frontY : info.sideY) * spanY));
        if (s.facingLeft)
            dx = spanX - dx; // espelho exato do lado olhando à direita
        s.joints[size_t(i)] = QPoint(bounds.left() + dx, bounds.top() + dy);
    }
    return s;
}

QImage skeletonParts(const QImage& base, const SpriteSkeleton& s)
{
    QImage parts = emptyParts(base.size());
    if (base.isNull())
        return parts;
    const QImage argb = base.convertToFormat(QImage::Format_ARGB32);
    const bool manual = usable(s.manualParts, base.size());
    const std::vector<SkeletonBone>& bones = skeletonBones();
    for (int y = 0; y < argb.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(argb.constScanLine(y));
        uchar* out = parts.scanLine(y);
        const uchar* painted = manual ? s.manualParts.constScanLine(y) : nullptr;
        for (int x = 0; x < argb.width(); ++x) {
            if (qAlpha(row[x]) == 0)
                continue;
            if (painted && painted[x] >= 1 && painted[x] <= kBodyParts) {
                out[x] = painted[x];
                continue;
            }
            const QPointF p(x, y);
            double best = -1;
            BodyPart part = BodyPart::Torso;
            for (const SkeletonBone& bone : bones) {
                const double d = segmentDistance2(p, QPointF(s.joints[size_t(bone.from)]), QPointF(s.joints[size_t(bone.to)]));
                if (best < 0 || d < best) {
                    best = d;
                    part = bone.part;
                }
            }
            out[x] = uchar(part);
        }
    }
    return parts;
}

void paintManualParts(SpriteSkeleton& s, QSize spriteSize, QPoint center, int brush, BodyPart part)
{
    if (spriteSize.isEmpty())
        return;
    if (!usable(s.manualParts, spriteSize)) {
        if (part == BodyPart::None)
            return;
        s.manualParts = emptyParts(spriteSize);
    }
    const int side = std::clamp(brush, 1, 8);
    const QRect square(center - QPoint(side / 2, side / 2), QSize(side, side));
    const QRect area = square.intersected(QRect(QPoint(0, 0), spriteSize));
    for (int y = area.top(); y <= area.bottom(); ++y) {
        uchar* row = s.manualParts.scanLine(y);
        for (int x = area.left(); x <= area.right(); ++x)
            row[x] = uchar(part);
    }
}

SpriteSkeleton moveSkeleton(const SpriteSkeleton& s, QPoint offset, QSize newSize)
{
    SpriteSkeleton out = s;
    for (QPoint& p : out.joints)
        p = clampTo(p + offset, newSize);
    if (!s.manualParts.isNull()) {
        out.manualParts = emptyParts(newSize);
        const QImage& src = s.manualParts;
        for (int y = 0; y < src.height(); ++y) {
            const int ty = y + offset.y();
            if (ty < 0 || ty >= newSize.height())
                continue;
            const uchar* row = src.constScanLine(y);
            uchar* dst = out.manualParts.scanLine(ty);
            for (int x = 0; x < src.width(); ++x) {
                const int tx = x + offset.x();
                if (tx >= 0 && tx < newSize.width())
                    dst[tx] = row[x];
            }
        }
    }
    return out;
}

SpriteSkeleton scaleSkeleton(const SpriteSkeleton& s, QSize from, QSize to)
{
    SpriteSkeleton out = s;
    if (from.isEmpty() || to.isEmpty())
        return out;
    for (QPoint& p : out.joints)
        p = clampTo(QPoint(floorScale(p.x(), to.width(), from.width()), floorScale(p.y(), to.height(), from.height())), to);
    if (!s.manualParts.isNull()) {
        const QImage& src = s.manualParts;
        out.manualParts = emptyParts(to);
        for (int y = 0; y < to.height(); ++y) {
            const int sy = std::clamp(floorScale(y, from.height(), to.height()), 0, src.height() - 1);
            const uchar* row = src.constScanLine(sy);
            uchar* dst = out.manualParts.scanLine(y);
            for (int x = 0; x < to.width(); ++x)
                dst[x] = row[std::clamp(floorScale(x, from.width(), to.width()), 0, src.width() - 1)];
        }
    }
    return out;
}

int skeletonBaseAfterInsert(int base, int index)
{
    return index <= base ? base + 1 : base;
}

int skeletonBaseAfterErase(int base, int erased, int newCount)
{
    if (erased < base)
        return base - 1;
    if (erased == base)
        return std::clamp(base, 0, std::max(0, newCount - 1));
    return base;
}

int skeletonBaseAfterMove(int base, int from, int to)
{
    if (base == from)
        return to;
    const int afterErase = from < base ? base - 1 : base;
    return skeletonBaseAfterInsert(afterErase, to);
}

void clampSkeleton(SpriteSkeleton& s, QSize spriteSize, int frameCount)
{
    s.baseFrame = std::clamp(s.baseFrame, 0, std::max(0, frameCount - 1));
    for (QPoint& p : s.joints)
        p = clampTo(p, spriteSize);
    if (!s.manualParts.isNull() && !usable(s.manualParts, spriteSize))
        s.manualParts = QImage();
}

QJsonObject skeletonToJson(const SpriteSkeleton& s)
{
    QJsonArray joints;
    for (int i = 0; i < kSkeletonJoints; ++i) {
        const QPoint p = s.joints[size_t(i)];
        joints.append(QJsonObject{{QStringLiteral("label"), skeletonLabel(SkeletonJoint(i))},
                                  {QStringLiteral("x"), p.x()},
                                  {QStringLiteral("y"), p.y()}});
    }
    return QJsonObject{
        {QStringLiteral("baseFrame"), s.baseFrame},
        {QStringLiteral("view"), s.view == SkeletonView::Front ? QStringLiteral("front") : QStringLiteral("side")},
        {QStringLiteral("facing"), s.facingLeft ? QStringLiteral("left") : QStringLiteral("right")},
        {QStringLiteral("joints"), joints},
        {QStringLiteral("itemHand"), s.itemLeftHand ? QStringLiteral("left") : QStringLiteral("right")},
        {QStringLiteral("itemInFront"), s.itemInFront},
    };
}

std::optional<SpriteSkeleton> skeletonFromJson(const QJsonObject& o, QSize spriteSize, int frameCount)
{
    const QJsonArray joints = o.value(QStringLiteral("joints")).toArray();
    SpriteSkeleton s;
    std::array<bool, kSkeletonJoints> seen{};
    for (const QJsonValue& value : joints) {
        const QJsonObject joint = value.toObject();
        const std::optional<SkeletonJoint> j = skeletonJointFromLabel(joint.value(QStringLiteral("label")).toString());
        if (!j)
            return std::nullopt;
        seen[size_t(*j)] = true;
        s.joints[size_t(*j)] = clampTo(QPoint(joint.value(QStringLiteral("x")).toInt(), joint.value(QStringLiteral("y")).toInt()),
                                       spriteSize);
    }
    if (!std::all_of(seen.begin(), seen.end(), [](bool b) { return b; }))
        return std::nullopt;
    s.baseFrame = std::clamp(o.value(QStringLiteral("baseFrame")).toInt(), 0, std::max(0, frameCount - 1));
    s.view = o.value(QStringLiteral("view")).toString() == QLatin1String("front") ? SkeletonView::Front : SkeletonView::Side;
    s.facingLeft = o.value(QStringLiteral("facing")).toString() == QLatin1String("left");
    s.itemLeftHand = o.value(QStringLiteral("itemHand")).toString() == QLatin1String("left");
    s.itemInFront = o.value(QStringLiteral("itemInFront")).toBool(true);
    return s;
}
