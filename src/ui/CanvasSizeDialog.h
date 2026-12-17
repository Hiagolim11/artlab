#pragma once

#include "CanvasOps.h"

#include <QDialog>

class QButtonGroup;
class QSpinBox;

// Imagem › Tamanho da tela: largura e altura novas (1–2048) e a âncora 3×3 (onde a arte atual fica).
// objectNames: widthSpin, heightSpin, anchor-<coluna>-<linha>, currentSizeLabel.
class CanvasSizeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit CanvasSizeDialog(QSize current, QWidget* parent = nullptr); // começa no tamanho atual, centro

    QSize size() const;
    CanvasAnchor anchor() const;

private:
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QButtonGroup* anchors_ = nullptr; // id = linha × 3 + coluna
};
