#pragma once

#include "NewSprite.h"

#include <QDialog>
#include <QRgb>

class QPushButton;
class QRadioButton;
class QSpinBox;

// "Novo sprite": largura e altura (1–2048), atalhos de tamanho e fundo.
class NewSpriteDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewSpriteDialog(QWidget* parent = nullptr); // padrão 32×32, transparente

    NewSpriteOptions options() const;
    void setPreset(int size); // largura = altura = size

private:
    void pickColor();
    void updateColorButton();

    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QRadioButton* transparent_ = nullptr;
    QRadioButton* color_ = nullptr;
    QPushButton* colorButton_ = nullptr;
    QRgb background_ = qRgba(0, 0, 0, 255);
};
