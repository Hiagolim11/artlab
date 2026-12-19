#pragma once

#include "NewSprite.h"

#include <QDialog>
#include <QList>
#include <QRgb>
#include <QSize>
#include <QString>

class QComboBox;
class QPushButton;
class QRadioButton;
class QSpinBox;

// Um tamanho pronto do "Novo sprite", no grupo em que aparece na lista.
struct SizePreset
{
    QString group;
    QString label;
    QSize size;
};

// Os tamanhos prontos, na ordem da lista: personagens e objetos, tiles, telas de jogo.
const QList<SizePreset>& spriteSizePresets();
// Tamanhos de peça (quadrados) para camadas de tilemap.
QList<int> tileSizeChoices();

// "Novo sprite": tamanho pronto ou personalizado (1–2048), e fundo. Lembra o último tamanho criado.
class NewSpriteDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewSpriteDialog(QWidget* parent = nullptr); // último tamanho criado (padrão 32×32), transparente

    NewSpriteOptions options() const;
    void setPreset(int size); // largura = altura = size

    void accept() override; // grava o tamanho para a próxima vez

private:
    void pickColor();
    void updateColorButton();
    void syncCombo(); // seleciona o tamanho pronto igual aos campos, ou "Personalizado"

    QComboBox* sizeCombo_ = nullptr;
    bool syncing_ = false;
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QRadioButton* transparent_ = nullptr;
    QRadioButton* color_ = nullptr;
    QPushButton* colorButton_ = nullptr;
    QRgb background_ = qRgba(0, 0, 0, 255);
};
