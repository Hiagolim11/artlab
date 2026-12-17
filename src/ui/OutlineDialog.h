#pragma once

#include "Outline.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QPushButton;

// Imagem › Contorno: cor (começa na cor principal), lado (por fora / por dentro) e cantos.
// objectNames: outlineColor, outlineInside, outlineCorners.
class OutlineDialog : public QDialog
{
    Q_OBJECT
public:
    explicit OutlineDialog(QRgb color, QWidget* parent = nullptr);

    OutlineOptions options() const;

private:
    void pickColor();
    void updateColorButton();

    QRgb color_;
    QPushButton* colorButton_ = nullptr;
    QComboBox* side_ = nullptr;
    QCheckBox* corners_ = nullptr;
};
