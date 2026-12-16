#include "ColorSwatches.h"

#include <QColorDialog>
#include <QMouseEvent>
#include <QPainter>

namespace {
void drawSwatch(QPainter& p, const QRect& r, QRgb color)
{
    // Xadrez por baixo, para a transparência aparecer.
    const int half = r.width() / 2;
    p.fillRect(r, QColor(0x46, 0x42, 0x4c));
    p.fillRect(QRect(r.topLeft(), QSize(half, half)), QColor(0x3c, 0x38, 0x42));
    p.fillRect(QRect(r.topLeft() + QPoint(half, half), QSize(r.width() - half, r.height() - half)),
               QColor(0x3c, 0x38, 0x42));
    p.fillRect(r, QColor::fromRgba(color));
    p.setPen(QPen(Qt::black, 0));
    p.drawRect(r.adjusted(0, 0, -1, -1));
    p.setPen(QPen(QColor(0xd8, 0xd0, 0xc0), 0));
    p.drawRect(r.adjusted(1, 1, -2, -2));
}
} // namespace

ColorSwatches::ColorSwatches(QWidget* parent)
    : QWidget(parent)
{
    setFixedSize(sizeHint());
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Cor primária (botão esquerdo) e secundária (botão direito). Clique para trocar; X inverte."));
}

void ColorSwatches::setPrimary(QRgb c)
{
    if (c == primary_)
        return;
    primary_ = c;
    update();
    emit colorsChanged(primary_, secondary_);
}

void ColorSwatches::setSecondary(QRgb c)
{
    if (c == secondary_)
        return;
    secondary_ = c;
    update();
    emit colorsChanged(primary_, secondary_);
}

void ColorSwatches::swap()
{
    std::swap(primary_, secondary_);
    update();
    emit colorsChanged(primary_, secondary_);
}

void ColorSwatches::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    drawSwatch(p, secondaryRect(), secondary_);
    drawSwatch(p, primaryRect(), primary_);
}

void ColorSwatches::mousePressEvent(QMouseEvent* ev)
{
    const QPoint pos = ev->position().toPoint();
    const bool isPrimary = primaryRect().contains(pos);
    if (!isPrimary && !secondaryRect().contains(pos))
        return;
    const QRgb current = isPrimary ? primary_ : secondary_;
    const QColor c = QColorDialog::getColor(QColor::fromRgba(current), this,
                                            isPrimary ? tr("Cor primária") : tr("Cor secundária"),
                                            QColorDialog::ShowAlphaChannel);
    if (!c.isValid())
        return;
    if (isPrimary)
        setPrimary(c.rgba());
    else
        setSecondary(c.rgba());
}
