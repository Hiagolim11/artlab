#pragma once

#include <QImage>
#include <QJsonObject>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QtGlobal>

#include <array>
#include <optional>
#include <vector>

// Esqueleto do personagem no Estúdio de Animação. As juntas seguem os rótulos e a ordem do PixelLab;
// "direito" é o do personagem (na vista de frente fica à esquerda de quem olha).
enum class SkeletonJoint {
    Nose,
    Neck,
    RightShoulder,
    RightElbow,
    RightArm,
    LeftShoulder,
    LeftElbow,
    LeftArm,
    RightHip,
    RightKnee,
    RightLeg,
    LeftHip,
    LeftKnee,
    LeftLeg,
    RightEye,
    LeftEye,
    RightEar,
    LeftEar
};
constexpr int kSkeletonJoints = 18;

enum class BodyPart : quint8 {
    None,
    Head,
    Torso,
    RightUpperArm,
    RightForearm,
    LeftUpperArm,
    LeftForearm,
    RightThigh,
    RightShin,
    LeftThigh,
    LeftShin,
    Item
};
constexpr int kBodyParts = 11; // sem None

enum class SkeletonView { Side, Front };

struct SpriteSkeleton {
    int baseFrame = 0;
    SkeletonView view = SkeletonView::Side;
    bool facingLeft = false;                      // só vale na vista de lado
    std::array<QPoint, kSkeletonJoints> joints{}; // pixel de cada junta, na ordem do enum
    QImage manualParts;                           // Grayscale8 do tamanho do sprite: 0 = automático, 1..11 = BodyPart; nula = nada pintado
    bool itemLeftHand = false;                    // mão que segura o item (false = direita)
    bool itemInFront = true;
    bool operator==(const SpriteSkeleton&) const = default;
};

QString skeletonLabel(SkeletonJoint j);
std::optional<SkeletonJoint> skeletonJointFromLabel(const QString& label);
QString skeletonJointName(SkeletonJoint j);
QString bodyPartName(BodyPart p);
bool isRightSide(SkeletonJoint j);
bool isLeftSide(SkeletonJoint j);

struct SkeletonBone {
    SkeletonJoint from, to;
    BodyPart part;
};
// Ossos na ordem de desempate das partes automáticas. O item não tem osso.
const std::vector<SkeletonBone>& skeletonBones();

// Molde de juntas dentro de `bounds` (o retângulo do personagem).
SpriteSkeleton defaultSkeleton(const QRect& bounds, SkeletonView view, bool facingLeft);
// Parte de cada pixel de `base` (Grayscale8 com valores BodyPart; transparente = 0).
QImage skeletonParts(const QImage& base, const SpriteSkeleton& s);
// Pinta um quadrado de lado `brush` (1–8) em `manualParts`; BodyPart::None volta ao automático.
void paintManualParts(SpriteSkeleton& s, QSize spriteSize, QPoint center, int brush, BodyPart part);
SpriteSkeleton moveSkeleton(const SpriteSkeleton& s, QPoint offset, QSize newSize);
SpriteSkeleton scaleSkeleton(const SpriteSkeleton& s, QSize from, QSize to);

// O quadro base acompanha o quadro dele quando quadros entram, saem ou mudam de lugar.
int skeletonBaseAfterInsert(int base, int index);
int skeletonBaseAfterErase(int base, int erased, int newCount);
int skeletonBaseAfterMove(int base, int from, int to);

// Quadro base preso em [0, frameCount − 1], juntas presas no sprite, partes pintadas de outro tamanho ou formato
// descartadas.
void clampSkeleton(SpriteSkeleton& s, QSize spriteSize, int frameCount);

QJsonObject skeletonToJson(const SpriteSkeleton& s); // sem manualParts
std::optional<SpriteSkeleton> skeletonFromJson(const QJsonObject& o, QSize spriteSize, int frameCount);
