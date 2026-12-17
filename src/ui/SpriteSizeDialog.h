#pragma once

#include <QDialog>
#include <QSize>

class QCheckBox;
class QSpinBox;

// Imagem › Redimensionar sprite: largura e altura em pixels ou a escala em % (1–1000), com "Manter
// proporção". Nenhum lado passa de Sprite::kMaxSize. objectNames: widthSpin, heightSpin, percentSpin,
// keepRatio.
class SpriteSizeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SpriteSizeDialog(QSize current, QWidget* parent = nullptr); // começa em 100 %

    QSize size() const;

private:
    void onWidth(int w);
    void onHeight(int h);
    void onPercent(int percent);
    void setSizes(QSize size, int percent);

    QSize current_;
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QSpinBox* percent_ = nullptr;
    QCheckBox* keepRatio_ = nullptr;
};
