#pragma once

#include <QRgb>
#include <QWidget>

// Cor primária (botão esquerdo) e secundária (botão direito). Clicar num quadrado
// abre o seletor de cor com canal alfa.
class ColorSwatches : public QWidget
{
    Q_OBJECT
public:
    explicit ColorSwatches(QWidget* parent = nullptr);

    QRgb primary() const { return primary_; }
    QRgb secondary() const { return secondary_; }
    void setPrimary(QRgb c);
    void setSecondary(QRgb c);
    void swap();

    QSize sizeHint() const override { return QSize(40, 40); }

signals:
    void colorsChanged(QRgb primary, QRgb secondary);

protected:
    void paintEvent(QPaintEvent* ev) override;
    void mousePressEvent(QMouseEvent* ev) override;

private:
    static QRect primaryRect() { return QRect(2, 2, 24, 24); }
    static QRect secondaryRect() { return QRect(14, 14, 24, 24); }

    QRgb primary_ = qRgba(0xf2, 0xa4, 0x3c, 255);
    QRgb secondary_ = qRgba(0, 0, 0, 255);
};
