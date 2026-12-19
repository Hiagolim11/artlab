#pragma once

#include "SpriteSlices.h"

#include <QDialog>

#include <vector>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QWidget;

// Imagem › Slices… e Editar › Nova slice da seleção: lista das slices (Nova, Apagar) e os campos da escolhida —
// nome, cor, retângulo, centro 9-slice e pivô com posições rápidas. slices() devolve a lista editada, cada slice
// ajustada ao sprite por clampSlice (as que somem ficam de fora).
// objectNames: sliceList, sliceAdd, sliceRemove, sliceName, sliceColor, sliceX, sliceY, sliceW, sliceH, sliceNine,
// centerX, centerY, centerW, centerH, slicePivot, pivotX, pivotY, pivotPreset.
class SpriteSlicesDialog : public QDialog
{
    Q_OBJECT
public:
    SpriteSlicesDialog(const std::vector<SpriteSlice>& slices, QSize spriteSize, int current,
                       QWidget* parent = nullptr);

    std::vector<SpriteSlice> slices() const;

private:
    SpriteSlice* currentSlice();
    void showCurrent();  // campos ← slice escolhida
    void storeCurrent(); // slice escolhida ← campos
    void setNine(bool on);
    void setPivot(bool on);
    void applyPreset(int index);
    void addSlice();
    void removeSlice();
    void pickColor();

    std::vector<SpriteSlice> slices_;
    QSize size_;
    bool loading_ = false;

    QListWidget* list_ = nullptr;
    QPushButton* remove_ = nullptr;
    QWidget* editor_ = nullptr;
    QLineEdit* name_ = nullptr;
    QPushButton* color_ = nullptr;
    QSpinBox* x_ = nullptr;
    QSpinBox* y_ = nullptr;
    QSpinBox* w_ = nullptr;
    QSpinBox* h_ = nullptr;
    QCheckBox* nine_ = nullptr;
    QSpinBox* centerX_ = nullptr;
    QSpinBox* centerY_ = nullptr;
    QSpinBox* centerW_ = nullptr;
    QSpinBox* centerH_ = nullptr;
    QCheckBox* pivot_ = nullptr;
    QSpinBox* pivotX_ = nullptr;
    QSpinBox* pivotY_ = nullptr;
    QComboBox* preset_ = nullptr;
};
