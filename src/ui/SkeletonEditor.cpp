#include "SkeletonEditor.h"

#include "LineAlgorithms.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kMargin = 6;
const QColor kWarm(0xff, 0x8c, 0x42);   // lado direito do personagem
const QColor kCool(0x42, 0xb4, 0xff);   // lado esquerdo
const QColor kCenter(0xf5, 0xf0, 0xe6); // nariz, pescoço, cabeça e tronco

QBrush checkerBrush()
{
    constexpr int cell = 6;
    QPixmap tile(cell * 2, cell * 2);
    tile.fill(QColor(0x5a, 0x55, 0x60));
    QPainter p(&tile);
    p.fillRect(cell, 0, cell, cell, QColor(0x3c, 0x38, 0x42));
    p.fillRect(0, cell, cell, cell, QColor(0x3c, 0x38, 0x42));
    return QBrush(tile);
}

QColor partColor(BodyPart part)
{
    switch (part) {
    case BodyPart::Head: return QColor(0xf2, 0xe6, 0xc9);
    case BodyPart::Torso: return QColor(0xb8, 0xae, 0x9c);
    case BodyPart::RightUpperArm: return QColor(0xff, 0x6a, 0x3d);
    case BodyPart::RightForearm: return QColor(0xff, 0xb0, 0x4a);
    case BodyPart::LeftUpperArm: return QColor(0x3d, 0x8b, 0xff);
    case BodyPart::LeftForearm: return QColor(0x5f, 0xd8, 0xff);
    case BodyPart::RightThigh: return QColor(0xe0, 0x45, 0x45);
    case BodyPart::RightShin: return QColor(0xff, 0x8a, 0x8a);
    case BodyPart::LeftThigh: return QColor(0x3d, 0x5c, 0xe0);
    case BodyPart::LeftShin: return QColor(0x7a, 0x9c, 0xff);
    case BodyPart::Item: return QColor(0xc7, 0x7d, 0xff);
    case BodyPart::None: break;
    }
    return Qt::transparent;
}

QColor boneColor(BodyPart part)
{
    switch (part) {
    case BodyPart::RightUpperArm:
    case BodyPart::RightForearm:
    case BodyPart::RightThigh:
    case BodyPart::RightShin:
        return kWarm;
    case BodyPart::LeftUpperArm:
    case BodyPart::LeftForearm:
    case BodyPart::LeftThigh:
    case BodyPart::LeftShin:
        return kCool;
    default:
        return kCenter;
    }
}

QColor jointColor(SkeletonJoint j)
{
    if (isRightSide(j))
        return kWarm;
    if (isLeftSide(j))
        return kCool;
    return kCenter;
}

} // namespace

SkeletonEditor::SkeletonEditor(QWidget* parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void SkeletonEditor::setBase(const QImage& base)
{
    base_ = base.isNull() ? QImage() : base.convertToFormat(QImage::Format_ARGB32);
    pressed_ = false;
    dragJoint_ = -1;
    strokePixels_.clear();
    refreshParts();
    update();
}

void SkeletonEditor::setSkeleton(const std::optional<SpriteSkeleton>& s)
{
    skeleton_ = s;
    pressed_ = false;
    dragJoint_ = -1;
    before_.reset();
    strokePixels_.clear();
    if (!skeleton_ && hoverJoint_ >= 0) {
        hoverJoint_ = -1;
        emit jointHovered(QString());
    }
    refreshParts();
    update();
}

void SkeletonEditor::setMode(Mode m)
{
    mode_ = m;
    setCursor(m == Mode::MoveJoint ? Qt::ArrowCursor : Qt::CrossCursor);
}

void SkeletonEditor::setPaintPart(BodyPart p)
{
    paintPart_ = p;
}

void SkeletonEditor::setBrushSize(int px)
{
    brush_ = std::clamp(px, 1, 8);
}

void SkeletonEditor::setShowParts(bool on)
{
    showParts_ = on;
    update();
}

bool SkeletonEditor::editable() const
{
    return skeleton_.has_value() && !base_.isNull();
}

int SkeletonEditor::scale() const
{
    if (base_.isNull())
        return 1;
    const QRect area = rect().adjusted(kMargin, kMargin, -kMargin, -kMargin);
    return std::max(1, std::min(area.width() / base_.width(), area.height() / base_.height()));
}

QRect SkeletonEditor::target() const
{
    if (base_.isNull())
        return {};
    const QRect area = rect().adjusted(kMargin, kMargin, -kMargin, -kMargin);
    const QSize size = base_.size() * scale();
    return QRect(area.left() + (area.width() - size.width()) / 2, area.top() + (area.height() - size.height()) / 2,
                 size.width(), size.height());
}

QPoint SkeletonEditor::widgetPoint(QPoint pixel) const
{
    const int s = scale();
    return target().topLeft() + QPoint(pixel.x() * s + s / 2, pixel.y() * s + s / 2);
}

QPoint SkeletonEditor::pixelAt(QPointF pos) const
{
    const QRect t = target();
    const double s = scale();
    return QPoint(int(std::floor((pos.x() - t.left()) / s)), int(std::floor((pos.y() - t.top()) / s)));
}

int SkeletonEditor::jointAt(QPointF pos) const
{
    if (!editable())
        return -1;
    const QRect t = target();
    const double s = scale();
    const double radius = std::max(6.0, s / 2.0);
    int best = -1;
    double bestDist = radius * radius;
    for (int i = 0; i < kSkeletonJoints; ++i) {
        const QPoint j = skeleton_->joints[size_t(i)];
        const QPointF center(t.left() + (j.x() + 0.5) * s, t.top() + (j.y() + 0.5) * s);
        const QPointF d = pos - center;
        const double dist = QPointF::dotProduct(d, d);
        if (dist <= bestDist && (best < 0 || dist < bestDist)) {
            best = i;
            bestDist = dist;
        }
    }
    return best;
}

void SkeletonEditor::refreshParts()
{
    parts_ = editable() ? skeletonParts(base_, *skeleton_) : QImage();
}

void SkeletonEditor::paintTo(QPoint pixel)
{
    paintManualParts(*skeleton_, base_.size(), pixel, brush_, mode_ == Mode::ErasePart ? BodyPart::None : paintPart_);
    strokePixels_.push_back(pixel);
}

void SkeletonEditor::mousePressEvent(QMouseEvent* ev)
{
    if (ev->button() != Qt::LeftButton || !editable() || pressed_)
        return;
    const QPoint pixel = pixelAt(ev->position());
    if (mode_ == Mode::MoveJoint) {
        dragJoint_ = jointAt(ev->position());
        if (dragJoint_ < 0)
            return;
        setCursor(Qt::ClosedHandCursor);
    } else {
        strokePixels_.clear();
    }
    pressed_ = true;
    before_ = skeleton_;
    lastPixel_ = pixel;
    if (mode_ != Mode::MoveJoint)
        paintTo(pixel);
    update();
}

void SkeletonEditor::mouseMoveEvent(QMouseEvent* ev)
{
    if (!pressed_) {
        updateHover(ev->position());
        return;
    }
    const QPoint pixel = pixelAt(ev->position());
    if (mode_ == Mode::MoveJoint) {
        skeleton_->joints[size_t(dragJoint_)] = QPoint(std::clamp(pixel.x(), 0, base_.width() - 1),
                                                       std::clamp(pixel.y(), 0, base_.height() - 1));
    } else if (pixel != lastPixel_) {
        const QList<QPoint> line = linePoints(lastPixel_, pixel);
        for (qsizetype i = 1; i < line.size(); ++i)
            paintTo(line[i]);
        lastPixel_ = pixel;
    }
    update();
}

void SkeletonEditor::mouseReleaseEvent(QMouseEvent* ev)
{
    if (ev->button() != Qt::LeftButton || !pressed_)
        return;
    finishGesture(ev->position());
}

void SkeletonEditor::finishGesture(QPointF pos)
{
    QMouseEvent move(QEvent::MouseMove, pos, mapToGlobal(pos), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    mouseMoveEvent(&move); // a posição de soltar também conta
    const QString text = mode_ == Mode::MoveJoint ? tr("Mover junta")
                         : mode_ == Mode::PaintPart ? tr("Pintar parte")
                                                    : tr("Apagar parte");
    pressed_ = false;
    dragJoint_ = -1;
    strokePixels_.clear();
    const bool changed = skeleton_ != before_;
    before_.reset();
    refreshParts();
    update();
    setCursor(mode_ == Mode::MoveJoint ? Qt::ArrowCursor : Qt::CrossCursor);
    updateHover(pos);
    if (changed && skeleton_) {
        const SpriteSkeleton after = *skeleton_; // cópia: quem recebe pode trocar o esqueleto do editor
        emit edited(after, text);
    }
}

void SkeletonEditor::updateHover(QPointF pos)
{
    const int joint = jointAt(pos);
    if (mode_ == Mode::MoveJoint)
        setCursor(joint >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
    if (joint == hoverJoint_)
        return;
    hoverJoint_ = joint;
    update();
    emit jointHovered(joint >= 0 ? skeletonJointName(SkeletonJoint(joint)) : QString());
}

void SkeletonEditor::leaveEvent(QEvent* ev)
{
    QWidget::leaveEvent(ev);
    if (pressed_ || hoverJoint_ < 0)
        return;
    hoverJoint_ = -1;
    update();
    emit jointHovered(QString());
}

void SkeletonEditor::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), palette().color(QPalette::Base));
    if (base_.isNull())
        return;
    const QRect t = target();
    const int s = scale();
    p.fillRect(t, checkerBrush());
    p.drawImage(t, base_);
    if (!skeleton_)
        return;

    if (showParts_ && !parts_.isNull()) {
        QImage overlay(base_.size(), QImage::Format_ARGB32_Premultiplied);
        overlay.fill(Qt::transparent);
        for (int y = 0; y < parts_.height(); ++y) {
            const uchar* row = parts_.constScanLine(y);
            for (int x = 0; x < parts_.width(); ++x)
                if (row[x] != 0)
                    overlay.setPixelColor(x, y, partColor(BodyPart(row[x])));
        }
        // Pincelada em andamento: mostra a parte pintada (ou a apagada, sem cor) antes de recalcular.
        const QColor stroke = mode_ == Mode::ErasePart ? QColor(Qt::transparent) : partColor(paintPart_);
        const QRect bounds(QPoint(0, 0), base_.size());
        for (const QPoint& c : strokePixels_) {
            const QRect square = QRect(c - QPoint(brush_ / 2, brush_ / 2), QSize(brush_, brush_)).intersected(bounds);
            for (int y = square.top(); y <= square.bottom(); ++y)
                for (int x = square.left(); x <= square.right(); ++x)
                    if (qAlpha(base_.pixel(x, y)) > 0)
                        overlay.setPixelColor(x, y, stroke);
        }
        p.setOpacity(0.45);
        p.drawImage(t, overlay);
        p.setOpacity(1.0);
    }

    p.setRenderHint(QPainter::Antialiasing);
    const auto center = [&](SkeletonJoint j) {
        const QPoint px = skeleton_->joints[size_t(j)];
        return QPointF(t.left() + (px.x() + 0.5) * s, t.top() + (px.y() + 0.5) * s);
    };
    const double lineWidth = std::max(2.0, s / 4.0);
    for (const SkeletonBone& bone : skeletonBones()) {
        p.setPen(QPen(QColor(0, 0, 0, 160), lineWidth + 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(center(bone.from), center(bone.to));
        p.setPen(QPen(boneColor(bone.part), lineWidth, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(center(bone.from), center(bone.to));
    }
    const double radius = std::max(3.0, s / 3.0);
    for (int i = 0; i < kSkeletonJoints; ++i) {
        const SkeletonJoint j = SkeletonJoint(i);
        const bool hot = i == hoverJoint_ || i == dragJoint_;
        p.setPen(QPen(hot ? Qt::white : QColor(0, 0, 0, 200), hot ? 2.0 : 1.5));
        p.setBrush(jointColor(j));
        p.drawEllipse(center(j), hot ? radius * 1.4 : radius, hot ? radius * 1.4 : radius);
    }
}
