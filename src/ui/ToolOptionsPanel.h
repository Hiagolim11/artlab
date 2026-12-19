#pragma once

#include "ToolOptions.h"

#include <QImage>
#include <QSize>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;

// Painel Pincel: tamanho e ponta, pixel-perfect, formas preenchidas, balde e espelhamento.
class ToolOptionsPanel : public QWidget
{
    Q_OBJECT
public:
    explicit ToolOptionsPanel(QWidget* parent = nullptr);

    ToolOptions options() const;
    void setOptions(const ToolOptions& o); // atualiza os controles sem emitir
    // Limites dos eixos (0..largura, 0..altura) e eixos de volta ao centro.
    void setSpriteSize(QSize s);

signals:
    void optionsChanged(const ToolOptions& o);

private:
    void controlChanged();
    void updateEnabled();

    QSize spriteSize_;
    QSpinBox* sizeSpin_ = nullptr;
    QComboBox* tipCombo_ = nullptr;
    QComboBox* inkCombo_ = nullptr;
    QComboBox* gradientShapeCombo_ = nullptr;
    QComboBox* gradientDitherCombo_ = nullptr;
    QCheckBox* pixelPerfectCheck_ = nullptr;
    QCheckBox* brushColorCheck_ = nullptr; // ponta personalizada: só o formato, na cor principal
    QImage customImage_;                   // a ponta personalizada (Editar › Novo pincel da seleção)
    QCheckBox* filledCheck_ = nullptr;
    QCheckBox* contiguousCheck_ = nullptr;
    QSpinBox* toleranceSpin_ = nullptr;
    QCheckBox* symmetryHCheck_ = nullptr;
    QCheckBox* symmetryVCheck_ = nullptr;
    QDoubleSpinBox* axisXSpin_ = nullptr;
    QDoubleSpinBox* axisYSpin_ = nullptr;
};
