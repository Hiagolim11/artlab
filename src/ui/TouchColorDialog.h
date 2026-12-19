#pragma once

#include <QColor>
#include <QDialog>
#include <QRgb>

#include <optional>

class QLineEdit;
class QPushButton;
class TouchColorSwatch;
class TouchSvSquare;
class TouchSlider;

// Seletor de cor para o dedo: quadrado de saturação × brilho, barras de matiz e de alfa (altura de um
// dedo), campo hexadecimal (#rrggbb ou #rrggbbaa) e as cores antiga e nova lado a lado (tocar na antiga
// volta a ela). objectNames: sv-square, hue-bar, alpha-bar, hex-field, old-color, new-color.
class TouchColorDialog : public QDialog
{
    Q_OBJECT
public:
    TouchColorDialog(QRgb initial, const QString& title, QWidget* parent = nullptr);
    ~TouchColorDialog() override;

    QRgb color() const;
    void setColor(QRgb color);

private:
    void setHsva(int hue, int saturation, int value, int alpha);
    void refresh();
    void applyHex();

    QRgb initial_;
    QColor color_;       // exata (o campo hex e a cor inicial não passam por HSV)
    int hue_ = 0;        // 0–359, guardado à parte: cinzas não têm matiz
    int saturation_ = 0; // 0–255
    int value_ = 0;      // 0–255
    int alpha_ = 255;    // 0–255
    TouchSvSquare* square_ = nullptr;
    TouchSlider* hueBar_ = nullptr;
    TouchSlider* alphaBar_ = nullptr;
    QLineEdit* hex_ = nullptr;
    TouchColorSwatch* oldColor_ = nullptr;
    TouchColorSwatch* newColor_ = nullptr;
};

// Pede uma cor: no modo toque com TouchColorDialog (por execDialog), senão QColorDialog com alfa.
// nullopt = cancelado.
std::optional<QRgb> pickColor(QRgb initial, QWidget* parent, const QString& title);

// Pinta um botão de cor (amostra) com `color`. Tira a textura que o tema põe em todo QPushButton
// (border-image), senão o botão mostraria a textura em vez da cor.
void paintColorButton(QPushButton* button, QRgb color);
