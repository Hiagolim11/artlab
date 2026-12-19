#pragma once

#include "ColorRamp.h"

#include <QDialog>

class QPushButton;
class QSpinBox;
class QWidget;

// Paleta › Rampa… e Imagem › Gerar rampa de cores: escolhe a cor base, quantas cores, quanto o matiz gira
// (sombras para o azul, luzes para o amarelo), quanto a saturação cai nas pontas e a faixa de claridade.
// A prévia mostra as cores que vão entrar na paleta.
// objectNames: rampBase, rampCount, rampHue, rampSaturation, rampLightness, rampPreview.
class RampDialog : public QDialog
{
    Q_OBJECT
public:
    explicit RampDialog(const RampOptions& initial, QWidget* parent = nullptr);

    RampOptions options() const;
    // As cores que a prévia mostra agora.
    QList<QRgb> previewColors() const { return preview_; }

private:
    QSpinBox* spin(const char* objectName, int min, int max, int value, const QString& suffix, const QString& tip);
    void paintBase();
    void updatePreview();

    QRgb base_;
    QPushButton* baseButton_ = nullptr;
    QSpinBox* count_ = nullptr;
    QSpinBox* hue_ = nullptr;
    QSpinBox* saturation_ = nullptr;
    QSpinBox* lightness_ = nullptr;
    QWidget* previewBox_ = nullptr;
    QList<QRgb> preview_;
};
