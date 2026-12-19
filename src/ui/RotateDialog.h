#pragma once

#include "Rotate.h"

#include <QDialog>
#include <QImage>

class QComboBox;
class QSlider;
class QSpinBox;
class QTimer;
class QWidget;

// Imagem › Girar…: ângulo (campo e controle deslizante ligados), método e prévia do conteúdo girado.
// A prévia é refeita 60 ms depois da última mudança, para arrastar o controle sem travar em áreas grandes.
// objectNames: rotateAngle, rotateSlider, rotateMethod, rotatePreview.
class RotateDialog : public QDialog
{
    Q_OBJECT
public:
    RotateDialog(const QImage& content, const RotateOptions& initial, QWidget* parent = nullptr);

    RotateOptions options() const;
    // O conteúdo girado como a prévia mostra (calcula agora se houver mudança pendente).
    QImage previewImage() const;

private:
    void schedulePreview();
    void refreshPreview() const;

    QImage content_;
    QSpinBox* angle_ = nullptr;
    QSlider* slider_ = nullptr;
    QComboBox* method_ = nullptr;
    QWidget* preview_ = nullptr;
    QTimer* timer_ = nullptr;
    mutable QImage rotated_;
    mutable bool stale_ = true;
};
