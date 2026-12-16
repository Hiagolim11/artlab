#pragma once

#include "Import.h"

#include <QDialog>
#include <QImage>

class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;

// "Importar spritesheet": tamanho da célula, margem e espaçamento da grade, com a contagem de
// quadros e uma prévia da imagem com a grade por cima.
class SliceDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SliceDialog(const QImage& image, QWidget* parent = nullptr);

    SliceOptions options() const;

private:
    void updateState();
    QPixmap renderPreview() const;

    QImage image_;
    QSpinBox* cellWidth_ = nullptr;
    QSpinBox* cellHeight_ = nullptr;
    QSpinBox* margin_ = nullptr;
    QSpinBox* spacing_ = nullptr;
    QCheckBox* dropEmpty_ = nullptr;
    QLabel* count_ = nullptr;
    QLabel* preview_ = nullptr;
    QPushButton* ok_ = nullptr;
};
