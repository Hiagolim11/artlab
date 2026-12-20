#pragma once

#include "Skeleton.h"

#include <QImage>
#include <QWidget>

#include <optional>
#include <vector>

// Quadro base ampliado (maior escala inteira que cabe, centrado, fundo xadrez) com o esqueleto por cima: partes
// translúcidas, ossos e juntas (direito em tons quentes, esquerdo em frios, nariz e pescoço claros). Mover junta
// arrasta a junta mais perto do clique; Pintar/Apagar parte pinta com o pincel. Cada gesto, ao soltar, vira um
// edited(…) com o texto do desfazer; quem usa grava no documento. Sem esqueleto ou sem base, só mostra a base.
class SkeletonEditor : public QWidget
{
    Q_OBJECT
public:
    enum class Mode { MoveJoint, PaintPart, ErasePart };

    explicit SkeletonEditor(QWidget* parent = nullptr);

    void setBase(const QImage& base); // composição do quadro base
    void setSkeleton(const std::optional<SpriteSkeleton>& s);
    const std::optional<SpriteSkeleton>& skeleton() const { return skeleton_; }
    void setMode(Mode m);
    Mode mode() const { return mode_; }
    void setPaintPart(BodyPart p);
    void setBrushSize(int px);
    void setShowParts(bool on);
    QPoint widgetPoint(QPoint pixel) const; // centro do pixel na tela do widget

    QSize sizeHint() const override { return {320, 320}; }
    QSize minimumSizeHint() const override { return {160, 160}; }

signals:
    void edited(const SpriteSkeleton& after, const QString& undoText);
    void jointHovered(const QString& name); // "" fora das juntas

protected:
    void paintEvent(QPaintEvent* ev) override;
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void leaveEvent(QEvent* ev) override;

private:
    bool editable() const;
    QRect target() const;
    int scale() const;
    QPoint pixelAt(QPointF pos) const; // pixel sob o ponto (pode cair fora do sprite)
    int jointAt(QPointF pos) const;    // junta perto do ponto, ou −1
    void paintTo(QPoint pixel);
    void finishGesture(QPointF pos);
    void updateHover(QPointF pos);
    void refreshParts();

    QImage base_;
    std::optional<SpriteSkeleton> skeleton_;
    QImage parts_; // partes calculadas (Grayscale8), refeitas ao soltar
    Mode mode_ = Mode::MoveJoint;
    BodyPart paintPart_ = BodyPart::Head;
    int brush_ = 1;
    bool showParts_ = true;

    // Gesto em andamento.
    bool pressed_ = false;
    int dragJoint_ = -1;
    QPoint lastPixel_;
    std::optional<SpriteSkeleton> before_;
    std::vector<QPoint> strokePixels_; // pixels pintados no gesto, mostrados até as partes serem refeitas
    int hoverJoint_ = -1;
};
